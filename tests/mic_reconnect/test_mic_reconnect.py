#!/usr/bin/env python3
"""Static integration checks; dynamic intent behavior lives in main.cpp."""
from pathlib import Path
root = Path(__file__).resolve().parents[2]
s = (root / "app/streaming/session.cpp").read_text(encoding="utf-8")
mic = (root / "app/streaming/micstream.cpp").read_text(encoding="utf-8")
r = s.split("bool Session::tryReconnect()", 1)[1].split("struct HostConnectionInfoSnapshot", 1)[0]
stop = mic.split("void MicStream::stop()", 1)[1]
assert r.index("stopMicrophone();") < r.index("LiStopConnection();")
assert "Qt::BlockingQueuedConnection" in stop and "m_thread->wait()" in stop
success = r.split("if (reconnected)", 1)[1].split("return true;", 1)[0]
assert "m_MicrophoneIntent.reconnected();" in success
assert "m_MicrophoneIntent.cancel();" in r.split("return true;", 1)[1]
loop = s.split("    SDL_Event event;\n    for (;;) {", 1)[1]
assert loop.index("m_MicrophoneIntent.pending()") < loop.index("SDL_WaitEventTimeout")
assert "m_MicrophoneIntent" not in s.split("bool Session::startConnectionAsync()", 1)[1].split("void Session::flushWindowEvents()", 1)[0]
assert "QObject::connect(thread, &QThread::finished, this, &Session::exec)" in s
print("mic_reconnect integration=passed (static)")

assert "updateMicrophoneState(m_MicStream != nullptr)" not in s
state_call = "updateMicrophoneState(m_MicrophoneIntent.desired(), m_MicrophoneIntent.recovering())"
assert s.count(state_call) == 6
assert r.index("m_MicrophoneIntent.beginReconnect();") < r.index("stopMicrophone();")
fault = loop.split("if (m_PendingMicFailureSource)", 1)[1].split("// Run outside nested Qt", 1)[0]
assert "m_MicrophoneIntent.captureFailed();" in fault
assert "m_MicrophoneIntent.applied(false);" not in fault
toggle = s.split("case OverlayMenuPanel::MenuAction::ToggleMicrophone:", 1)[1].split("return;", 1)[0]
assert toggle.index("m_MicrophoneIntent.toggle()") < toggle.index(state_call)
print("microphone overlay intent integration=passed (static)")
