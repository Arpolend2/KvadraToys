#include "filesearch.h"

#include <QDesktopServices>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMimeDatabase>
#include <QMimeType>
#include <QUrl>
#include <QUrlQuery>
#include <QDebug>
#include <QNetworkReply>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonParseError>

FileSearch::FileSearch(const QStringList &roots, QObject *parent, QNetworkAccessManager *network)
    : QAbstractListModel(parent), roots_(roots),
      network_(network ? network : new QNetworkAccessManager(this))
{
    timer_.setInterval(10);
    connect(&timer_, &QTimer::timeout, this, &FileSearch::scan);
    suggestionTimeout_.setSingleShot(true);
    suggestionTimeout_.setInterval(5000);
    connect(&suggestionTimeout_, &QTimer::timeout, this, [this]() {
        if (reply_)
            reply_->abort();
    });
}

int FileSearch::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : matches_.size();
}

QVariant FileSearch::data(const QModelIndex &index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= matches_.size())
        return QVariant();
    const QString path = matches_.at(index.row());
    if (role == Qt::UserRole)
        return QFileInfo(path).fileName();
    if (role == Qt::UserRole + 1)
        return path;
    if (role >= Qt::UserRole + 2 && role <= Qt::UserRole + 4) {
        const QMimeType mime = QMimeDatabase().mimeTypeForFile(path, QMimeDatabase::MatchExtension);
        const QString type = mime.name();
        if (role == Qt::UserRole + 2)
            return type;
        if (role == Qt::UserRole + 4) {
            const QFileInfo file(path);
            return ((type.startsWith(QLatin1String("image/")) ||
                     type.startsWith(QLatin1String("video/"))) &&
                    file.isFile() && file.isReadable() && !file.isSymLink())
                ? QUrl::fromLocalFile(path) : QUrl();
        }
        QString icon = QStringLiteral("icon-m-document");
        if (type.startsWith(QLatin1String("image/")))
            icon = QStringLiteral("icon-m-image");
        else if (type.startsWith(QLatin1String("video/")))
            icon = QStringLiteral("icon-m-file-video");
        else if (type.startsWith(QLatin1String("audio/")))
            icon = QStringLiteral("icon-m-filemanager-music");
        else if (mime.inherits(QStringLiteral("application/zip")) ||
                 mime.inherits(QStringLiteral("application/x-tar")) ||
                 mime.inherits(QStringLiteral("application/gzip")) ||
                 mime.inherits(QStringLiteral("application/x-bzip2")) ||
                 mime.inherits(QStringLiteral("application/x-xz")) ||
                 mime.inherits(QStringLiteral("application/x-7z-compressed")) ||
                 mime.inherits(QStringLiteral("application/vnd.rar")) ||
                 mime.inherits(QStringLiteral("application/x-rar")))
            icon = QStringLiteral("icon-m-file-compressed");
        if (QFileInfo(path).suffix().compare(QLatin1String("rpm"), Qt::CaseInsensitive) == 0)
            icon = QStringLiteral("icon-m-file-rpm");
        else if (QFileInfo(path).suffix().compare(QLatin1String("apk"), Qt::CaseInsensitive) == 0)
            icon = QStringLiteral("icon-m-file-apk");
        return QStringLiteral("image://theme/") + icon;
    }
    return QVariant();
}

QHash<int, QByteArray> FileSearch::roleNames() const
{
    return {{Qt::UserRole, "fileName"}, {Qt::UserRole + 1, "filePath"},
            {Qt::UserRole + 2, "fileMimeType"}, {Qt::UserRole + 3, "fileIcon"},
            {Qt::UserRole + 4, "filePreviewSource"}};
}

void FileSearch::search(const QString &query)
{
    timer_.stop();
    iterator_.reset();
    beginResetModel();
    matches_.clear();
    endResetModel();
    root_ = 0;
    unreadable_ = false;
    query_ = query.trimmed();
    status_.clear();
    if (!query_.isEmpty()) {
        status_ = QString::fromUtf8("Поиск файлов…");
        timer_.start();
    }
    emit stateChanged();
}

void FileSearch::finish(const QString &status)
{
    timer_.stop();
    iterator_.reset();
    status_ = status;
    emit stateChanged();
}

