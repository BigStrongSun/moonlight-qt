#pragma once

#include <QObject>
class QThread;
class MicStreamWorker;

class MicStream : public QObject
{
    Q_OBJECT

public:
    explicit MicStream(QObject *parent = nullptr);
    ~MicStream();

    bool start(const QString& deviceIdHex = {});
    void stop();
    QString lastError() const { return m_lastError; }

signals:
    void captureFailed(const QString& message);

private:
    QString m_lastError;
    QThread *m_thread;
    MicStreamWorker *m_worker;
};
