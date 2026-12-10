#include "../../app/backend/usbforwardingtunnel.h"
#include <QCoreApplication>
#include <QDebug>

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    UsbForwarding::TunnelConfig cfg;
    cfg.host = QStringLiteral("127.0.0.1");
    cfg.port = 47996;
    cfg.sessionToken = QByteArrayLiteral("token");
    cfg.localPort = 3240;
    const QByteArray valid[] = {"1-9:0", "1-1", "Aa0.-:", QByteArray(31, 'a')};
    const QByteArray invalid[] = {QByteArray(), QByteArray(32, 'a'), "1/9", "1 9", "1;id", "1&x", "1|x", "$(id)", "1\"x", "1\nx", QByteArray("1\0x", 3), QByteArray::fromHex("c3a9")};
    for (const auto &id : valid) { cfg.busId = id; if (!cfg.valid()) { qCritical() << "rejected valid" << id; return 1; } }
    for (const auto &id : invalid) { cfg.busId = id; if (cfg.valid()) { qCritical() << "accepted invalid" << id; return 1; } }
    qInfo() << "PASS USB busid allowlist and length";
    return 0;
}
