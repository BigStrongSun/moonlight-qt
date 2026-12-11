#pragma once

// Owned exclusively by the Session event thread. Worker threads never touch it.
class MicrophoneIntent {
public:
    explicit MicrophoneIntent(bool enabled) : m_desired(enabled), m_pending(enabled) {}
    void toggle() { m_desired = !m_desired; m_pending = true; }
    void beginReconnect() { m_reconnecting = true; }
    void reconnected() { m_pending = true; }
    void cancel() { m_desired = false; m_pending = false; m_reconnecting = false; }
    bool recovering() const { return m_reconnecting && m_desired; }
    bool pending() const { return m_pending; }
    bool desired() const { return m_desired; }
    void applied(bool actual) { m_desired = actual; m_pending = false; m_reconnecting = false; }
    // A fault belongs to the old capture, not to an already queued user action.
    // With no pending action, reflect the stopped capture without retrying.
    void captureFailed() { if (!m_pending) m_desired = false; }
private:
    bool m_desired;
    bool m_pending;
    bool m_reconnecting = false;
};
