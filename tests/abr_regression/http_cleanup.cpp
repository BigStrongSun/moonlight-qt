#include "../../app/streaming/abrreplycleanup.h"
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QTcpServer>
#include <QTcpSocket>
#include <QThread>
#include <QUrl>
#include <cstdio>

static bool waitUntil(const std::function<bool()> &predicate, int ms) {
    QElapsedTimer timer; timer.start();
    while (!predicate() && timer.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
        QThread::msleep(1);
    }
    return predicate();
}
int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTcpServer server;
    if (!server.listen(QHostAddress::LocalHost, 0)) { std::fprintf(stderr, "listen failed: %s\n", qPrintable(server.errorString())); return 1; }
    int requests = 0;
    QObject::connect(&server, &QTcpServer::newConnection, [&] {
        while (auto *socket = server.nextPendingConnection()) {
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [&, socket] {
                QByteArray data = socket->property("received").toByteArray() + socket->readAll();
                socket->setProperty("received", data);
                if (!data.contains("\r\n\r\n")) return;
                if (socket->property("handled").toBool()) return;
                socket->setProperty("handled", true);
                ++requests;
                if (data.startsWith("GET /hold ")) return;
                socket->write("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nConnection: close\r\n\r\nOK");
                socket->disconnectFromHost();
            });
        }
    });
    QObject abrOwner, unrelatedOwner;
    QNetworkAccessManager abr(&abrOwner), unrelated(&unrelatedOwner);
    auto url = [&](const char *path) { return QUrl(QString("http://127.0.0.1:%1%2").arg(server.serverPort()).arg(path)); };
    QPointer<QNetworkReply> pending = abr.get(QNetworkRequest(url("/hold")));
    if (!waitUntil([&] { return requests == 1; }, 3000)) return 2;
    QPointer<QNetworkReply> other = unrelated.get(QNetworkRequest(url("/other")));
    if (!waitUntil([&] { return other && other->isFinished(); }, 3000)) return 3;
    other->deleteLater();
    for (int i = 0; i < 25; ++i) {
        QPointer<QNetworkReply> done = abr.get(QNetworkRequest(url("/ok")));
        if (!waitUntil([&] { return done && done->isFinished(); }, 3000)) return 4;
        if (done->error() != QNetworkReply::NoError || done->readAll() != "OK") return 5;
        done->deleteLater();
        drainCompletedAbrReplies(&abrOwner);
        if (done || !pending || !other) return 6;
    }
    if (requests != 27 || abrOwner.findChildren<QNetworkReply *>().size() != 1) return 7;
    // Destroying the manager while a response is pending must reclaim it.
    pending->abort();
    delete pending.data();
    if (pending) return 8;
    std::puts("abr_cleanup_http_integration=passed (loopback HTTP; not TLS or Session)");
    return 0;
}
