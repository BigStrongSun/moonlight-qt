#include "micstream.h"
#include "macpermissions.h"

#include <opus.h>
#include <QAudio>
#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QDebug>
#include <QElapsedTimer>
#include <QIODevice>
#include <QMediaDevices>
#include <QQueue>
#include <QThread>
#include <QTimer>

extern "C" {
#include <Input.h>

// Internal moonlight-common-c functions for microphone streaming
int initializeMicrophoneStream(void);
void destroyMicrophoneStream(void);
int sendMicrophoneOpusData(const unsigned char* opusData, int opusLength);
}

static const int PCM_FRAME_SAMPLES = 960; // 20 ms at 48 kHz
static const int PCM_FRAME_SIZE = PCM_FRAME_SAMPLES * 2; // mono 16-bit
static const int MAX_OPUS_SIZE = 4000;
static const int MAX_PENDING_PCM_FRAMES = 10;
static const int MAX_PENDING_OPUS_FRAMES = 10;
static const int MAX_ENCODE_FRAMES_PER_PASS = 4;
static const int MAX_SEND_FRAMES_PER_PASS = 4;

class MicStreamWorker : public QObject
{
public:
    explicit MicStreamWorker(MicStream* owner)
        : m_owner(owner),
          m_audioInput(nullptr),
          m_audioDevice(nullptr),
          m_encoder(nullptr),
          m_sendTimer(nullptr),
          m_logTimer(nullptr),
          m_streamInitialized(false),
          m_audioContinuationPending(false),
          m_pcmBytes(0),
          m_opusBytes(0),
          m_sentBytes(0),
          m_sentPackets(0),
          m_idleLoops(0),
          m_droppedPcmFrames(0),
          m_droppedOpusFrames(0),
          m_maxAudioCallbackMs(0)
    {
    }

