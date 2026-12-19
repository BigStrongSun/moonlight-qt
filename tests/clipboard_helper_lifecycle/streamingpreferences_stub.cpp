#include "settings/streamingpreferences.h"

// The clipboard helper lifecycle test drives ClipboardHelperClient, which reads
// the sync toggles through StreamingPreferences::get(). The test never exercises
// preferences themselves, so returning the "no preferences yet" null instance
// satisfies the linker without dragging in the full streamingpreferences.cpp
// dependency graph (multimedia, settings, mousemode, ...).
StreamingPreferences* StreamingPreferences::get(QQmlEngine*)
{
    return nullptr;
}
