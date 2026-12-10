#include "../../app/streaming/abrreplycleanup.h"
#include <QBuffer>
#include <QCoreApplication>
#include <QPointer>
#include <QUrl>
#include <cstdio>

class FakeReply : public QNetworkReply {
public:
    FakeReply(QObject *parent, bool done) : QNetworkReply(parent) {
        setUrl(QUrl("https://example.test/"));
        setFinished(done);
        open(QIODevice::ReadOnly);
    }
    void abort() override { setFinished(true); }
protected:
    qint64 readData(char *, qint64) override { return -1; }
};

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QObject owner, unrelatedOwner;
    QPointer<FakeReply> done = new FakeReply(&owner, true);
    QPointer<FakeReply> pending = new FakeReply(&owner, false);
    QPointer<FakeReply> other = new FakeReply(&unrelatedOwner, true);
    done->deleteLater(); pending->deleteLater(); other->deleteLater();
    drainCompletedAbrReplies(&owner);
    if (done || !pending || !other) return 1;
    QPointer<FakeReply> first = new FakeReply(&owner, true);
    QPointer<FakeReply> second = new FakeReply(&owner, true);
    QObject::connect(first.data(), &QObject::destroyed, &owner, [&second] {
        delete second.data();
    });
    first->deleteLater();
    second->deleteLater();
    drainCompletedAbrReplies(&owner);
    if (first || second) return 3;
    // Run many completed requests in a manual event-pump style loop; no
    // per-request reply must remain attached to the ABR owner.
    for (int i = 0; i != 1000; ++i) {
        auto *reply = new FakeReply(&owner, true);
        reply->deleteLater();
        drainCompletedAbrReplies(&owner);
    }
    if (owner.findChildren<QNetworkReply *>().size() != 1) return 2;
    std::puts("abr_cleanup_dynamic=passed");
    return 0;
}
