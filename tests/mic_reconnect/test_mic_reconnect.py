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
assert s.count("updateMicrophoneState(m_MicrophoneIntent.desired())") == 3
toggle = s.split("case OverlayMenuPanel::MenuAction::ToggleMicrophone:", 1)[1].split("return;", 1)[0]
assert toggle.index("m_MicrophoneIntent.toggle()") < toggle.index("updateMicrophoneState(m_MicrophoneIntent.desired())")
print("microphone overlay intent integration=passed (static)")
