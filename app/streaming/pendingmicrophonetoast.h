#pragma once

#include <QString>
#include <QtGlobal>

// One bounded, session-thread-owned retry slot for important microphone errors.
// Monotonic time is supplied by the caller, so tests do not need an event loop.
class PendingMicrophoneToast {
public:
    void set(const QString& message, int durationMs, quint32 nowMs) {
        m_message = message;
        m_durationMs = durationMs;
        m_startedMs = nowMs;
    }
    bool pending() const { return !m_message.isEmpty(); }
    bool expired(quint32 nowMs) const { return pending() && quint32(nowMs - m_startedMs) >= 30000; }
    const QString& message() const { return m_message; }
    int durationMs() const { return m_durationMs; }
    void clear() { m_message.clear(); }
private:
    QString m_message;
    int m_durationMs = 0;
    quint32 m_startedMs = 0;
};
