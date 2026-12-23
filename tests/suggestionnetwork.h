#pragma once

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <cstring>

class SuggestionReply : public QNetworkReply
{
public:
    SuggestionReply(const QNetworkRequest &request, QObject *parent) : QNetworkReply(parent)
    {
        setRequest(request);
        setUrl(request.url());
        open(QIODevice::ReadOnly | QIODevice::Unbuffered);
    }
    void abort() override
    {
        setError(OperationCanceledError, QStringLiteral("cancelled"));
        setFinished(true);
        emit finished();
    }
    void complete(const QByteArray &body, bool fail = false)
    {
        body_ = body;
        if (fail)
            setError(ConnectionRefusedError, QStringLiteral("unavailable"));
        setFinished(true);
        emit finished();
    }
protected:
    qint64 readData(char *data, qint64 maximum) override
    {
        const qint64 count = qMin(maximum, qint64(body_.size()));
        if (count == 0)
            return -1;
        std::memcpy(data, body_.constData(), size_t(count));
        body_.remove(0, int(count));
        return count;
    }
private:
    QByteArray body_;
};

class SuggestionNetwork : public QNetworkAccessManager
{
public:
    QList<SuggestionReply *> requests;
protected:
    QNetworkReply *createRequest(Operation, const QNetworkRequest &request, QIODevice *) override
    {
        auto *reply = new SuggestionReply(request, this);
        requests.append(reply);
        return reply;
    }
};
