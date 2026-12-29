#include <QGuiApplication>
#include <QDesktopServices>
#include <QElapsedTimer>
#include <QUrlQuery>
#include <QFile>
#include <QFileInfo>
#include <QTemporaryDir>
#include <QJSEngine>
#include <QJSValue>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQmlPropertyMap>
#include <QQuickItem>
#include <QQuickImageProvider>
#include <QKeyEvent>
#include <QQuickView>
#include <QXmlStreamReader>
#include <qqml.h>

#include <cassert>
#include "../src/filesearch.h"
#include "suggestionnetwork.h"

class ThemeImages : public QQuickImageProvider
{
public:
    ThemeImages() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &, QSize *size, const QSize &) override
    {
        QImage image(48, 48, QImage::Format_ARGB32);
        image.fill(Qt::white);
        *size = image.size();
        return image;
    }
};

class UrlReceiver : public QObject
{
    Q_OBJECT
public:
    QUrl url;
public slots:
    void receive(const QUrl &value) { url = value; }
};

QJSValue testTheme(QQmlEngine *, QJSEngine *engine)
{
    QJSValue theme = engine->newObject();
    theme.setProperty(QStringLiteral("paddingLarge"), 12);
    theme.setProperty(QStringLiteral("paddingMedium"), 8);
    theme.setProperty(QStringLiteral("horizontalPageMargin"), 12);
    theme.setProperty(QStringLiteral("fontSizeSmall"), 16);
    theme.setProperty(QStringLiteral("iconSizeMedium"), 48);
    theme.setProperty(QStringLiteral("errorColor"), QStringLiteral("red"));
    theme.setProperty(QStringLiteral("primaryColor"), QStringLiteral("white"));
    theme.setProperty(QStringLiteral("highlightColor"), QStringLiteral("blue"));
    theme.setProperty(QStringLiteral("LightOnDark"), 0);
    theme.setProperty(QStringLiteral("colorScheme"), 0);
    return theme;
}

QJSValue testOrientation(QQmlEngine *, QJSEngine *engine)
{
    QJSValue orientation = engine->newObject();
    orientation.setProperty(QStringLiteral("All"), 0);
    return orientation;
}

QJSValue testPageStatus(QQmlEngine *, QJSEngine *engine)
{
    QJSValue status = engine->newObject();
    status.setProperty(QStringLiteral("Active"), 1);
    return status;
}

QJSValue testPageStackAction(QQmlEngine *, QJSEngine *engine)
{
    QJSValue action = engine->newObject();
    action.setProperty(QStringLiteral("Immediate"), 0);
    return action;
}

QJSValue testTruncation(QQmlEngine *, QJSEngine *engine)
{
    QJSValue value = engine->newObject();
    value.setProperty(QStringLiteral("Fade"), 0);
    return value;
}

bool validSvg(const QString &path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return false;
    QXmlStreamReader xml(&file);
    bool root = false;
    while (!xml.atEnd()) {
        xml.readNext();
        if (xml.isStartElement() && !root)
            root = xml.name() == QLatin1String("svg");
    }
    return root && !xml.hasError();
}

