#include "CurseForgeApi.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

CurseForgeApi::CurseForgeApi(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this)) {}

void CurseForgeApi::searchMods(const QString &query,
                                const QString &gameVersion,
                                int modLoaderType,
                                int classId)
{
    if (!hasApiKey()) {
        emit errorOccurred("尚未設定 CurseForge API Key");
        return;
    }
    QUrl url(QString("%1/mods/search").arg(kBaseUrl));
    QUrlQuery q;
    q.addQueryItem("gameId",      "432");
    q.addQueryItem("classId",     QString::number(classId));
    q.addQueryItem("searchFilter", query);
    if (!gameVersion.isEmpty())
        q.addQueryItem("gameVersion", gameVersion);
    if (modLoaderType > 0)
        q.addQueryItem("modLoaderType", QString::number(modLoaderType));
    url.setQuery(q);

    QNetworkRequest req(url);
    req.setRawHeader("x-api-key", m_apiKey.toUtf8());

    auto *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(reply->errorString()); return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        QVector<CurseForgeModSummary> results;
        for (const auto &v : doc.object().value("data").toArray()) {
            const auto obj = v.toObject();
            CurseForgeModSummary m;
            m.modId         = obj.value("id").toVariant().toLongLong();
            m.slug          = obj.value("slug").toString();
            m.name          = obj.value("name").toString();
            m.summary       = obj.value("summary").toString();
            m.iconUrl       = obj.value("logo").toObject().value("thumbnailUrl").toString();
            m.downloadCount = obj.value("downloadCount").toInt();
            results.push_back(m);
        }
        emit searchFinished(results);
    });
}

void CurseForgeApi::fetchDownloadUrl(qint64 modId, qint64 fileId)
{
    if (!hasApiKey()) {
        emit errorOccurred("尚未設定 CurseForge API Key");
        return;
    }
    QUrl url(QString("%1/mods/%2/files/%3/download-url")
             .arg(kBaseUrl).arg(modId).arg(fileId));
    QNetworkRequest req(url);
    req.setRawHeader("x-api-key", m_apiKey.toUtf8());

    auto *reply = m_nam->get(req);
    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit errorOccurred(reply->errorString()); return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        emit downloadUrlFinished(doc.object().value("data").toString());
    });
}
