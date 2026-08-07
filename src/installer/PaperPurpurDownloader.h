#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QString>
#include "../ModloaderInfo.h"

// InstallerWorker（沿用自 MCModloaderInstaller）只認識 Vanilla/Fabric/Quilt/
// Forge/NeoForge/OptiFine 這 6 種，因為它們的安裝流程都是「下載一個
// installer.jar，再用 java -jar 執行安裝」。Paper/Purpur 完全不同：
// 官方直接提供「已編譯好的 fat server jar」下載連結，不需要安裝步驟，
// 所以獨立寫一個輕量下載器，不硬塞進 InstallerWorker 裡。
//
// Paper API 文件： https://docs.papermc.io/misc/downloads-api
// Purpur API 文件： https://purpurmc.org/docs/api
class PaperPurpurDownloader : public QObject
{
    Q_OBJECT
public:
    explicit PaperPurpurDownloader(QObject *parent = nullptr);

    // loader 必須是 Paper 或 Purpur；destDir 是伺服器資料夾（由
    // ServerDirectoryManager::createServerDirectory() 產生的路徑）。
    // 完成後 downloadFinished 會回傳實際存下的檔名（供寫入 ServerInstance::jarFileName）。
    void download(ModloaderType loader, const QString &mcVersion, const QString &destDir);

signals:
    void progressMessage(const QString &msg);
    void progressPercent(int percent); // 0-100，-1 = 未知（Purpur 不回傳 Content-Length 時）
    void downloadFinished(bool success, const QString &jarFileName, const QString &errorMessage);

private:
    void downloadPaper(const QString &mcVersion, const QString &destDir);
    void downloadPurpur(const QString &mcVersion, const QString &destDir);

    QNetworkAccessManager *m_nam;
};
