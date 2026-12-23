#pragma once

#include <QAbstractListModel>
#include <QDirIterator>
#include <QTimer>
#include <QStringList>
#include <QNetworkAccessManager>
#include <QPointer>
#include <memory>

class FileSearch : public QAbstractListModel {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
    Q_PROPERTY(QStringList suggestions READ suggestions NOTIFY suggestionsChanged)
    Q_PROPERTY(QString suggestionError READ suggestionError NOTIFY suggestionsChanged)
public:
    explicit FileSearch(const QStringList &roots, QObject *parent = nullptr,
                        QNetworkAccessManager *network = nullptr);
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    bool busy() const { return timer_.isActive(); }
    QString status() const { return status_; }
    QStringList suggestions() const { return suggestions_; }
    QString suggestionError() const { return suggestionError_; }
    Q_INVOKABLE void search(const QString &query);
    Q_INVOKABLE void openFile(int row);
    Q_INVOKABLE void searchWeb(const QString &query);
    Q_INVOKABLE void suggest(const QString &query);
signals:
    void stateChanged();
    void suggestionsChanged();
private:
    void scan();
    void finish(const QString &status);
    QStringList roots_;
    QStringList matches_;
    QString query_;
    QString status_;
    int root_ = 0;
    bool unreadable_ = false;
    std::unique_ptr<QDirIterator> iterator_;
    QTimer timer_;
    QNetworkAccessManager *network_;
    QPointer<QNetworkReply> reply_;
    QTimer suggestionTimeout_;
    QStringList suggestions_;
    QString suggestionError_;
};
