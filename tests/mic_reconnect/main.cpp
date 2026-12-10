#include "../../app/streaming/microphoneintent.h"
#include <cassert>
#include <vector>

struct Harness {
    MicrophoneIntent intent;
    bool worker = false;
    std::vector<int> events;
    explicit Harness(bool initial) : intent(initial) {}
    void pump(bool startSucceeds = true) {
        if (!intent.pending()) return;
        worker = intent.desired() && startSucceeds;
        intent.applied(worker);
    }
    void disconnect() { worker = false; events.push_back(1); events.push_back(2); }
    void reconnected() { intent.reconnected(); }
};
int main() {
    Harness on(true); on.pump(); assert(on.worker);
    on.disconnect(); assert((on.events == std::vector<int>{1,2}));
    on.reconnected(); on.pump(); assert(on.worker);
    Harness off(false); off.pump(); off.disconnect(); off.reconnected(); off.pump(); assert(!off.worker);
    on.disconnect(); assert(on.intent.desired() && !on.worker); // menu shows requested state
    on.intent.toggle(); assert(!on.intent.desired()); // one click turns requested state off
    on.reconnected(); on.pump(); assert(!on.worker);
    off.disconnect(); off.intent.toggle(); off.reconnected(); off.pump(); assert(off.worker);
    off.disconnect(); off.intent.toggle(); off.intent.toggle(); off.reconnected(); off.pump(); assert(off.worker);
    off.disconnect(); off.intent.toggle(); off.intent.cancel(); off.pump(); assert(!off.worker);
    Harness failing(true); failing.pump(false); assert(!failing.worker && !failing.intent.desired()); // UI resets on failure
    failing.disconnect(); failing.reconnected(); failing.pump(); assert(!failing.worker);
    Harness idle(false); idle.intent.toggle(); idle.pump(); assert(idle.worker); // no SDL event
}
