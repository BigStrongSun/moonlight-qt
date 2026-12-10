#include "../../app/streaming/microphoneintent.h"
#include <QCoreApplication>
#include <QTimer>
#include <cstdio>
#include <cstdlib>

static void require(bool ok, const char *message) {
    if (!ok) { std::fprintf(stderr, "FAIL: %s\n", message); std::exit(1); }
}

// Exercise the production state object through real queued Qt events, without
// constructing Session, opening an audio device, or connecting to a host.
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    MicrophoneIntent intent(true);
    bool worker = false;
    int step = 0;
    auto apply = [&](bool startSucceeds = true) {
        if (!intent.pending()) return;
        worker = intent.desired() && startSucceeds;
        intent.applied(worker);
    };
    QTimer timer;
    timer.setInterval(0);
    QObject::connect(&timer, &QTimer::timeout, [&] {
        switch (step++) {
        case 0: apply(); require(worker && intent.desired(), "initial start"); break;
        case 1: worker = false; require(intent.desired(), "disconnect preserves user intent"); break;
        case 2: intent.toggle(); require(!intent.desired(), "user turns off while disconnected"); break;
        case 3: intent.reconnected(); apply(); require(!worker && !intent.desired(), "reconnect retains off"); break;
        case 4: intent.toggle(); apply(false); require(!worker && !intent.desired(), "failed start resets intent"); break;
        case 5: intent.toggle(); intent.toggle(); require(!intent.desired(), "two queued toggles"); break;
        case 6: intent.cancel(); apply(); require(!worker && !intent.pending(), "cancel prevents pending action"); break;
        case 7: std::puts("microphone_qt_eventloop=passed (intent integration only)"); app.quit(); break;
        }
    });
    timer.start();
    QTimer::singleShot(5000, [] { std::fputs("FAIL: timed out\n", stderr); std::exit(2); });
    return app.exec();
}
