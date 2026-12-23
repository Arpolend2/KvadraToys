#include "../src/filesearch.h"
#include "suggestionnetwork.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QElapsedTimer>
#include <QImage>
#include <QTemporaryDir>
#include <QEventLoop>
#include <QUrlQuery>
#include <cassert>

class UrlReceiver : public QObject {
    Q_OBJECT
public:
    QUrl url;
public slots:
    void receive(const QUrl &value) { url = value; }
};

void waitForSearch(FileSearch &search)
{
    QEventLoop loop;
    QObject::connect(&search, &FileSearch::stateChanged, &loop, [&]() {
        if (!search.busy())
            loop.quit();
    });
    QTimer::singleShot(3000, &loop, &QEventLoop::quit);
    if (search.busy())
        loop.exec();
    assert(!search.busy());
}

void writeFile(const QString &path)
{
    QFile file(path);
    assert(file.open(QIODevice::WriteOnly));
    file.close();
}

int main(int argc, char **argv)
{
    QCoreApplication app(argc, argv);
    QTemporaryDir root;
    QTemporaryDir outside;
    assert(root.isValid() && outside.isValid());
    QDir dir(root.path());
    assert(dir.mkdir(QStringLiteral("nested")));
    writeFile(dir.filePath(QStringLiteral("nested/Report.txt")));
    writeFile(dir.filePath(QStringLiteral("unrelated.txt")));
    writeFile(outside.path() + QStringLiteral("/Report-secret.txt"));
    assert(QFile::link(outside.path(), dir.filePath(QStringLiteral("linked"))));
    FileSearch search({root.path()});
    search.search(QStringLiteral("REPORT"));
    waitForSearch(search);
    assert(search.rowCount() == 1);
    assert(search.data(search.index(0), Qt::UserRole).toString() == QStringLiteral("Report.txt"));
    UrlReceiver receiver;
    QDesktopServices::setUrlHandler(QStringLiteral("file"), &receiver, "receive");
    QDesktopServices::setUrlHandler(QStringLiteral("https"), &receiver, "receive");
    search.openFile(0);
    assert(receiver.url.toLocalFile() == dir.filePath(QStringLiteral("nested/Report.txt")));
    assert(QFile::link(outside.path() + QStringLiteral("/Report-secret.txt"),
                       dir.filePath(QStringLiteral("escape-link.txt"))));
    search.search(QStringLiteral("escape-link"));
    waitForSearch(search);
    assert(search.rowCount() == 0);
    search.search(QStringLiteral("Report"));
    waitForSearch(search);
    assert(search.rowCount() == 1);
    assert(QFile::remove(dir.filePath(QStringLiteral("nested/Report.txt"))));
    assert(QFile::link(outside.path() + QStringLiteral("/Report-secret.txt"),
                       dir.filePath(QStringLiteral("nested/Report.txt"))));
    receiver.url = QUrl();
    search.openFile(0);
    assert(receiver.url.isEmpty() && !search.status().isEmpty());
    const QString query = QString::fromUtf8("тест & +#?");
    search.searchWeb(query);
    assert(receiver.url.host() == QStringLiteral("yandex.ru"));
    assert(QUrlQuery(receiver.url).queryItemValue(QStringLiteral("text"), QUrl::FullyDecoded) == query);
    search.search(QStringLiteral("Report"));
    search.search(QStringLiteral("unrelated"));
    waitForSearch(search);
    assert(search.rowCount() == 1);
    assert(search.data(search.index(0), Qt::UserRole).toString() == QStringLiteral("unrelated.txt"));
    search.search(QString());
    assert(!search.busy() && search.rowCount() == 0);
    assert(search.status().isEmpty());
    search.search(QStringLiteral("no-such-file"));
    waitForSearch(search);
    assert(search.rowCount() == 0 && search.status().isEmpty());
    for (int i = 0; i < 105; ++i)
        writeFile(dir.filePath(QStringLiteral("match-%1").arg(i)));
    search.search(QStringLiteral("match"));
    waitForSearch(search);
    assert(search.rowCount() == 100 && search.status().contains(QStringLiteral("100")));
    QImage photo(8, 8, QImage::Format_RGB32);
    photo.fill(Qt::white);
    assert(photo.save(dir.filePath(QStringLiteral("preview.png"))));
    writeFile(dir.filePath(QStringLiteral("preview.pdf")));
    writeFile(dir.filePath(QStringLiteral("preview.zip")));
    search.search(QStringLiteral("preview"));
    waitForSearch(search);
    assert(search.rowCount() == 3 && search.status().isEmpty());
    for (int row = 0; row < search.rowCount(); ++row) {
        const QModelIndex index = search.index(row);
        const QString name = search.data(index, Qt::UserRole).toString();
        const QString mime = search.data(index, Qt::UserRole + 2).toString();
        const QString icon = search.data(index, Qt::UserRole + 3).toString();
        const QUrl preview = search.data(index, Qt::UserRole + 4).toUrl();
        if (name.endsWith(QLatin1String(".png"))) {
            assert(mime == QStringLiteral("image/png") && icon.endsWith(QLatin1String("icon-m-image")));
            assert(preview.toLocalFile() == dir.filePath(name));
        } else if (name.endsWith(QLatin1String(".zip"))) {
            assert(icon.endsWith(QLatin1String("icon-m-file-compressed")) && preview.isEmpty());
        } else {
            assert(mime == QStringLiteral("application/pdf") && preview.isEmpty());
            assert(icon.endsWith(QLatin1String("icon-m-document")));
        }
    }
    QDesktopServices::unsetUrlHandler(QStringLiteral("file"));
    QDesktopServices::unsetUrlHandler(QStringLiteral("https"));

    SuggestionNetwork network;
    FileSearch suggestions({}, nullptr, &network);
    suggestions.suggest(QStringLiteral("  aurora  "));
    assert(network.requests.size() == 1);
    assert(QUrlQuery(network.requests.last()->url()).queryItemValue(QStringLiteral("part"))
           == QStringLiteral("aurora"));
    network.requests.last()->complete("[\"aurora\",[\"one\",\"two\",\"three\",\"four\"]]");
    assert(suggestions.suggestions() == QStringList({QStringLiteral("one"), QStringLiteral("two"),
                                                     QStringLiteral("three")}));
    suggestions.suggest(QStringLiteral("old"));
    SuggestionReply *old = network.requests.last();
    suggestions.suggest(QStringLiteral("new"));
    assert(suggestions.suggestions().isEmpty() && suggestions.suggestionError().isEmpty());
    old->complete("[\"old\",[\"stale\"]]");
    assert(suggestions.suggestions().isEmpty() && suggestions.suggestionError().isEmpty());
    network.requests.last()->complete("[\"new\",[\"current\"]]");
    assert(suggestions.suggestions() == QStringList({QStringLiteral("current")}));
    for (const QByteArray &invalid : {QByteArray("not json"), QByteArray("[\"other\",[]]"),
                                      QByteArray("[\"new\",{}]")}) {
        suggestions.suggest(QStringLiteral("new"));
        network.requests.last()->complete(invalid);
        assert(suggestions.suggestions().isEmpty() && !suggestions.suggestionError().isEmpty());
    }
    suggestions.suggest(QStringLiteral("new"));
    network.requests.last()->complete({}, true);
    assert(!suggestions.suggestionError().isEmpty());
    suggestions.suggest(QStringLiteral("pending"));
    suggestions.suggest(QString());
    assert(suggestions.suggestions().isEmpty() && suggestions.suggestionError().isEmpty());
    suggestions.suggest(QStringLiteral("timeout"));
    QElapsedTimer timeout;
    timeout.start();
    while (suggestions.suggestionError().isEmpty() && timeout.elapsed() < 6000)
        QCoreApplication::processEvents();
    assert(!suggestions.suggestionError().isEmpty());
}

#include "filesearch_test.moc"
