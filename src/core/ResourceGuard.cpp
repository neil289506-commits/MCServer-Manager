#include "ResourceGuard.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>

ResourceGuard::CheckResult ResourceGuard::check()
{
    CheckResult result;
    const QString appDir = QCoreApplication::applicationDirPath();

    struct RequiredFile {
        QString relativePath;
        bool mustBeNonEmpty; // msjh.ttf 是 0 byte 的空檔案也要視為缺失
    };

    const QList<RequiredFile> required = {
        { "DisableRevoke.exe",   false },
        { "fonts/msjh.ttf",      true  },
    };

    for (const auto &req : required) {
        const QString fullPath = QDir(appDir).filePath(req.relativePath);
        const QFileInfo fi(fullPath);

        const bool exists    = fi.exists() && fi.isFile();
        const bool nonEmptyOk = !req.mustBeNonEmpty || fi.size() > 0;

        if (!exists || !nonEmptyOk) {
            result.ok = false;
            result.missingFiles << fullPath;
        }
    }

    return result;
}

void ResourceGuard::showCorruptedErrorAndExit(const CheckResult &result)
{
    QString detail = "缺少以下必要檔案：\n\n";
    for (const QString &path : result.missingFiles)
        detail += "• " + path + "\n";
    detail += "\n請重新下載完整安裝包，或聯繫開發者取得缺少的檔案。";

    QMessageBox::critical(nullptr, "程式損毀",
        "MC Server Manager 偵測到必要檔案缺失，程式無法正常執行。\n\n" + detail);

    // 直接結束，不進入主視窗
    std::exit(1);
}
