#pragma once

// Owned exclusively by the Session event thread. Worker threads never touch it.
class MicrophoneIntent {
public:
    explicit MicrophoneIntent(bool enabled) : m_desired(enabled), m_pending(enabled) {}
    void toggle() { m_desired = !m_desired; m_pending = true; }
    void reconnected() { m_pending = true; }
    void cancel() { m_pending = false; }
    bool pending() const { return m_pending; }
    bool desired() const { return m_desired; }
    void applied(bool actual) { m_desired = actual; m_pending = false; }
private:
    bool m_desired;
    bool m_pending;
};
