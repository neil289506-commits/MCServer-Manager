#pragma once
#include <QObject>
#include <QString>
#include <QStringList>

class BackupManager : public QObject
{
    Q_OBJECT
public:
    explicit BackupManager(QObject *parent = nullptr);

    // 建立伺服器備份（資料夾壓縮為 zip）
    // 成功回傳備份檔案名稱，失敗回傳空字串
    QString createBackup(const QString &serverDir, QString *errorOut = nullptr);

    // 還原備份（解壓 zip 到伺服器目錄）
    bool restoreBackup(const QString &serverDir, const QString &backupZipPath, QString *errorOut = nullptr);

    // 列出伺服器目錄裡所有備份檔案
    QStringList listBackups(const QString &serverDir) const;

    // 刪除備份檔案
    bool deleteBackup(const QString &backupPath, QString *errorOut = nullptr);

signals:
    void progressMessage(const QString &msg);
    void progressPercent(int percent);
    void backupFinished(bool success, const QString &message);
};