    bool start(const QString& deviceIdHex)
    {
        Q_ASSERT(QThread::currentThread() == thread());
        if (m_audioInput) {
            errorMessage = tr("Microphone capture is already running.");
            return false;
        }

        int err;
        m_encoder = opus_encoder_create(48000, 1, OPUS_APPLICATION_VOIP, &err);
        if (err != OPUS_OK) {
            m_encoder = nullptr;
            errorMessage = tr("Could not initialize the microphone audio encoder.");
            return false;
        }
        opus_encoder_ctl(m_encoder, OPUS_SET_BITRATE(64000));

        QAudioFormat fmt;
        fmt.setSampleRate(48000);
        fmt.setChannelCount(1);
        fmt.setSampleFormat(QAudioFormat::Int16);

        QAudioDevice device;
        if (deviceIdHex.isEmpty()) {
            device = QMediaDevices::defaultAudioInput();
        } else {
            const QByteArray encoded = deviceIdHex.toLatin1();
            const QByteArray id = QByteArray::fromHex(encoded);
            if (id.isEmpty() || id.toHex() != encoded) {
                qWarning() << "[MicStream] Invalid selected audio input ID";
                errorMessage = tr("The selected microphone ID is invalid. Select an input again.");
                cleanupAudioResources();
                return false;
            }
            for (const auto& candidate : QMediaDevices::audioInputs()) {
                if (candidate.id() == id) { device = candidate; break; }
            }
            if (device.isNull()) {
                qWarning() << "[MicStream] Selected audio input is unavailable; refusing fallback";
                errorMessage = tr("The selected microphone is unavailable. Reconnect it or select another input.");
                cleanupAudioResources();
                return false;
            }
        }
        if (device.isNull()) {
            qWarning() << "[MicStream] No default audio input device available";
            errorMessage = tr("No default microphone is available. Connect one or select an input.");
            cleanupAudioResources();
            return false;
        }

        if (!device.isFormatSupported(fmt)) {
            const QAudioFormat preferredFormat = device.preferredFormat();
            qWarning() << "[MicStream] Selected audio input does not support required format: 48000 Hz mono Int16"
                       << "device=" << device.description()
                       << "preferred=" << preferredFormat.sampleRate() << "Hz"
                       << preferredFormat.channelCount() << "channels"
                       << "sampleFormat=" << preferredFormat.sampleFormat();
            errorMessage = tr("The microphone does not support 48 kHz mono 16-bit audio.");
            cleanupAudioResources();
            return false;
        }

        qInfo() << "[MicStream] Using audio input device:" << device.description()
                << "format=" << fmt.sampleRate() << "Hz" << fmt.channelCount() << "channels";

        m_audioInput = new QAudioSource(device, fmt, this);
        m_audioInput->setBufferSize(PCM_FRAME_SIZE * 4);
        connect(m_audioInput, &QAudioSource::stateChanged, this, [this](QAudio::State state) {
            qInfo() << "[MicStream] Audio state changed state=" << state
                    << "error=" << m_audioInput->error();
            if (state == QAudio::StoppedState && m_audioInput->error() != QAudio::NoError) {
                if (m_starting) {
                    m_startFailed = true;
                } else if (m_started) {
                    m_started = false;
                    QMetaObject::invokeMethod(m_owner, [owner = m_owner] {
                        emit owner->captureFailed(tr("Microphone capture stopped. Check the selected device and permissions."));
                    }, Qt::QueuedConnection);
                }
            }
        });

        m_startFailed = false;
        m_starting = true;
        m_audioDevice = m_audioInput->start();
        if (!m_audioDevice || m_startFailed || m_audioInput->error() != QAudio::NoError) {
            m_starting = false;
            qWarning() << "[MicStream] Failed to start audio device error=" << m_audioInput->error();
            switch (m_audioInput->error()) {
            case QAudio::OpenError:
                errorMessage = tr("Could not open the microphone. Check device availability and operating system privacy permissions.");
                break;
            case QAudio::IOError:
                errorMessage = tr("A microphone input/output error occurred. Check the device connection.");
                break;
            case QAudio::FatalError:
                errorMessage = tr("The microphone audio backend reported a fatal error.");
                break;
            default:
                errorMessage = tr("Could not start microphone capture. Check the device and operating system privacy permissions.");
                break;
            }
            cleanupAudioResources();
            return false;
        }

        qInfo() << "[MicStream] Audio device initialized successfully";
        connect(m_audioDevice, &QIODevice::readyRead, this, &MicStreamWorker::onAudio);

        if (initializeMicrophoneStream() != 0) {
            m_starting = false;
            qWarning() << "[MicStream] initializeMicrophoneStream failed";
            errorMessage = tr("Could not initialize the microphone streaming connection.");
            cleanupAudioResources();
            return false;
        }
        m_streamInitialized = true;

        resetStatistics();
        m_partialBuffer.clear();
        m_queue.clear();
        m_audioContinuationPending = false;

        m_sendTimer = new QTimer(this);
        m_sendTimer->setInterval(20);
        connect(m_sendTimer, &QTimer::timeout, this, &MicStreamWorker::sendLoop);
        m_sendTimer->start();

        m_logTimer = new QTimer(this);
        m_logTimer->setInterval(5000);
        connect(m_logTimer, &QTimer::timeout, this, &MicStreamWorker::logSummary);
        m_logTimer->start();

        if (m_startFailed || m_audioInput->error() != QAudio::NoError) {
            m_starting = false;
            errorMessage = tr("Microphone capture stopped during startup. Check the selected device and permissions.");
            stop();
            return false;
        }
        m_starting = false;
        m_started = true;
        qInfo() << "[MicStream] start thread=" << QThread::currentThread()->objectName();
        return true;
    }

    void stop()
    {
        Q_ASSERT(QThread::currentThread() == thread());
        if (!m_audioInput && !m_encoder && !m_streamInitialized)
            return;

        m_starting = false;
        m_started = false;
        if (m_sendTimer)
            m_sendTimer->stop();
        if (m_logTimer)
            m_logTimer->stop();
        logSummary();
        cleanupAudioResources();

        if (m_streamInitialized) {
            destroyMicrophoneStream();
            m_streamInitialized = false;
        }

        m_partialBuffer.clear();
        m_queue.clear();
        m_audioContinuationPending = false;
        qInfo() << "[MicStream] stop";
    }

