#!/usr/bin/env python3
"""Structural regression checks for the async ABR contract (no live session)."""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
session = (root / "app/streaming/session.cpp").read_text(encoding="utf-8")
http = (root / "app/backend/nvhttp.cpp").read_text(encoding="utf-8")

def body(source, start, end):
    return source.split(start, 1)[1].split(end, 1)[0]

send = body(session, "void Session::sendSunshineAbrFeedback()", "void Session::notifyMouseEmulationMode")
stop = body(session, "void Session::stopSunshineAbr()", "void Session::startFileMappingUxProbe")
pump = body(session, "auto qtUiNeedsEventProcessing", "auto processQtEventsDuringStream")
post = body(http, "NvHTTP::postAbrFeedbackAsync", "NvHTTP::openConnection(")
assert "m_AbrFeedbackInFlight->load()" in pump, "pending ABR must enable Qt pump"
assert "PairedCertificate::matches(pinnedCert" in send, "successful responses require a pin"
assert "reply->abort()" in stop and "delete m_AbrHttp" in stop and "m_AbrHttp = nullptr" in stop
assert "QObject::disconnect(reply, nullptr, this, nullptr)" in stop
assert post.index("PairedCertificate::enforce(") < post.index("m_Nam->post(")
assert "disconnect(pinnedConnection)" in post
print("abr_regression=passed (structural only)")
