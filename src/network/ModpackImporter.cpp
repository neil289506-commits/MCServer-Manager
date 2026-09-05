#include "ModpackImporter.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

ModpackImporter::ModpackImporter(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this))
{
}

bool ModpackImporter::parseMrpackManifest(const QString &mrpackPath, ModpackManifest &out, QString *error)
{
    QuaZip zip(mrpackPath);
    if (!zip.open(QuaZip::mdUnzip)) {
        if (error) *error = QStringLiteral("無法開啟 .mrpack 檔案（不是有效的 zip）");
        return false;
    }
    if (!zip.setCurrentFile("modrinth.index.json")) {
        zip.close();
        if (error) *error = QStringLiteral("找不到 modrinth.index.json，不是合法的 .mrpack");
        return false;
    }
    QuaZipFile file(&zip);
    file.open(QIODevice::ReadOnly);
    const QByteArray raw = file.readAll();
    file.close();
    zip.close();

    QJsonParseError perr;
    const auto doc = QJsonDocument::fromJson(raw, &perr);
    if (perr.error != QJsonParseError::NoError) {
        if (error) *error = QStringLiteral("modrinth.index.json 解析失敗：%1").arg(perr.errorString());
        return false;
    }

    const auto root = doc.object();
    out.name       = root.value("name").toString();
    out.versionId  = root.value("versionId").toString();

    const auto deps = root.value("dependencies").toObject();
    out.mcVersion = deps.value("minecraft").toString();
    // Modrinth dependencies 欄位裡 loader 是動態 key，逐一檢查已知 loader 名稱
    for (const QString &loaderKey : {"fabric-loader", "forge", "quilt-loader", "neoforge"}) {
        if (deps.contains(loaderKey)) {
            out.loaderId = QString(loaderKey).replace("-loader", "");
            out.loaderVersion = deps.value(loaderKey).toString();
            break;
        }
    }

    for (const auto &fv : root.value("files").toArray()) {
        const auto fobj = fv.toObject();
        // 有些檔案標記 env.server == "unsupported"，代表僅限用戶端，伺服器端要跳過
        const QString serverEnv = fobj.value("env").toObject().value("server").toString();
        if (serverEnv == "unsupported") continue;

        ModpackFileEntry entry;
        entry.path = fobj.value("path").toString();
        entry.sha1 = fobj.value("hashes").toObject().value("sha1").toString();
        entry.fileSize = fobj.value("fileSize").toVariant().toLongLong();
        const auto downloads = fobj.value("downloads").toArray();
        if (!downloads.isEmpty())
            entry.downloadUrl = downloads.first().toString();
        out.files.push_back(entry);
    }

    return true;
}

bool ModpackImporter::extractOverrides(const QString &mrpackPath, const QString &targetServerDir, QString *error)
{
    QDir().mkpath(targetServerDir);

    // server-overrides/ 優先於 overrides/，兩者都存在時後者要能覆蓋前者，
    // 因此用 QuaZip 逐檔篩選路徑前綴，依序解壓兩個資料夾。
    QuaZip zip(mrpackPath);
    if (!zip.open(QuaZip::mdUnzip)) {
        if (error) *error = QStringLiteral("無法開啟 .mrpack 進行 overrides 解壓");
        return false;
    }

    auto extractPrefix = [&](const QString &prefix) {
        int count = 0;
        for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
            const QString name = zip.getCurrentFileName();
            if (!name.startsWith(prefix)) continue;
            const QString rel = name.mid(prefix.length());
            if (rel.isEmpty()) continue;

            const QString destPath = targetServerDir + "/" + rel;
            QDir().mkpath(QFileInfo(destPath).absolutePath());

            QuaZipFile srcFile(&zip);
            if (!srcFile.open(QIODevice::ReadOnly)) continue;
            QFile dstFile(destPath);
            if (dstFile.open(QIODevice::WriteOnly)) {
                dstFile.write(srcFile.readAll());
                dstFile.close();
                ++count;
            }
            srcFile.close();
        }
        return count;
    };

    const int n1 = extractPrefix("overrides/");
    const int n2 = extractPrefix("server-overrides/"); // 後解壓，確保優先覆蓋
    zip.close();

    emit extractOverridesFinished(n1 + n2);
    return true;
}

void ModpackImporter::downloadNext(const QVector<ModpackFileEntry> &files, int index,
                                    const QString &targetServerDir)
{
    if (index >= files.size()) {
        emit importFinished(true, QStringLiteral("整合包匯入完成，共 %1 個檔案").arg(files.size()));
        return;
    }

    const ModpackFileEntry &entry = files[index];
    const QString destPath = targetServerDir + "/" + entry.path;
    QDir().mkpath(QFileInfo(destPath).absolutePath());

    emit fileProgress(entry.path, index + 1, files.size());

    if (entry.downloadUrl.isEmpty()) {
        emit fileDownloaded(entry.path, false);
        downloadNext(files, index + 1, targetServerDir);
        return;
    }

    auto *reply = m_nam->get(QNetworkRequest(QUrl(entry.downloadUrl)));
    connect(reply, &QNetworkReply::finished, this,
        [this, reply, destPath, entryPath = entry.path, files, index, targetServerDir]() {
            reply->deleteLater();
            bool ok = false;
            if (reply->error() == QNetworkReply::NoError) {
                QFile out(destPath);
                if (out.open(QIODevice::WriteOnly)) {
                    out.write(reply->readAll());
                    out.close();
                    ok = true;
                }
            }
            emit fileDownloaded(entryPath, ok);
            downloadNext(files, index + 1, targetServerDir);
        });
}

void ModpackImporter::importMrpack(const QString &mrpackPath, const QString &targetServerDir)
{
    QString error;
    if (!extractOverrides(mrpackPath, targetServerDir, &error)) {
        emit importFinished(false, error);
        return;
    }

    ModpackManifest manifest;
    if (!parseMrpackManifest(mrpackPath, manifest, &error)) {
        emit importFinished(false, error);
        return;
    }

    downloadNext(manifest.files, 0, targetServerDir);
}
