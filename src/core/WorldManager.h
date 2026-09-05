#pragma once
#include <QObject>
#include <QString>
#include <QStringList>

// 處理伺服器「世界」相關操作：
//   1. 更換世界：從使用者選的 zip 解壓，往下找到 level.dat 所在資料夾，
//      把該資料夾整個複製進 <伺服器根目錄>/world/（取代現有世界）
//   2. 生成新世界：寫入 server.properties 的世界生成相關欄位
//   3. 兩種操作都會先把現有 world/ 資料夾備份到
//      <伺服器根目錄>/archived/backup_YYYY-MM-DD/
class WorldManager : public QObject
{
    Q_OBJECT
public:
    explicit WorldManager(QObject *parent = nullptr);

    // 在指定 zip 內尋找 level.dat 所在的資料夾（可能在 zip 根目錄，
    // 也可能巢狀在子資料夾內，例如 MyWorld.zip 內是 MyWorld/level.dat）。
    // 回傳該資料夾在 zip 內的路徑前綴（空字串代表 zip 根目錄本身就是世界資料夾）。
    // 找不到 level.dat 時回傳 false。
    bool findWorldFolderInZip(const QString &zipPath, QString &outInternalFolderPath, QString *errorOut = nullptr);

    // 備份現有 world/ 資料夾到 archived/backup_YYYY-MM-DD/，
    // 若當天已經備份過（資料夾已存在）會在後面加 _2、_3 遞增避免覆蓋。
    // 回傳實際備份到的資料夾名稱，失敗回傳空字串。
    QString backupCurrentWorld(const QString &serverDir, QString *errorOut = nullptr);

    // 完整流程：備份舊世界 → 從 zip 解壓 → 複製到 <serverDir>/world/
    bool replaceWorld(const QString &serverDir, const QString &zipPath, QString *errorOut = nullptr);

    // 完整流程：備份舊世界 → 刪除 world/ 資料夾（讓伺服器下次啟動時
    // 依照 server.properties 的設定自動重新生成一個新世界）
    bool prepareNewWorld(const QString &serverDir, QString *errorOut = nullptr);

signals:
    void progressMessage(const QString &msg);
};
