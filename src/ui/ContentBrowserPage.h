#pragma once
#include <QWidget>
#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QProgressBar>
#include <QLabel>
#include <QTabWidget>
#include "../network/ModrinthApi.h"
#include "../network/CurseForgeApi.h"

// 內容類型：決定資料夾路徑、Modrinth project type、CurseForge classId
enum class ContentType {
    Mod,          // mods/               modrinth:mod        CF:6
    ResourcePack, // resourcepacks/      modrinth:resourcepack CF:12
    Datapack      // world/datapacks/    modrinth:datapack   CF:6945
};

// 通用的 Mod/資源包/資料包瀏覽頁
// 支援：Modrinth + CurseForge 平台切換、搜尋、版本篩選、下載、批量匯入、啟用/停用/刪除
class ContentBrowserPage : public QWidget
{
    Q_OBJECT
public:
    explicit ContentBrowserPage(ContentType type, QWidget *parent = nullptr);

    void setContext(const QString &gameVersion, const QString &loader, const QString &serverDir);
    void setCurseForgeApi(CurseForgeApi *api);

private slots:
    void onPlatformChanged();
    void onSearchClicked();
    void onItemSelected(int row);
    void onDownloadClicked();
    void onBulkImport();
    void onToggleItem();
    void onDeleteItem();
    void refreshInstalledList();

    // Modrinth
    void onModrinthResults(const QVector<ModrinthModSummary> &results);
    void onModrinthFiles(const QVector<ModrinthFileInfo> &files);

    // CurseForge
    void onCurseForgeResults(const QVector<CurseForgeModSummary> &results);
    void onCurseForgeFiles(qint64 modId, const QVector<CurseForgeFileInfo> &files);
    void onCurseForgeFileUrl(const QString &url);

private:
    void setupUi();
    void downloadFile(const QString &url, const QString &filename);
    QString contentFolder() const;           // 返回對應的資料夾路徑（相對於 serverDir）
    QString modrinthProjectType() const;
    int curseForgeClassId() const;
    int curseForgeLoaderType() const;        // 把 m_loader（"forge"/"fabric"/...）轉成 CurseForge 的 modLoaderType 數字代碼
    QString fileExtension() const;           // .zip 或 .jar

    ContentType  m_type;
    QString      m_gameVersion;
    QString      m_loader;
    QString      m_serverDir;

    ModrinthApi   *m_modrinth   = nullptr;
    CurseForgeApi *m_curseForge = nullptr;

    // 頁籤
    QTabWidget *m_tabs;

    // 搜尋頁
    QComboBox   *m_platformCombo;  // Modrinth / CurseForge
    QLineEdit   *m_searchInput;
    QPushButton *m_searchBtn;
    QTableWidget *m_resultTable;
    QTableWidget *m_filesTable;
    QPushButton *m_downloadBtn;
    QProgressBar *m_progressBar;
    QLabel      *m_statusLabel;

    // 已安裝頁
    QTableWidget *m_installedTable;
    QPushButton  *m_toggleBtn;
    QPushButton  *m_deleteBtn;
    QPushButton  *m_bulkImportBtn;

    QString m_currentProjectId;
    qint64  m_pendingCFModId  = 0; // 目前選取、正在等待 fetchModFiles 回應的 modId，
                                    // 用來擋掉「使用者已經點選別的模組，但舊的檔案清單
                                    // 回應才姍姍來遲」這種 race condition
};