    QString errorMessage;

private:
    MicStream* m_owner;
    bool m_starting = false;
    bool m_startFailed = false;
    bool m_started = false;
    void cleanupAudioResources()
    {
        if (m_audioInput) {
            m_audioInput->stop();
            delete m_audioInput;
            m_audioInput = nullptr;
            m_audioDevice = nullptr;
        }
        if (m_encoder) {
            opus_encoder_destroy(m_encoder);
            m_encoder = nullptr;
        }
    }

    void onAudio()
    {
        if (!m_audioDevice || !m_encoder)
            return;

        QElapsedTimer callbackTimer;
        callbackTimer.start();

        QByteArray chunk = m_audioDevice->readAll();
        if (!chunk.isEmpty()) {
            m_partialBuffer.append(chunk);
            trimPcmBacklog();
            processPendingAudio();
        }

        m_maxAudioCallbackMs = qMax(m_maxAudioCallbackMs, callbackTimer.elapsed());
    }

    void trimPcmBacklog()
    {
        const int maxBytes = MAX_PENDING_PCM_FRAMES * PCM_FRAME_SIZE;
        if (m_partialBuffer.size() <= maxBytes)
            return;

        const int excessBytes = m_partialBuffer.size() - maxBytes;
        const int framesToDrop = (excessBytes + PCM_FRAME_SIZE - 1) / PCM_FRAME_SIZE;
        const int completeBytes = m_partialBuffer.size() - (m_partialBuffer.size() % PCM_FRAME_SIZE);
        const int bytesToDrop = qMin(framesToDrop * PCM_FRAME_SIZE, completeBytes);
        m_partialBuffer.remove(0, bytesToDrop);
        m_droppedPcmFrames += bytesToDrop / PCM_FRAME_SIZE;
    }

    void processPendingAudio()
    {
        if (!m_encoder)
            return;

        int processedFrames = 0;
        while (m_partialBuffer.size() >= PCM_FRAME_SIZE &&
               processedFrames < MAX_ENCODE_FRAMES_PER_PASS) {
            QByteArray pcm = m_partialBuffer.left(PCM_FRAME_SIZE);
            m_partialBuffer.remove(0, PCM_FRAME_SIZE);
            m_pcmBytes += pcm.size();

            unsigned char encoded[MAX_OPUS_SIZE];
            int len = opus_encode(m_encoder,
                                  reinterpret_cast<const opus_int16*>(pcm.constData()),
                                  PCM_FRAME_SAMPLES,
                                  encoded,
                                  MAX_OPUS_SIZE);
            if (len > 0) {
                while (m_queue.size() >= MAX_PENDING_OPUS_FRAMES) {
                    m_queue.dequeue();
                    m_droppedOpusFrames++;
                }
                m_queue.enqueue(QByteArray(reinterpret_cast<char*>(encoded), len));
                m_opusBytes += len;
            } else {
                qWarning() << "[MicStream] opus_encode failed len=" << len;
            }
            processedFrames++;
        }

        if (m_partialBuffer.size() >= PCM_FRAME_SIZE && !m_audioContinuationPending) {
            m_audioContinuationPending = true;
            QTimer::singleShot(0, this, [this]() {
                m_audioContinuationPending = false;
                processPendingAudio();
            });
        }
    }

    void sendLoop()
    {
        if (m_queue.isEmpty()) {
            m_idleLoops++;
            return;
        }

        int processedFrames = 0;
        while (!m_queue.isEmpty() && processedFrames < MAX_SEND_FRAMES_PER_PASS) {
            QByteArray opus = m_queue.dequeue();
            int opusLen = opus.size();

            opus.resize(((opusLen + 15) / 16) * 16);
            int rc = sendMicrophoneOpusData(reinterpret_cast<const unsigned char*>(opus.data()), opusLen);
            if (rc < 0) {
                qWarning() << "[MicStream] sendMicrophoneOpusData failed rc=" << rc;
            } else {
                m_sentPackets++;
                m_sentBytes += opusLen;
            }
            processedFrames++;
        }
    }

