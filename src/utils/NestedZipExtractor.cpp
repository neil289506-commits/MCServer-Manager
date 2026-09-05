#include "NestedZipExtractor.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDateTime>
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

QString NestedZipExtractor::targetFileName(TargetType target)
{
    switch (target) {
    case TargetType::ResourcePack:
    case TargetType::Datapack:
        return "pack.mcmeta";
    case TargetType::World:
        return "level.dat";
    }
    return "";
}

bool NestedZipExtractor::hasTargetFile(const QString &folderPath, TargetType target)
{
    const QString targetFile = targetFileName(target);
    const QString filePath = QDir(folderPath).filePath(targetFile);
    return QFileInfo::exists(filePath);
}

QString NestedZipExtractor::tryExtractZip(const QString &zipPath, const QString &tempDir,
                                           QString *errorOut)
{
    QuaZip zip(zipPath);
    if (!zip.open(QuaZip::mdUnzip)) {
        if (errorOut) *errorOut = QString("無法開啟 zip：%1").arg(zipPath);
        return QString();
    }

    // 解壓到暫存資料夾
    QDir().mkpath(tempDir);
    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        const QString name = zip.getCurrentFileName();
        const QString fullPath = QDir(tempDir).filePath(name);

        if (name.endsWith('/')) {
            // 是資料夾
            QDir().mkpath(fullPath);
        } else {
            // 是檔案
            const QString dir = QFileInfo(fullPath).absolutePath();
            QDir().mkpath(dir);

            QuaZipFile file(&zip);
            if (!file.open(QIODevice::ReadOnly)) {
                zip.close();
                if (errorOut) *errorOut = QString("無法讀取 zip 內部的 %1").arg(name);
                return QString();
            }

            QFile out(fullPath);
            if (!out.open(QIODevice::WriteOnly)) {
                file.close();
                zip.close();
                if (errorOut) *errorOut = QString("無法寫入 %1").arg(fullPath);
                return QString();
            }

            out.write(file.readAll());
            out.close();
            file.close();
        }
    }
    zip.close();

    return tempDir;
}

QString NestedZipExtractor::extractUntilFound(const QString &zipPath, TargetType target,
                                               QString *errorOut)
{
    // 檢查 zipPath 本身是否存在
    if (!QFileInfo::exists(zipPath)) {
        if (errorOut) *errorOut = QString("檔案不存在：%1").arg(zipPath);
        return QString();
    }

    // 建立暫存資料夾（包含時間戳避免重名）
    const QString tempBase = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString tempRoot = QDir(tempBase).filePath(QString("MCServerManager_Extract_%1")
                                                      .arg(QDateTime::currentMSecsSinceEpoch()));

    QString currentZip = zipPath;
    int extractionDepth = 0;
    const int maxDepth = 3;

    while (extractionDepth < maxDepth) {
        const QString tempDir = QDir(tempRoot).filePath(QString("level_%1").arg(extractionDepth));
        extractionDepth++;

        // 試著解壓 currentZip
        const QString extractResult = tryExtractZip(currentZip, tempDir, errorOut);
        if (extractResult.isEmpty()) {
            return QString(); // 解壓失敗，直接回傳錯誤
        }

        // 檢查解壓後的資料夾是否包含目標檔案
        if (hasTargetFile(extractResult, target)) {
            return extractResult; // 找到了！
        }

        // 沒找到，檢查有沒有 .zip 檔案繼續解壓
        const QDir dir(extractResult);
        const QStringList zips = dir.entryList({"*.zip"}, QDir::Files);

        if (zips.isEmpty()) {
            // 沒有更多 zip，也沒找到目標檔案 → 損毀
            if (errorOut) {
                const QString targetName = targetFileName(target);
                *errorOut = QString("檔案損毀：在解壓 3 層後仍未找到 %1 檔案").arg(targetName);
            }
            return QString();
        }

        // 找到下一層 zip，繼續迴圈
        currentZip = QDir(extractResult).filePath(zips.first());
    }

    // 超過最大深度
    if (errorOut) {
        const QString targetName = targetFileName(target);
        *errorOut = QString("檔案結構過於複雜：zip 嵌套超過 %1 層，且未找到 %2")
                        .arg(maxDepth).arg(targetName);
    }
    return QString();
}
