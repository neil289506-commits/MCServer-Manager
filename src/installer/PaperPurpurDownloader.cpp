#include "PaperPurpurDownloader.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDir>

PaperPurpurDownloader::PaperPurpurDownloader(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this))
{
}

void PaperPurpurDownloader::download(ModloaderType loader, const QString &mcVersion, const QString &destDir)
{
    QDir().mkpath(destDir);
    if (loader == ModloaderType::Paper) {
        downloadPaper(mcVersion, destDir);
    } else if (loader == ModloaderType::Purpur) {
        downloadPurpur(mcVersion, destDir);
    } else {
        emit downloadFinished(false, {}, QStringLiteral("PaperPurpurDownloader 只支援 Paper/Purpur"));
    }
}

void PaperPurpurDownloader::downloadPaper(const QString &mcVersion, const QString &destDir)
{
    emit progressMessage(QStringLiteral("正在查詢 Paper %1 的最新 build...").arg(mcVersion));

    // 第一步：取得該遊戲版本目前所有 build，選最後一個（最新）。
    const QUrl buildsUrl(QString("https://api.papermc.io/v2/projects/paper/versions/%1/builds").arg(mcVersion));
    auto *reply = m_nam->get(QNetworkRequest(buildsUrl));
    connect(reply, &QNetworkReply::finished, this, [this, reply, mcVersion, destDir]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit downloadFinished(false, {}, QStringLiteral("查詢 Paper build 失敗：%1").arg(reply->errorString()));
            return;
        }
        const auto doc = QJsonDocument::fromJson(reply->readAll());
        const auto builds = doc.object().value("builds").toArray();
        if (builds.isEmpty()) {
            emit downloadFinished(false, {}, QStringLiteral("找不到 Paper %1 的任何 build（版本可能不存在）").arg(mcVersion));
            return;
        }
        const auto latest = builds.last().toObject();
        const int build = latest.value("build").toInt();
        const QString jarName = latest.value("downloads").toObject()
                                    .value("application").toObject()
                                    .value("name").toString();

        emit progressMessage(QStringLiteral("找到 build %1（%2），開始下載...").arg(build).arg(jarName));

        const QUrl jarUrl(QString("https://api.papermc.io/v2/projects/paper/versions/%1/builds/%2/downloads/%3")
                           .arg(mcVersion).arg(build).arg(jarName));
        auto *jarReply = m_nam->get(QNetworkRequest(jarUrl));
        connect(jarReply, &QNetworkReply::downloadProgress, this,
            [this](qint64 received, qint64 total) {
                emit progressPercent(total > 0 ? int(received * 100 / total) : -1);
            });
        connect(jarReply, &QNetworkReply::finished, this, [this, jarReply, destDir, jarName]() {
            jarReply->deleteLater();
            if (jarReply->error() != QNetworkReply::NoError) {
                emit downloadFinished(false, {}, QStringLiteral("下載 jar 失敗：%1").arg(jarReply->errorString()));
                return;
            }
            QFile f(destDir + "/" + jarName);
            if (!f.open(QIODevice::WriteOnly)) {
                emit downloadFinished(false, {}, QStringLiteral("無法寫入檔案：%1").arg(f.fileName()));
                return;
            }
            f.write(jarReply->readAll());
            f.close();
            emit progressPercent(100);
            emit downloadFinished(true, jarName, {});
        });
    });
}

void PaperPurpurDownloader::downloadPurpur(const QString &mcVersion, const QString &destDir)
{
    emit progressMessage(QStringLiteral("開始下載 Purpur %1 最新版...").arg(mcVersion));

    // Purpur 的 /latest/download 端點直接回傳 jar 檔案本身（無須先查 build 編號）。
    const QUrl url(QString("https://api.purpurmc.org/v2/purpur/%1/latest/download").arg(mcVersion));
    auto *reply = m_nam->get(QNetworkRequest(url));
    connect(reply, &QNetworkReply::downloadProgress, this,
        [this](qint64 received, qint64 total) {
            emit progressPercent(total > 0 ? int(received * 100 / total) : -1);
        });
    connect(reply, &QNetworkReply::finished, this, [this, reply, destDir, mcVersion]() {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            emit downloadFinished(false, {}, QStringLiteral("下載失敗：%1（請確認版本號存在）").arg(reply->errorString()));
            return;
        }
        const QString jarName = QString("purpur-%1.jar").arg(mcVersion);
        QFile f(destDir + "/" + jarName);
        if (!f.open(QIODevice::WriteOnly)) {
            emit downloadFinished(false, {}, QStringLiteral("無法寫入檔案：%1").arg(f.fileName()));
            return;
        }
        f.write(reply->readAll());
        f.close();
        emit progressPercent(100);
        emit downloadFinished(true, jarName, {});
    });
}
