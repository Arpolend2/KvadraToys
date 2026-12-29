#include "inputgrabber.h"
#include "filesearch.h"
#include "keyboardshortcut.h"
#include "linuxinput.h"
#include "notification.h"
#include "orientationlock.h"
#include "screenshot.h"

#include <auroraapp.h>
#include <QGuiApplication>
#include <QOrientationSensor>
#include <QQmlContext>
#include <QQmlPropertyMap>
#include <QQuickView>
#include <QQuickItem>
#include <QScopedPointer>
#include <QTimer>
#include <QDebug>
#include <QStandardPaths>
#include <QSettings>
#include <functional>

int main(int argc, char **argv)
{
    QScopedPointer<QGuiApplication> app(Aurora::Application::application(argc, argv));
    app->setOrganizationName(QStringLiteral("ru.arpolend"));
    app->setApplicationName(QStringLiteral("KvadraToys"));
    app->setApplicationDisplayName(QStringLiteral("KvadraToys"));

    LinuxInput backend;
    InputGrabber grabber(backend);
    QSettings settings;
    OrientationLock orientationLock;
    orientationLock.setManual(settings.value(QStringLiteral("keyboard/manualLock"), false).toBool());
    QQmlPropertyMap inputGuard;
    inputGuard.insert(QStringLiteral("locked"), orientationLock.shouldLock());
    inputGuard.insert(QStringLiteral("deviceLocked"), grabber.locked());
    inputGuard.insert(QStringLiteral("toggle"), false);
    inputGuard.insert(QStringLiteral("error"), QString());
    inputGuard.insert(QStringLiteral("shortcutError"), QString());
    inputGuard.insert(QStringLiteral("orientationError"), QString::fromUtf8("Ожидание ориентации устройства."));
    inputGuard.insert(QStringLiteral("portrait"), false);
    inputGuard.insert(QStringLiteral("notice"), QString());

    KeyboardShortcut shortcut(grabber, backend);
    Screenshot screenshot;
    screenshot.setResultHandler([&](const QString &message, bool success) {
        inputGuard.insert(QStringLiteral("notice"),
                          success ? QString::fromUtf8("Снимок сохранён: ") + message : QString());
        inputGuard.insert(QStringLiteral("error"), success ? QString() : message);
        if (success) {
            const QString notice = inputGuard.value(QStringLiteral("notice")).toString();
            notifyScreenshot(app.data(), [&, notice](const QString &error) {
                if (!error.isEmpty()) {
                    qWarning() << "Не удалось показать уведомление:" << error;
                    if (inputGuard.value(QStringLiteral("notice")).toString() == notice)
                        inputGuard.insert(QStringLiteral("error"),
                                          QString::fromUtf8("Не удалось показать уведомление: ") + error);
                }
            });
        } else {
            qWarning() << message;
        }
    });
    shortcut.setScreenshotTriggered([&]() { screenshot.capture(); });
    const auto setShortcutError = [&](const std::string &error) {
        const QString message = error.empty() ? QString()
            : QString::fromUtf8("Сочетание Q+W+E+R недоступно: ") + QString::fromUtf8(error.c_str());
        if (!message.isEmpty() && inputGuard.value(QStringLiteral("shortcutError")).toString() != message)
            qWarning() << message;
        inputGuard.insert(QStringLiteral("shortcutError"), message);
    };
    const auto startShortcut = [&]() {
        std::string error;
        shortcut.start(error);
        setShortcutError(error);
    };
    const auto reconcile = [&]() {
        const bool shouldLock = orientationLock.shouldLock();
        inputGuard.insert(QStringLiteral("locked"), shouldLock);
        inputGuard.insert(QStringLiteral("deviceLocked"), grabber.locked());
        if (shouldLock == grabber.locked()) {
            if (!shouldLock && !shortcut.running())
                startShortcut();
            return;
        }
        shortcut.stop();
        std::string error;
        if (shouldLock) {
            grabber.lock(error);
        } else {
            grabber.unlock();
        }
        inputGuard.insert(QStringLiteral("locked"), orientationLock.shouldLock());
        inputGuard.insert(QStringLiteral("deviceLocked"), grabber.locked());
        const QString message = QString::fromUtf8(error.c_str());
        if (!message.isEmpty() && inputGuard.value(QStringLiteral("error")).toString() != message)
            qWarning() << message;
        inputGuard.insert(QStringLiteral("error"), message);
        startShortcut();
    };
    const std::function<void()> toggle = [&]() {
        if (!orientationLock.toggleManual()) {
            startShortcut();
            return;
        }
        settings.setValue(QStringLiteral("keyboard/manualLock"), orientationLock.manual());
        settings.sync();
        if (settings.status() != QSettings::NoError)
            qWarning() << "Не удалось сохранить состояние блокировки клавиатуры:" << settings.status();
        reconcile();
    };
    shortcut.setTriggered(toggle);
    shortcut.setError(setShortcutError);
    QObject::connect(&inputGuard, &QQmlPropertyMap::valueChanged, app.data(),
                     [&](const QString &key, const QVariant &) {
        if (key == QLatin1String("toggle"))
            toggle();
    });
    startShortcut();

    QOrientationSensor orientationSensor;
    orientationSensor.setAlwaysOn(true);
    QObject::connect(&orientationSensor, &QSensor::readingChanged, app.data(), [&]() {
        const QOrientationReading *reading = orientationSensor.reading();
        if (!reading)
            return;
        orientationLock.observe(reading->orientation());
        inputGuard.insert(QStringLiteral("portrait"), orientationLock.portrait());
        if (orientationLock.known())
            inputGuard.insert(QStringLiteral("orientationError"), QString());
        reconcile();
    });
    QObject::connect(&orientationSensor, &QSensor::sensorError, app.data(), [&](int error) {
        inputGuard.insert(QStringLiteral("orientationError"),
                          QString::fromUtf8("Ошибка датчика ориентации: %1").arg(error));
        qWarning() << "Ошибка датчика ориентации:" << error;
    });
    const auto startOrientation = [&]() {
        if (!orientationSensor.start()) {
            inputGuard.insert(QStringLiteral("orientationError"),
                              QString::fromUtf8("Датчик ориентации недоступен."));
            qWarning() << "Датчик ориентации недоступен:" << orientationSensor.error();
        }
    };
    startOrientation();

    int sensorRetry = 0;
    QTimer monitor;
    QObject::connect(&monitor, &QTimer::timeout, app.data(), [&]() {
        if (grabber.locked() && !grabber.checkConnected()) {
            shortcut.stop();
            inputGuard.insert(QStringLiteral("locked"), orientationLock.shouldLock());
            inputGuard.insert(QStringLiteral("deviceLocked"), false);
            inputGuard.insert(QStringLiteral("error"),
                              QString::fromUtf8("Устройство отключено; состояние блокировки сохранено."));
            qWarning() << "Устройство отключено; состояние блокировки сохранено.";
        }
        if (orientationLock.shouldLock() && !grabber.locked())
            reconcile();
        if (!shortcut.running())
            startShortcut();
        if (!orientationSensor.isActive()) {
            inputGuard.insert(QStringLiteral("orientationError"),
                              QString::fromUtf8("Датчик ориентации недоступен."));
            if (++sensorRetry >= 5) {
                sensorRetry = 0;
                startOrientation();
            }
        } else {
            sensorRetry = 0;
        }
    });
    monitor.start(1000);

    FileSearch fileSearch({
        QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation),
        QStandardPaths::writableLocation(QStandardPaths::DownloadLocation),
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)
    });
    QScopedPointer<QQuickView> view(Aurora::Application::createView());
    view->rootContext()->setContextProperty(QStringLiteral("fileSearch"), &fileSearch);
    view->rootContext()->setContextProperty(QStringLiteral("inputGuard"), &inputGuard);
    view->setResizeMode(QQuickView::SizeRootObjectToView);
    view->setSource(QUrl(QStringLiteral("file:///usr/share/ru.arpolend.KvadraToys/qml/Main.qml")));
    if (view->status() == QQuickView::Error)
        return 1;
    shortcut.setLongStartTriggered([&]() {
        if (!QMetaObject::invokeMethod(view->rootObject(), "openHints"))
            qWarning() << "Не удалось открыть страницу сочетаний Start.";
        view->raise();
        view->showFullScreen();
        view->requestActivate();
    });
    shortcut.setSearchTriggered([&]() {
        if (!QMetaObject::invokeMethod(view->rootObject(), "openSearch"))
            qWarning() << "Не удалось открыть страницу поиска.";
        view->raise();
        view->showFullScreen();
        view->requestActivate();
    });
    QObject::connect(view.data(), &QWindow::activeChanged, app.data(), [&]() {
        if (view->isActive() &&
            !QMetaObject::invokeMethod(view->rootObject(), "focusCurrentSearch"))
            qWarning() << "Не удалось активировать поле поиска.";
    });
    view->show();
    return app->exec();
}