void FileSearch::scan()
{
    QElapsedTimer budget;
    budget.start();
    for (int step = 0; step < 100 && budget.elapsed() < 5; ++step) {
        if (!iterator_) {
            if (root_ >= roots_.size()) {
                finish(unreadable_ ? QString::fromUtf8("Поиск завершён; часть папок недоступна.")
                                   : QString());
                return;
            }
            const QString path = roots_.at(root_++);
            const QFileInfo info(path);
            if (!info.exists())
                continue;
            if (!info.isDir() || !info.isReadable() || info.isSymLink()) {
                unreadable_ = true;
                qWarning() << "Папка поиска недоступна:" << path;
                continue;
            }
            iterator_.reset(new QDirIterator(path,
                QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::NoSymLinks,
                QDirIterator::Subdirectories));
        }
        if (!iterator_->hasNext()) {
            iterator_.reset();
            continue;
        }
        iterator_->next();
        const QFileInfo info = iterator_->fileInfo();
        if (!info.isReadable()) {
            unreadable_ = true;
            continue;
        }
        if (!info.isFile() || !info.fileName().contains(query_, Qt::CaseInsensitive))
            continue;
        beginInsertRows(QModelIndex(), matches_.size(), matches_.size());
        matches_.append(info.absoluteFilePath());
        endInsertRows();
        if (matches_.size() == 100) {
            finish(QString::fromUtf8("Показаны первые 100 файлов. Уточните запрос."));
            return;
        }
    }
}

void FileSearch::openFile(int row)
{
    if (row < 0 || row >= matches_.size()) {
        status_ = QString::fromUtf8("Выбранный файл больше недоступен.");
    } else {
        const QFileInfo file(matches_.at(row));
        bool allowed = false;
        const QString canonical = file.canonicalFilePath();
        for (const QString &root : roots_) {
            const QString base = QFileInfo(root).canonicalFilePath();
            allowed = allowed || (!base.isEmpty() && canonical.startsWith(base + QLatin1Char('/')));
        }
        if (file.isFile() && file.isReadable() && !file.isSymLink() && allowed &&
            QDesktopServices::openUrl(QUrl::fromLocalFile(canonical)))
            return;
        status_ = QString::fromUtf8("Не удалось открыть файл подходящим приложением.");
    }
    qWarning() << status_;
    emit stateChanged();
}

void FileSearch::searchWeb(const QString &query)
{
    if (query.trimmed().isEmpty())
        return;
    QUrl url(QStringLiteral("https://yandex.ru/search/"));
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("text"), query.trimmed());
    url.setQuery(parameters);
    if (!QDesktopServices::openUrl(url)) {
        status_ = QString::fromUtf8("Не удалось открыть браузер.");
        qWarning() << status_;
        emit stateChanged();
    }
}

void FileSearch::suggest(const QString &query)
{
    suggestionTimeout_.stop();
    if (reply_) {
        QNetworkReply *previous = reply_;
        reply_.clear();
        previous->abort();
    }
    suggestions_.clear();
    suggestionError_.clear();
    emit suggestionsChanged();
    const QString part = query.trimmed();
    if (part.isEmpty())
        return;
    QUrl url(QStringLiteral("https://suggest.yandex.net/suggest-ya.cgi"));
    QUrlQuery parameters;
    parameters.addQueryItem(QStringLiteral("v"), QStringLiteral("4"));
    parameters.addQueryItem(QStringLiteral("uil"), QStringLiteral("ru"));
    parameters.addQueryItem(QStringLiteral("part"), part);
    url.setQuery(parameters);
    QNetworkReply *reply = network_->get(QNetworkRequest(url));
    reply_ = reply;
    suggestionTimeout_.start();
    connect(reply, &QNetworkReply::finished, this, [this, reply, part]() {
        reply->deleteLater();
        if (reply_ != reply)
            return;
        reply_.clear();
        suggestionTimeout_.stop();
        if (reply->error() != QNetworkReply::NoError) {
            suggestionError_ = QString::fromUtf8("Подсказки Яндекса недоступны.");
            qWarning() << suggestionError_ << reply->error();
        } else {
            QJsonParseError error;
            const QJsonDocument document = QJsonDocument::fromJson(reply->readAll(), &error);
            const QJsonArray array = document.array();
            if (error.error != QJsonParseError::NoError || array.size() < 2 ||
                array.at(0).toString() != part || !array.at(1).isArray()) {
                suggestionError_ = QString::fromUtf8("Некорректный ответ подсказок Яндекса.");
                qWarning() << suggestionError_;
            } else {
                for (const QJsonValue &value : array.at(1).toArray()) {
                    if (value.isString() && !value.toString().trimmed().isEmpty())
                        suggestions_.append(value.toString());
                    if (suggestions_.size() == 3)
                        break;
                }
            }
        }
        emit suggestionsChanged();
    });
}
