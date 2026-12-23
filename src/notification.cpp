#include "notification.h"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QObject>
#include <QStringList>
#include <QVariantMap>

void notifyScreenshot(QObject *context, const std::function<void(const QString &)> &finished)
{
    QDBusMessage message = QDBusMessage::createMethodCall(
                QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("/org/freedesktop/Notifications"),
                QStringLiteral("org.freedesktop.Notifications"),
                QStringLiteral("Notify"));
    QVariantMap hints;
    hints.insert(QStringLiteral("transient"), true);
    hints.insert(QStringLiteral("desktop-entry"), QStringLiteral("ru.arpolend.KvadraToys"));
    message << QStringLiteral("KvadraToys") << uint(0)
            << QStringLiteral("ru.arpolend.KvadraToys")
            << QString::fromUtf8("Снимок экрана")
            << QString::fromUtf8("Снимок сохранён")
            << QStringList() << hints << int(4000);
    auto *watcher = new QDBusPendingCallWatcher(
                QDBusConnection::sessionBus().asyncCall(message), context);
    QObject::connect(watcher, &QDBusPendingCallWatcher::finished, context,
                     [watcher, finished](QDBusPendingCallWatcher *) {
        QDBusPendingReply<uint> reply = *watcher;
        if (finished)
            finished(reply.isError() ? reply.error().message() : QString());
        watcher->deleteLater();
    });
}
