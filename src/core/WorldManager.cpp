#include "WorldManager.h"
#include "../utils/NestedZipExtractor.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QTemporaryDir>
#include <climits>
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>
#include <quazip/JlCompress.h>

WorldManager::WorldManager(QObject *parent) : QObject(parent) {}

QString WorldManager::backupCurrentWorld(const QString &serverDir, QString *errorOut)
{
    const QString worldDir = QDir(serverDir).filePath("world");
    if (!QDir(worldDir).exists()) {
        if (errorOut) *errorOut = "未找到需要備份的 world/ 資料夾";
        return {};
    }

    const QString archivedRoot = QDir(serverDir).filePath("archived");
    if (!QDir().mkpath(archivedRoot)) {
        if (errorOut) *errorOut = "無法建立 archived/ 備份目錄";
        return {};
    }

    const QString dateStamp = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    QString backupPath = QDir(archivedRoot).filePath("backup_" + dateStamp);
    int counter = 2;
    while (QDir(backupPath).exists()) {
        backupPath = QDir(archivedRoot).filePath(QString("backup_%1_%2").arg(dateStamp).arg(counter++));
    }

    if (!QDir().rename(worldDir, backupPath)) {
        if (errorOut) *errorOut = "無法將 world/ 移動到備份目錄";
        return {};
    }

    return QFileInfo(backupPath).fileName();
}

bool WorldManager::findWorldFolderInZip(const QString &zipPath, QString &outInternalFolderPath, 
                                        QString *errorOut)
{
    // 使用新的嵌套解壓工具，自動處理 zip 套 zip 的情況
    const QString extractedPath = NestedZipExtractor::extractUntilFound(
        zipPath, NestedZipExtractor::TargetType::World, errorOut);

    if (extractedPath.isEmpty()) {
        // errorOut 已由 extractUntilFound 填入
        return false;
    }

    outInternalFolderPath = extractedPath;
    return true;
}

bool WorldManager::replaceWorld(const QString &serverDir, const QString &zipPath, QString *errorOut)
{
    QString internalFolder;
    if (!findWorldFolderInZip(zipPath, internalFolder, errorOut)) return false;

    emit progressMessage("正在備份現有世界...");
    QString backupError;
    const QString backupName = backupCurrentWorld(serverDir, &backupError);
    if (backupName.isEmpty()) {
        if (errorOut) *errorOut = "備份現有世界失敗：" + backupError;
        return false;
    }
    emit progressMessage("備份完成：archived/" + backupName);

    // 解壓到暫存資料夾，再從裡面把正確的世界資料夾複製到 <serverDir>/world/
    QTemporaryDir tempDir;
    if (!tempDir.isValid()) {
        if (errorOut) *errorOut = "無法建立暫存資料夾";
        return false;
    }

    emit progressMessage("正在解壓縮世界檔案...");
    const QStringList extracted = JlCompress::extractDir(zipPath, tempDir.path());
    if (extracted.isEmpty()) {
        if (errorOut) *errorOut = "解壓縮失敗，zip 檔案可能已損毀";
        return false;
    }

    const QString sourceWorldDir = internalFolder.isEmpty()
        ? tempDir.path()
        : QDir(tempDir.path()).filePath(internalFolder);

    if (!QFile::exists(QDir(sourceWorldDir).filePath("level.dat"))) {
        if (errorOut) *errorOut = "解壓後找不到 level.dat，世界資料可能不完整";
        return false;
    }

    const QString targetWorldDir = serverDir + "/world";
    QDir().mkpath(targetWorldDir);

    emit progressMessage("正在複製世界檔案到伺服器資料夾...");
    std::function<bool(const QString&, const QString&)> copyRecursively =
        [&](const QString &src, const QString &dst) -> bool {
        QDir srcDir(src);
        if (!QDir().mkpath(dst)) return false;
        const auto entries = srcDir.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
        for (const QFileInfo &entry : entries) {
            const QString dstPath = QDir(dst).filePath(entry.fileName());
            if (entry.isDir()) {
                if (!copyRecursively(entry.absoluteFilePath(), dstPath)) return false;
            } else {
                if (!QFile::copy(entry.absoluteFilePath(), dstPath)) return false;
            }
        }
        return true;
    };

    if (!copyRecursively(sourceWorldDir, targetWorldDir)) {
        if (errorOut) *errorOut = "複製世界檔案到伺服器資料夾時發生錯誤";
        return false;
    }

    emit progressMessage("世界更換完成！");
    return true;
}

bool WorldManager::prepareNewWorld(const QString &serverDir, QString *errorOut)
{
    emit progressMessage("正在備份現有世界...");
    QString backupError;
    const QString backupName = backupCurrentWorld(serverDir, &backupError);
    if (backupName.isEmpty()) {
        if (errorOut) *errorOut = "備份現有世界失敗：" + backupError;
        return false;
    }
    emit progressMessage("備份完成：archived/" + backupName +
                          "（world/ 資料夾已刪除，伺服器下次啟動時會依照設定自動生成新世界）");
    return true;
}