QQuickItem *itemByName(QQuickItem *root, const QString &name)
{
    if (root->objectName() == name)
        return root;
    for (QQuickItem *child : root->childItems())
        if (QQuickItem *match = itemByName(child, name))
            return match;
    return nullptr;
}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);
    assert(argc == 2);
    qmlRegisterSingletonType("Sailfish.Silica", 1, 0, "Theme", testTheme);
    qmlRegisterSingletonType("Sailfish.Silica", 1, 0, "Orientation", testOrientation);
    qmlRegisterSingletonType("Sailfish.Silica", 1, 0, "PageStatus", testPageStatus);
    qmlRegisterSingletonType("Sailfish.Silica", 1, 0, "PageStackAction", testPageStackAction);
    qmlRegisterSingletonType("Sailfish.Silica", 1, 0, "TruncationMode", testTruncation);

    QQmlPropertyMap inputGuard;
    inputGuard.insert(QStringLiteral("locked"), false);
    inputGuard.insert(QStringLiteral("deviceLocked"), false);
    inputGuard.insert(QStringLiteral("toggle"), false);
    inputGuard.insert(QStringLiteral("error"), QString());
    inputGuard.insert(QStringLiteral("shortcutError"), QString());
    inputGuard.insert(QStringLiteral("orientationError"), QString());
    inputGuard.insert(QStringLiteral("portrait"), false);
    inputGuard.insert(QStringLiteral("notice"), QString());
    int toggles = 0;
    QObject::connect(&inputGuard, &QQmlPropertyMap::valueChanged,
                     [&](const QString &key, const QVariant &) {
        if (key == QLatin1String("toggle"))
            ++toggles;
    });

    QQuickView view;
    view.engine()->addImageProvider(QStringLiteral("theme"), new ThemeImages);
    SuggestionNetwork network;
    QTemporaryDir searchRoot;
    assert(searchRoot.isValid());
    QFile matchingFile(searchRoot.path() + QStringLiteral("/second-result.txt"));
    assert(matchingFile.open(QIODevice::WriteOnly));
    matchingFile.close();
    FileSearch fileSearch({searchRoot.path()}, nullptr, &network);
    view.rootContext()->setContextProperty(QStringLiteral("fileSearch"), &fileSearch);
    const QString qmlDirectory = QFileInfo(QString::fromLocal8Bit(argv[1])).absolutePath();
    const QString stubs = qmlDirectory + QStringLiteral("/../tests/qml-stubs");
    view.engine()->addImportPath(stubs);
    view.rootContext()->setContextProperty(QStringLiteral("inputGuard"), &inputGuard);
    view.setSource(QUrl::fromLocalFile(QString::fromLocal8Bit(argv[1])));
    assert(view.status() == QQuickView::Ready);
    app.processEvents();
    auto *grid = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("shortcutGrid"));
    auto *scroller = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("shortcutScroller"));
    auto *hints = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("hintsPage"));
    auto *pageStack = view.rootObject()->property("pageStack").value<QObject *>();
    assert(grid && scroller);
    assert(hints && pageStack);
    assert(QMetaObject::invokeMethod(view.rootObject(), "openHints"));
    assert(pageStack->property("currentPage").value<QObject *>() == hints);
    assert(!view.rootObject()->findChild<QObject *>(QStringLiteral("toggleButton")));
    assert(!view.rootObject()->findChild<QObject *>(QStringLiteral("statusLabel")));
    const QStringList shortcutKeys = {
        QStringLiteral("D"), QStringLiteral("M"),
        QStringLiteral("N"), QStringLiteral("L"),
        QStringLiteral("PgDn"), QStringLiteral("S")
    };
    for (const QString &key : shortcutKeys) {
        bool found = false;
        for (QQuickItem *item : grid->childItems())
            found = found || item->objectName() == QStringLiteral("shortcut-") + key;
        assert(found);
    }
    assert(grid->property("columns").toInt() == 1);
    view.rootObject()->setHeight(100);
    app.processEvents();
    assert(scroller->property("contentHeight").toReal() > scroller->height());
    view.rootObject()->setHeight(640);
    view.rootObject()->setWidth(900);
    app.processEvents();
    assert(grid->property("columns").toInt() == 2);
    view.rootObject()->setWidth(360);
    app.processEvents();
    inputGuard.insert(QStringLiteral("locked"), true);
    inputGuard.insert(QStringLiteral("deviceLocked"), false);
    app.processEvents();
    assert(grid->opacity() < 1.0);

    inputGuard.insert(QStringLiteral("locked"), false);
    inputGuard.insert(QStringLiteral("error"), QString());
    QQuickView cover;
    cover.engine()->addImportPath(stubs);
    cover.rootContext()->setContextProperty(QStringLiteral("inputGuard"), &inputGuard);
    cover.setSource(QUrl::fromLocalFile(qmlDirectory + QStringLiteral("/CoverPage.qml")));
    assert(cover.status() == QQuickView::Ready);
    app.processEvents();
    QObject *coverToggle = cover.rootObject()->findChild<QObject *>(QStringLiteral("coverToggle"));
    QObject *coverActions = cover.rootObject()->findChild<QObject *>(QStringLiteral("coverActions"));
    auto *coverShortcut = cover.rootObject()->findChild<QQuickItem *>(QStringLiteral("coverShortcut"));
    assert(coverToggle && coverActions && coverShortcut);
    assert(!cover.rootObject()->findChild<QObject *>(QStringLiteral("coverStatus")));
    assert(coverShortcut->property("text").toString().contains(QStringLiteral("Q+W+E+R")));
    inputGuard.insert(QStringLiteral("portrait"), true);
    app.processEvents();
    assert(!coverActions->property("enabled").toBool());
    assert(coverShortcut->property("text").toString().contains(QString::fromUtf8("Портретный")));
    inputGuard.insert(QStringLiteral("portrait"), false);
    app.processEvents();
    assert(coverActions->property("enabled").toBool());
    const QString enabledIcon = coverToggle->property("iconSource").toUrl().toLocalFile();
    assert(enabledIcon.contains(QLatin1String("input-enabled-")));
    assert(validSvg(enabledIcon));
    assert(QMetaObject::invokeMethod(coverToggle, "triggered"));
    assert(toggles == 1 && inputGuard.value(QStringLiteral("toggle")).toBool());
    inputGuard.insert(QStringLiteral("locked"), true);
    app.processEvents();
    const QString disabledIcon = coverToggle->property("iconSource").toUrl().toLocalFile();
    assert(disabledIcon.contains(QLatin1String("input-disabled-")));
    assert(validSvg(disabledIcon));
    assert(coverActions->property("enabled").toBool());
    assert(QMetaObject::invokeMethod(coverToggle, "triggered"));
    assert(toggles == 2 && !inputGuard.value(QStringLiteral("toggle")).toBool());
    inputGuard.insert(QStringLiteral("error"), QStringLiteral("test error"));
    app.processEvents();
    assert(!cover.rootObject()->findChild<QObject *>(QStringLiteral("coverStatus")));
    assert(coverShortcut->mapToItem(cover.rootObject(), QPointF(0, coverShortcut->height())).y()
           <= cover.rootObject()->height());

    const QStringList icons = {
        QStringLiteral("input-enabled-white.svg"), QStringLiteral("input-enabled-black.svg"),
        QStringLiteral("input-disabled-white.svg"), QStringLiteral("input-disabled-black.svg")
    };
    for (const QString &icon : icons)
        assert(validSvg(qmlDirectory + QStringLiteral("/icons/") + icon));

    assert(QMetaObject::invokeMethod(view.rootObject(), "openSearch"));
    app.processEvents();
    auto *query = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("searchQuery"));
    auto *results = view.rootObject()->findChild<QQuickItem *>(QStringLiteral("searchResults"));
    assert(query && results);
    assert(pageStack->property("depth").toInt() == 1);
    assert(pageStack->property("lastOperation").toInt() == 0);
    assert(!view.rootObject()->findChild<QObject *>(QStringLiteral("webSearchButton")));
    assert(query->hasActiveFocus());
    assert(query->width() > 0 && query->width() <= view.rootObject()->width());
    query->setFocus(false);
    assert(QMetaObject::invokeMethod(view.rootObject(), "openSearch"));
    app.processEvents();
    assert(query->hasActiveFocus());
    view.rootObject()->setWidth(900);
    view.rootObject()->setHeight(360);
    app.processEvents();
    assert(results->width() == 900 && results->height() > 0);
    assert(results->y() > 0 && results->y() + results->height() == 360);
    assert(query->width() == 900);
    view.rootObject()->setWidth(360);
    view.rootObject()->setHeight(640);
    app.processEvents();
    assert(results->width() == 360 && results->height() > 0);
    assert(results->y() + results->height() == 640);
    query->setProperty("text", QStringLiteral("first"));
    QElapsedTimer debounce;
    debounce.start();
    while (debounce.elapsed() < 150)
        app.processEvents();
    assert(network.requests.isEmpty());
    query->setProperty("text", QStringLiteral("second"));
    debounce.restart();
    while (debounce.elapsed() < 250)
        app.processEvents();
    assert(network.requests.isEmpty());
    while (network.requests.isEmpty() && debounce.elapsed() < 1000)
        app.processEvents();
    assert(network.requests.size() == 1 && debounce.elapsed() >= 280);
    assert(QUrlQuery(network.requests.last()->url()).queryItemValue(QStringLiteral("part"))
           == QStringLiteral("second"));
    while (fileSearch.busy() && debounce.elapsed() < 1500)
        app.processEvents();
    assert(fileSearch.rowCount() == 1);
    assert(query->hasActiveFocus());
    assert(results->property("currentIndex").toInt() == -1);
    assert(QMetaObject::invokeMethod(results, "forceLayout"));
    app.processEvents();
    assert(itemByName(results, QStringLiteral("fileTypeIcon")));
    assert(itemByName(results, QStringLiteral("filePreview")));
    network.requests.last()->complete("[\"second\",[\"second selected & +\"]]");
    app.processEvents();
    auto *suggestion = itemByName(results, QStringLiteral("webSuggestion"));
    assert(suggestion);
    UrlReceiver browser;
    QDesktopServices::setUrlHandler(QStringLiteral("https"), &browser, "receive");
    assert(QMetaObject::invokeMethod(suggestion, "clicked"));
    assert(browser.url.host() == QStringLiteral("yandex.ru"));
    assert(QUrlQuery(browser.url).queryItemValue(QStringLiteral("text"), QUrl::FullyDecoded)
           == QStringLiteral("second selected & +"));
    assert(query->property("text").toString() == QStringLiteral("second"));
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));
    query->setProperty("cursorPosition", query->property("text").toString().size());
    QKeyEvent input(QEvent::KeyPress, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
    QCoreApplication::sendEvent(&view, &input);
    assert(query->property("text").toString() == QStringLiteral("secondx"));
    assert(query->hasActiveFocus() && fileSearch.rowCount() == 0);
    query->setProperty("text", QString());
    debounce.restart();
    while (debounce.elapsed() < 400)
        app.processEvents();
    assert(network.requests.size() == 1);

    for (const QSize &size : {QSize(360, 640), QSize(900, 360)}) {
        view.rootObject()->setSize(size);
        assert(QMetaObject::invokeMethod(view.rootObject(), "openSearch"));
        app.processEvents();
        assert(pageStack->property("depth").toInt() == 1);
        assert(pageStack->property("lastOperation").toInt() == 0);
        view.setWindowState(Qt::WindowMinimized);
        assert(QMetaObject::invokeMethod(view.rootObject(), "openHints"));
        app.processEvents();
        assert(pageStack->property("depth").toInt() == 1);
        assert(pageStack->property("currentPage").value<QObject *>()->objectName()
               == QStringLiteral("hintsPage"));
        assert(pageStack->property("lastOperation").toInt() == 0);
        assert(QMetaObject::invokeMethod(view.rootObject(), "openHints"));
        assert(pageStack->property("depth").toInt() == 1);
        view.setWindowState(Qt::WindowNoState);
        assert(QMetaObject::invokeMethod(view.rootObject(), "openSearch"));
        app.processEvents();
        auto *reopenedPage = qobject_cast<QQuickItem *>(pageStack->property("currentPage").value<QObject *>());
        assert(reopenedPage);
        auto *reopenedQuery = itemByName(reopenedPage, QStringLiteral("searchQuery"));
        assert(reopenedQuery && reopenedQuery->hasActiveFocus());
        assert(pageStack->property("depth").toInt() == 1);
        assert(pageStack->property("currentPage").value<QObject *>()->objectName()
               == QStringLiteral("searchPage"));
        assert(QMetaObject::invokeMethod(view.rootObject(), "openHints"));
        app.processEvents();
    }
}

#include "qml_test.moc"
