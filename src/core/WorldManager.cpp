#include "WorldManager.h"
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

bool WorldManager::findWorldFolderInZip(const QString &zipPath, QString &outInternalFolderPath, QString *errorOut)
{
    QuaZip zip(zipPath);
    if (!zip.open(QuaZip::mdUnzip)) {
        if (errorOut) *errorOut = "無法開啟 zip 檔案（可能不是有效的壓縮檔）";
        return false;
    }

    const QStringList allEntries = zip.getFileNameList();
    zip.close();

    // 尋找路徑最短的 level.dat（避免誤抓到巢狀在其他子世界資料夾裡的
    // level.dat，例如某些整合包會把附屬的 Nether/End 存檔也叫這個名字，
    // 但真正的主世界 level.dat 通常路徑最淺）。
    QString bestMatch;
    int bestDepth = INT_MAX;
    for (const QString &entry : allEntries) {
        if (!entry.endsWith("level.dat", Qt::CaseInsensitive)) continue;
        // 排除 level.dat_old（Minecraft 的自動備份檔，不是我們要找的）
        if (entry.endsWith("level.dat_old", Qt::CaseInsensitive)) continue;

        const int depth = entry.count('/');
        if (depth < bestDepth) {
            bestDepth = depth;
            bestMatch = entry;
        }
    }

    if (bestMatch.isEmpty()) {
        if (errorOut) *errorOut = "在這個 zip 檔案裡找不到 level.dat，請確認選擇的是正確的世界存檔壓縮包";
        return false;
    }

    // bestMatch 例如 "MyWorld/level.dat" 或 "region/../level.dat"，
    // 世界資料夾路徑就是去掉檔名的部分。
    const int lastSlash = bestMatch.lastIndexOf('/');
    outInternalFolderPath = (lastSlash >= 0) ? bestMatch.left(lastSlash) : QString();
    return true;
}

QString WorldManager::backupCurrentWorld(const QString &serverDir, QString *errorOut)
{
    const QString worldDir = serverDir + "/world";
    if (!QDir(worldDir).exists()) {
        // 沒有現有世界可備份（例如全新建立的伺服器還沒啟動過一次），
        // 這不算錯誤，直接跳過備份步驟。
        return "(無現有世界，略過備份)";
    }

    const QString archivedDir = serverDir + "/archived";
    QDir().mkpath(archivedDir);

    const QString dateStr = QDateTime::currentDateTime().toString("yyyy-MM-dd");
    QString targetName = QString("backup_%1").arg(dateStr);
    QString targetPath = QDir(archivedDir).filePath(targetName);

    // 同一天可能備份多次（例如使用者連續換了兩次世界），用遞增編號避免覆蓋
    int suffix = 2;
    while (QDir(targetPath).exists()) {
        targetName = QString("backup_%1_%2").arg(dateStr).arg(suffix);
        targetPath = QDir(archivedDir).filePath(targetName);
        ++suffix;
    }

    emit progressMessage(QStringLiteral("正在備份現有世界到 archived/%1 ...").arg(targetName));

    // QDir 沒有內建的「移動整個資料夾」，用「複製後刪除來源」實現，
    // 這樣就算複製過程中失敗中斷，也不會弄丟原始資料（來源還在，
    // 只是備份不完整，比先刪除來源再複製安全）。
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

    if (!copyRecursively(worldDir, targetPath)) {
        if (errorOut) *errorOut = "備份世界資料夾時發生錯誤（複製失敗），原始世界資料未被刪除";
        return {};
    }

    // 複製成功後才刪除原始 world/ 資料夾
    QDir worldDirObj(worldDir);
    if (!worldDirObj.removeRecursively()) {
        if (errorOut) *errorOut = "已成功備份，但刪除原始世界資料夾時發生錯誤，"
                                   "請手動確認 world/ 資料夾狀態";
        return {}; // 備份雖然完成但後續狀態不乾淨，讓呼叫端知道要提醒使用者
    }

    return targetName;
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
