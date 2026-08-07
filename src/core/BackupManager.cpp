#include "BackupManager.h"
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDirIterator>
#include <quazip/quazip.h>
#include <quazip/quazipfile.h>

BackupManager::BackupManager(QObject *parent)
    : QObject(parent)
{
}

QString BackupManager::createBackup(const QString &serverDir, QString *errorOut)
{
    QDir serverFolder(serverDir);
    if (!serverFolder.exists()) {
        if (errorOut) *errorOut = QStringLiteral("伺服器目錄不存在");
        return {};
    }

    const QString timestamp = QDateTime::currentDateTime().toString("yyyy-MM-dd_hh-mm-ss");
    const QString backupName = QString("backup_%1.zip").arg(timestamp);
    const QString backupPath = serverDir + "/" + backupName;

    emit progressMessage(QStringLiteral("開始備份：%1").arg(timestamp));

    QuaZip zip(backupPath);
    if (!zip.open(QuaZip::mdCreate)) {
        if (errorOut) *errorOut = QStringLiteral("無法建立備份檔案");
        return {};
    }

    // 第一遍：計算總檔案數
    int totalFiles = 0;
    {
        QDirIterator countIt(serverDir, QDirIterator::Subdirectories);
        while (countIt.hasNext()) {
            countIt.next();
            if (countIt.fileInfo().isFile() && !countIt.fileName().startsWith("backup_"))
                totalFiles++;
        }
    }

    // 第二遍：實際壓縮
    int processedFiles = 0;
    {
        QDirIterator it(serverDir, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            const QFileInfo fi = it.fileInfo();
            if (!fi.isFile() || fi.fileName().startsWith("backup_")) continue;

            const QString relPath = serverFolder.relativeFilePath(fi.absoluteFilePath());
            QFile f(fi.absoluteFilePath());
            if (!f.open(QIODevice::ReadOnly)) continue;

            QuaZipFile zf(&zip);
            zf.open(QIODevice::WriteOnly, QuaZipNewInfo(relPath));
            zf.write(f.readAll());
            zf.close();
            f.close();

            processedFiles++;
            emit progressPercent(totalFiles > 0 ? (processedFiles * 100 / totalFiles) : 0);
        }
    }

    zip.close();
    emit progressPercent(100);
    emit progressMessage(QStringLiteral("備份完成：%1").arg(backupName));
    return backupName;
}

bool BackupManager::restoreBackup(const QString &serverDir, const QString &backupZipPath, QString *errorOut)
{
    QuaZip zip(backupZipPath);
    if (!zip.open(QuaZip::mdUnzip)) {
        if (errorOut) *errorOut = QStringLiteral("無法開啟備份檔案");
        return false;
    }

    emit progressMessage(QStringLiteral("正在還原備份..."));

    for (bool more = zip.goToFirstFile(); more; more = zip.goToNextFile()) {
        const QString name = zip.getCurrentFileName();
        const QString destPath = serverDir + "/" + name;
        QDir().mkpath(QFileInfo(destPath).absolutePath());

        QuaZipFile src(&zip);
        src.open(QIODevice::ReadOnly);
        QFile dst(destPath);
        if (dst.open(QIODevice::WriteOnly)) {
            dst.write(src.readAll());
            dst.close();
        }
        src.close();
    }

    zip.close();
    emit progressMessage(QStringLiteral("還原完成"));
    return true;
}

QStringList BackupManager::listBackups(const QString &serverDir) const
{
    QDir dir(serverDir);
    return dir.entryList({"backup_*.zip"}, QDir::Files, QDir::Time | QDir::Reversed);
}

bool BackupManager::deleteBackup(const QString &backupPath, QString *errorOut)
{
    if (!QFile::remove(backupPath)) {
        if (errorOut) *errorOut = QStringLiteral("無法刪除備份檔案");
        return false;
    }
    return true;
}
