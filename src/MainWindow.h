#pragma once
#include <QMainWindow>
#include <QTabWidget>
#include <QLineEdit>
#include "i18n/LanguageManager.h"
#include "core/ServerDirectoryManager.h"
#include "core/ServerProcessManager.h"
#include "network/CurseForgeApi.h"
#include "ui/SidebarWidget.h"
#include "ui/DashboardPage.h"
#include "ui/ConsolePanel.h"
#include "ui/PropertiesEditorPage.h"
#include "ui/ContentBrowserPage.h"
#include "ui/PlayerManagementPage.h"
#include "ui/BackupManagerPage.h"
#include "ui/PerformanceMonitorPage.h"
#include "ui/WorldManagementPage.h"
#include "ui/BanListPage.h"

class QCloseEvent;

class MainWindow : public QMainWindow
{
    Q_OBJECT
public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    // 關閉主視窗前檢查是否還有伺服器在執行中；有的話拒絕關閉並提示使用者，
    // 避免使用者手滑關掉管理程式導致伺服器行程變成孤兒行程、玩家連線中斷。
    void closeEvent(QCloseEvent *event) override;

private slots:
    void onCreateServerRequested();
    void onServerSelected(const QString &serverId);
    void onStartStopToggled(const QString &serverId, bool start);
    void onPauseResumeToggled(const QString &serverId, bool doPause);
    void onDeleteServer(const QString &serverId);
    void onSettingsClicked();
    void onLanguageChanged(LanguageManager::Language language);

private:
    void setupUi();
    void retranslateUi();
    void refreshServerList();
    void refreshCurrentDashboard();
    void loadCurseForgeApiKey();

    QString m_installRoot;
    QString m_currentServerId;

    ServerDirectoryManager  *m_dirManager    = nullptr;
    ServerProcessManager    *m_procManager   = nullptr;
    CurseForgeApi           *m_curseForgeApi = nullptr;

    SidebarWidget           *m_sidebar       = nullptr;
    QTabWidget              *m_tabWidget     = nullptr;
    DashboardPage           *m_dashboard     = nullptr;
    ConsolePanel            *m_console       = nullptr;
    PropertiesEditorPage    *m_propsEditor   = nullptr;
    ContentBrowserPage      *m_modBrowser    = nullptr;
    ContentBrowserPage      *m_resPack       = nullptr;
    ContentBrowserPage      *m_datapack      = nullptr;
    PlayerManagementPage    *m_playerMgmt    = nullptr;
    BackupManagerPage       *m_backupMgr     = nullptr;
    PerformanceMonitorPage  *m_perfMonitor   = nullptr;
    WorldManagementPage     *m_worldMgmt     = nullptr;
    BanListPage             *m_banList       = nullptr;
};