    void logSummary()
    {
        const int state = m_audioInput ? static_cast<int>(m_audioInput->state()) : -1;
        const int error = m_audioInput ? static_cast<int>(m_audioInput->error()) : -1;
        qInfo() << "[MicStream] 5s summary pcm=" << m_pcmBytes
                << "B opus=" << m_opusBytes
                << "B sent=" << m_sentPackets << "/" << m_sentBytes
                << "B idle=" << m_idleLoops
                << "queue=" << m_queue.size()
                << "pcmDrop=" << m_droppedPcmFrames
                << "opusDrop=" << m_droppedOpusFrames
                << "maxAudioMs=" << m_maxAudioCallbackMs
                << "state=" << state
                << "error=" << error;
        resetStatistics();
    }

    void resetStatistics()
    {
        m_pcmBytes = 0;
        m_opusBytes = 0;
        m_sentBytes = 0;
        m_sentPackets = 0;
        m_idleLoops = 0;
        m_droppedPcmFrames = 0;
        m_droppedOpusFrames = 0;
        m_maxAudioCallbackMs = 0;
    }

    QAudioSource *m_audioInput;
    QIODevice *m_audioDevice;
    OpusEncoder *m_encoder;
    QTimer *m_sendTimer;
    QTimer *m_logTimer;
    QQueue<QByteArray> m_queue;
    bool m_streamInitialized;
    bool m_audioContinuationPending;
    quint64 m_pcmBytes;
    quint64 m_opusBytes;
    quint64 m_sentBytes;
    int m_sentPackets;
    int m_idleLoops;
    int m_droppedPcmFrames;
    int m_droppedOpusFrames;
    qint64 m_maxAudioCallbackMs;
    QByteArray m_partialBuffer;
};

MicStream::MicStream(QObject *parent)
    : QObject(parent),
      m_thread(nullptr),
      m_worker(nullptr)
{
}

MicStream::~MicStream()
{
    stop();
}

bool MicStream::start(const QString& deviceIdHex)
{
    m_lastError.clear();
    if (m_thread) {
        m_lastError = tr("Microphone capture is already running.");
        return false;
    }

    // Keep the macOS permission request on the application thread. Touching
    // QMediaDevices and creating QAudioSource happens in the worker thread.
    if (!checkAndRequestMicrophonePermission()) {
        qWarning() << "[MicStream] Microphone permission denied";
        m_lastError = tr("Microphone permission denied. Check operating system privacy settings.");
        return false;
    }

    QThread *thread = new QThread(this);
    thread->setObjectName("Microphone Streaming Thread");
    MicStreamWorker *worker = new MicStreamWorker(this);
    worker->moveToThread(thread);
    connect(thread, &QThread::finished, worker, &QObject::deleteLater);
    thread->start();

    bool started = false;
    QString workerError;
    const bool invoked = QMetaObject::invokeMethod(worker, [worker, &started, &workerError, deviceIdHex]() {
        started = worker->start(deviceIdHex);
        workerError = worker->errorMessage;
    }, Qt::BlockingQueuedConnection);
    m_lastError = workerError;

    if (!invoked || !started) {
        if (m_lastError.isEmpty()) {
            m_lastError = tr("Could not start the microphone capture worker.");
        }
        qWarning() << "[MicStream] Failed to start microphone worker";
        thread->quit();
        thread->wait();
        delete thread;
        return false;
    }

    m_thread = thread;
    m_worker = worker;
    return true;
}

void MicStream::stop()
{
    if (!m_thread)
        return;

    Q_ASSERT(QThread::currentThread() != m_thread);
    if (m_worker && m_thread->isRunning()) {
        QMetaObject::invokeMethod(m_worker, [worker = m_worker]() {
            worker->stop();
        }, Qt::BlockingQueuedConnection);
    }

    m_thread->quit();
    m_thread->wait();
    delete m_thread;
    m_thread = nullptr;
    m_worker = nullptr;
}
