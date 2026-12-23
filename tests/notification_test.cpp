#include "../src/notification.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusArgument>
#include <QDBusMessage>
#include <QDBusVirtualObject>
#include <QEventLoop>
#include <QTimer>

#include <cassert>

class MockNotifications : public QDBusVirtualObject {
public:
    QString introspect(const QString &) const override { return QString(); }

    bool handleMessage(const QDBusMessage &message, const QDBusConnection &connection) override
    {
        assert(message.member() == QLatin1String("Notify"));
        const QList<QVariant> args = message.arguments();
        assert(args.size() == 8);
        assert(args[0].toString() == QStringLiteral("KvadraToys"));
        assert(args[2].toString() == QStringLiteral("ru.arpolend.KvadraToys"));
        assert(args[3].toString() == QString::fromUtf8("Снимок экрана"));
        assert(args[4].toString() == QString::fromUtf8("Снимок сохранён"));
        const QVariantMap hints = qdbus_cast<QVariantMap>(args[6].value<QDBusArgument>());
        assert(hints.value(QStringLiteral("transient")).toBool());
        assert(hints.value(QStringLiteral("desktop-entry")).toString()
               == QStringLiteral("ru.arpolend.KvadraToys"));
        assert(args[7].toInt() == 4000);
        ++received;
        return connection.send(message.createReply(QVariant::fromValue(uint(42))));
    }

    int received = 0;
};

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QDBusConnection connection = QDBusConnection::sessionBus();
    assert(connection.isConnected());
    MockNotifications service;
    assert(connection.registerService(QStringLiteral("org.freedesktop.Notifications")));
    assert(connection.registerVirtualObject(QStringLiteral("/org/freedesktop/Notifications"), &service));

    auto run = [&]() {
        QString error;
        bool finished = false;
        QEventLoop loop;
        notifyScreenshot(&app, [&](const QString &result) {
            error = result;
            finished = true;
            loop.quit();
        });
        QTimer::singleShot(3000, &loop, &QEventLoop::quit);
        loop.exec();
        assert(finished);
        return error;
    };

    assert(run().isEmpty());
    assert(service.received == 1);
    assert(connection.unregisterService(QStringLiteral("org.freedesktop.Notifications")));
    assert(!run().isEmpty());
}
