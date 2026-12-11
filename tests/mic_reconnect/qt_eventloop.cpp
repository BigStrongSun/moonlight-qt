#include "../../app/streaming/microphoneintent.h"
#include <QCoreApplication>
#include <QTimer>
#include <QPointer>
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
        case 7: {
            // Fault with no user action stops without automatic restart.
            MicrophoneIntent i(true); i.applied(true); i.captureFailed();
            require(!i.desired() && !i.pending(), "fault alone stays stopped");
            break;
        }
        case 8: {
            // Failure queued, followed by off/on before deferred processing.
            MicrophoneIntent i(true); i.applied(true); i.toggle(); i.toggle();
            i.captureFailed();
            require(i.desired() && i.pending(), "pending on survives fault");
            i.applied(true); require(i.desired() && !i.pending(), "pending on applied");
            break;
        }
        case 9: {
            MicrophoneIntent i(true); i.applied(true); i.toggle(); i.captureFailed();
            require(!i.desired() && i.pending(), "pending off survives fault");
            i.applied(false); require(!i.desired() && !i.pending(), "pending off applied");
            break;
        }
        case 10: {
            MicrophoneIntent i(true); i.applied(true); i.captureFailed();
            i.toggle(); require(i.desired() && i.pending(), "new toggle after fault restarts");
            break;
        }
        case 11: {
            // Mimic Session's queued fault source + generation guard.
            QObject oldSource, newSource;
            QPointer<QObject> source(&oldSource);
            QObject* current = &newSource;
            const unsigned faultGeneration = 1, currentGeneration = 2;
            MicrophoneIntent i(true); i.applied(true);
            QMetaObject::invokeMethod(&app, [&, source, faultGeneration, currentGeneration, current] {
                if (source && source == current && faultGeneration == currentGeneration) i.captureFailed();
            }, Qt::QueuedConnection);
            QCoreApplication::sendPostedEvents(&app, QEvent::MetaCall);
            require(i.desired() && !i.pending(), "old instance fault ignored");
            break;
        }
        case 12: {
            MicrophoneIntent i(true); i.applied(true); i.beginReconnect();
            require(i.recovering() && i.desired(), "active capture shows recovering");
            i.toggle(); require(!i.recovering() && !i.desired(), "turning off cancels visual recovery");
            i.toggle(); require(i.recovering() && i.desired(), "turning on shows recovering again");
            i.reconnected(); require(i.recovering(), "pending restart remains recovering");
            i.applied(true); require(!i.recovering() && i.desired(), "successful restart exits recovery");
            i.beginReconnect(); i.reconnected(); i.applied(false);
            require(!i.recovering() && !i.desired(), "failed capture exits recovery");
            i.toggle(); i.beginReconnect(); require(i.recovering(), "enabled intent enters recovery before cancel");
            i.cancel(); require(!i.recovering() && !i.desired() && !i.pending(), "cancel reports stopped capture");
            break;
        }
        case 13: std::puts("microphone_qt_eventloop=passed (intent integration only)"); app.quit(); break;
        }
    });
    timer.start();
    QTimer::singleShot(5000, [] { std::fputs("FAIL: timed out\n", stderr); std::exit(2); });
    return app.exec();
}
