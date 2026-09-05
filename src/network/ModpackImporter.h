#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QString>
#include <QVector>

// 匯入 .mrpack（Modrinth Modpack 格式，內含 modrinth.index.json + overrides/）
// 或直接是 mod 檔案集合的 .zip。
//
// .mrpack 結構（官方規格）：
//   modrinth.index.json  <- 描述遊戲版本、loader、files[]（含 downloads[] 直連網址）
//   overrides/            <- 直接覆蓋進伺服器資料夾的檔案（config、mods 等）
//   server-overrides/     <- 僅伺服器端要覆蓋的檔案（優先於 overrides/）
struct ModpackFileEntry {
    QString path;         // 相對於伺服器根目錄的路徑，例如 "mods/sodium.jar"
    QString downloadUrl;
    QString sha1;
    qint64  fileSize = 0;
};

struct ModpackManifest {
    QString name;
    QString versionId;
    QString mcVersion;
    QString loaderId;      // "fabric" / "forge" / "quilt" / "neoforge"
    QString loaderVersion;
    QVector<ModpackFileEntry> files;
};

class ModpackImporter : public QObject
{
    Q_OBJECT
public:
    explicit ModpackImporter(QObject *parent = nullptr);

    // 解析 .mrpack 內的 modrinth.index.json，不做下載/解壓（給 UI 先預覽內容用）
    bool parseMrpackManifest(const QString &mrpackPath, ModpackManifest &out, QString *error = nullptr);

    // 完整匯入流程：解壓 overrides/、依 manifest 下載所有 mod 檔案到 targetServerDir。
    // 逐檔下載進度以 fileProgress 訊號回報，供 UI 顯示進度條。
    void importMrpack(const QString &mrpackPath, const QString &targetServerDir);

signals:
    void extractOverridesFinished(int fileCount);
    void fileProgress(const QString &fileName, int current, int total);
    void fileDownloaded(const QString &fileName, bool success);
    void importFinished(bool success, const QString &message);

private:
    QNetworkAccessManager *m_nam;

    bool extractOverrides(const QString &mrpackPath, const QString &targetServerDir, QString *error);
    void downloadNext(const QVector<ModpackFileEntry> &files, int index,
                       const QString &targetServerDir);
};
