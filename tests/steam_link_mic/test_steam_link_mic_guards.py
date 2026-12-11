#!/usr/bin/env python3
"""Static guard regression for Steam Link without the Steam Link SDK."""
from pathlib import Path
import re

root = Path(__file__).resolve().parents[2]
cpp = (root / 'app/settings/streamingpreferences.cpp').read_text(encoding='utf-8')
hdr = (root / 'app/settings/streamingpreferences.h').read_text(encoding='utf-8')
qml = (root / 'app/gui/settings/PeripheralsSettingsPage.qml').read_text(encoding='utf-8')
session = (root / 'app/streaming/session.cpp').read_text(encoding='utf-8')
pro = (root / 'app/app.pro').read_text(encoding='utf-8')

def active(text, steam):
    # Only evaluate STEAM_LINK directives; preserve unrelated branches to scan
    # both possibilities conservatively.
    out, stack, enabled = [], [], True
    for line in text.splitlines():
        m = re.match(r'^\s*#\s*(ifn?def)\s+STEAM_LINK\s*$', line)
        if m:
            condition = steam if m.group(1) == 'ifdef' else not steam
            stack.append((enabled, condition, True))
            enabled = enabled and condition
        elif re.match(r'^\s*#\s*if(?:n?def)?\b', line):
            stack.append((enabled, True, False))
        elif re.match(r'^\s*#\s*else\b', line) and stack:
            parent, condition, ours = stack[-1]
            if ours:
                stack[-1] = (parent, not condition, ours)
                enabled = parent and not condition
        elif re.match(r'^\s*#\s*endif\b', line) and stack:
            parent, _, _ = stack.pop()
            enabled = parent
        elif enabled:
            out.append(line)
    assert not stack
    return '\n'.join(out)

sl = active(cpp, True)
normal = active(cpp, False)
assert not re.search(r'QMediaDevices|QAudioDevice|microphonelabels\.h', sl)
assert '#include <QMediaDevices>' in normal and 'QMediaDevices::audioInputs()' in normal
assert '&QMediaDevices::audioInputsChanged' in normal
body = re.search(r'QVariantList StreamingPreferences::microphoneInputs\(\) const\s*\{(.*?)\n\}', sl, re.S).group(1)
assert 'return result;' in body and 'result.append' not in body
assert 'Q_PROPERTY(bool microphoneAvailable READ microphoneAvailable CONSTANT)' in hdr
assert 'visible: StreamingPreferences.microphoneAvailable' in qml
assert 'm_StreamConfig.enableMic = m_Preferences->enableMicrophone;' in active(session, True)
assert 'm_StreamConfig.enableMic = m_Preferences->enableMicrophone;' in active(session, False)
assert re.search(r'!config_SL\s*:\s*QT\s*\+=\s*multimedia', pro)
assert re.search(r'config_SL\s*\{[\s\S]*?DEFINES\s*\+=.*\bSTEAM_LINK\b', pro)
print('PASS static STEAM_LINK multimedia guards and QML/session capability')
