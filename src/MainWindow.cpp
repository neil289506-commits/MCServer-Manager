#include "MainWindow.h"
#include "ui/CreateServerWizard.h"
#include <QSettings>
#include <QInputDialog>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QTabWidget>
#include <QStandardPaths>
#include <QDir>
#include <QFile>

static QString appDataRoot()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(base);
    return base;
}

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent)
{
    m_installRoot   = appDataRoot();
    m_dirManager    = new ServerDirectoryManager(m_installRoot, this);
    m_procManager   = new ServerProcessManager(this);
    m_curseForgeApi = new CurseForgeApi(this);
    loadCurseForgeApiKey();

    setupUi();
    refreshServerList();

    connect(m_procManager, &ServerProcessManager::logLine,
            m_console, &ConsolePanel::appendLine);

    connect(m_procManager, &ServerProcessManager::started, this, [this](const QString &id) {
        m_tabWidget->setCurrentWidget(m_console);
        // 刷新儀表板讓暫停按鈕變成可按
        if (id == m_currentServerId) refreshCurrentDashboard();

        // 效能監控：拿到剛啟動行程的 PID 和該伺服器設定的 -Xmx 上限，
        // 讓 RAM 百分比用「相對於分配上限」而不是「相對於系統總記憶體」計算。
        // 只監控目前選取中的伺服器，切換伺服器時 onServerSelected 會處理重新綁定。
        if (id == m_currentServerId) {
            for (const auto &s : m_dirManager->cachedServers()) {
                if (s.rootDir != id) continue;
                const qint64 pid = m_procManager->processId(id);
                if (pid > 0)
                    m_perfMonitor->startMonitoring(pid, s.maxMemoryMb);
                break;
            }
        }
    });

    connect(m_procManager, &ServerProcessManager::javaMissing, this, [this](const QString &id) {
        if (id == m_currentServerId) {
            m_console->appendLine(id, "[警告] 偵測到 java.exe 已消失");
            m_perfMonitor->stopMonitoring();
            refreshCurrentDashboard();
        }
    });

    connect(m_procManager, &ServerProcessManager::stopped, this,
        [this](const QString &id, int) {
            if (id == m_currentServerId) {
                m_perfMonitor->stopMonitoring();
                refreshCurrentDashboard();
            }
        });
}

void MainWindow::loadCurseForgeApiKey()
{
    QSettings s;
    const QString key = s.value("curseforge/apiKey").toString();
    if (!key.isEmpty()) m_curseForgeApi->setApiKey(key);
}

void MainWindow::setupUi()
{
    setWindowTitle("MC Server Manager");

    auto *central    = new QWidget(this);
    auto *rootLayout = new QHBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_sidebar = new SidebarWidget(this);
    connect(m_sidebar, &SidebarWidget::createServerClicked, this, &MainWindow::onCreateServerRequested);
    connect(m_sidebar, &SidebarWidget::serverSelected,      this, &MainWindow::onServerSelected);
    connect(m_sidebar, &SidebarWidget::settingsClicked,     this, &MainWindow::onSettingsClicked);
    connect(m_sidebar, &SidebarWidget::refreshClicked,      this, &MainWindow::refreshServerList);

    m_dashboard   = new DashboardPage(this);
    m_console     = new ConsolePanel(this);
    m_propsEditor = new PropertiesEditorPage(this);

    m_modBrowser = new ContentBrowserPage(ContentType::Mod, this);
    m_modBrowser->setCurseForgeApi(m_curseForgeApi);

    m_resPack = new ContentBrowserPage(ContentType::ResourcePack, this);
    m_resPack->setCurseForgeApi(m_curseForgeApi);

    m_datapack = new ContentBrowserPage(ContentType::Datapack, this);
    m_datapack->setCurseForgeApi(m_curseForgeApi);

    m_playerMgmt  = new PlayerManagementPage(this);
    m_playerMgmt->setProcessManager(m_procManager);
    m_backupMgr   = new BackupManagerPage(this);
    m_perfMonitor = new PerformanceMonitorPage(this);

    connect(m_dashboard, &DashboardPage::startStopToggled,     this, &MainWindow::onStartStopToggled);
    connect(m_dashboard, &DashboardPage::pauseResumeToggled,   this, &MainWindow::onPauseResumeToggled);
    connect(m_dashboard, &DashboardPage::deleteServerRequested,this, &MainWindow::onDeleteServer);

    connect(m_console, &ConsolePanel::commandEntered, this, [this](const QString &cmd) {
        if (!m_currentServerId.isEmpty())
            m_procManager->sendCommand(m_currentServerId, cmd);
    });

    m_tabWidget = new QTabWidget(this);
    m_tabWidget->addTab(m_dashboard,   "儀表板");
    m_tabWidget->addTab(m_console,     "終端機");
    m_tabWidget->addTab(m_propsEditor, "設定檔");
    m_tabWidget->addTab(m_modBrowser,  "Mod");
    m_tabWidget->addTab(m_resPack,     "資源包");
    m_tabWidget->addTab(m_datapack,    "資料包");
    m_tabWidget->addTab(m_playerMgmt,  "玩家");
    m_tabWidget->addTab(m_backupMgr,   "備份");
    m_tabWidget->addTab(m_perfMonitor, "效能");

    rootLayout->addWidget(m_sidebar,   0);
    rootLayout->addWidget(m_tabWidget, 1);
    setCentralWidget(central);
}

void MainWindow::refreshServerList()
{
    const auto servers = m_dirManager->scanServers();
    m_sidebar->setServerList(servers);
}

void MainWindow::refreshCurrentDashboard()
{
    if (m_currentServerId.isEmpty()) return;
    for (const auto &s : m_dirManager->cachedServers()) {
        if (s.rootDir == m_currentServerId) {
            m_dashboard->showServer(s,
                m_procManager->isRunning(s.rootDir),
                m_procManager->isPaused(s.rootDir));
            break;
        }
    }
}

void MainWindow::onCreateServerRequested()
{
    auto *wizard = new CreateServerWizard(m_dirManager, this);
    connect(wizard, &CreateServerWizard::installationFinished,
            this, &MainWindow::refreshServerList);
    wizard->setAttribute(Qt::WA_DeleteOnClose);
    wizard->exec();
}

void MainWindow::onServerSelected(const QString &serverId)
{
    m_currentServerId = serverId;
    for (const auto &s : m_dirManager->cachedServers()) {
        if (s.rootDir != serverId) continue;
        const bool running = m_procManager->isRunning(s.rootDir);
        const bool paused  = m_procManager->isPaused(s.rootDir);
        m_dashboard->showServer(s, running, paused);
        m_propsEditor->loadServer(s);
        m_playerMgmt->loadServer(s);
        m_backupMgr->loadServer(s);
        const QString loaderStr = modloaderName(s.loaderType).toLower();
        m_modBrowser->setContext(s.gameVersion, loaderStr, s.rootDir);
        m_resPack->setContext(s.gameVersion, loaderStr, s.rootDir);
        m_datapack->setContext(s.gameVersion, loaderStr, s.rootDir);

        // 效能監控頁面只顯示「目前選取中」的伺服器數據。切換伺服器時，
        // 如果新選的這個正在執行就重新綁定監控目標，否則清空畫面
        // （避免切走後還繼續顯示上一台伺服器的 CPU/RAM 數字）。
        if (running) {
            const qint64 pid = m_procManager->processId(s.rootDir);
            if (pid > 0) m_perfMonitor->startMonitoring(pid, s.maxMemoryMb);
        } else {
            m_perfMonitor->stopMonitoring();
        }
        break;
    }
}

void MainWindow::onStartStopToggled(const QString &serverId, bool start)
{
    for (const auto &s : m_dirManager->cachedServers()) {
        if (s.rootDir != serverId) continue;
        if (start) {
            m_procManager->start(s.rootDir, s.rootDir, s.jarFileName,
                                  s.javaPath, s.minMemoryMb, s.maxMemoryMb);
            // 效能監控頁面之前完全沒被啟動過（startMonitoring 從沒被呼叫），
            // 導致 CPU/RAM 一直顯示 0。這裡在按下啟動後才有 processId 可查，
            // 實際的 startMonitoring 呼叫放在 started 訊號的 lambda 裡
            // （因為 QProcess 的 PID 要等行程真的啟動起來才拿得到）。
            if (s.rootDir == m_currentServerId)
                m_perfMonitor->stopMonitoring(); // 先重置畫面，避免顯示上一個伺服器殘留的數字
        } else {
            m_procManager->stop(s.rootDir);
        }
        break;
    }
}

void MainWindow::onPauseResumeToggled(const QString &serverId, bool doPause)
{
    if (doPause) m_procManager->pause(serverId);
    else         m_procManager->resume(serverId);
    refreshCurrentDashboard();
}

void MainWindow::onDeleteServer(const QString &serverId)
{
    if (!QDir(serverId).removeRecursively()) {
        QMessageBox::warning(this, "刪除失敗", "無法刪除資料夾，請確認資料夾未被佔用。");
        return;
    }
    const QString metaDir = m_installRoot + "/servers";
    for (const QString &ini : QDir(metaDir).entryList({"*.ini"}, QDir::Files)) {
        QSettings meta(metaDir + "/" + ini, QSettings::IniFormat);
        if (meta.value("rootDir").toString() == serverId) {
            QFile::remove(metaDir + "/" + ini);
            break;
        }
    }
    m_currentServerId.clear();
    refreshServerList();
    QMessageBox::information(this, "已刪除", "伺服器已成功刪除。");
}

void MainWindow::onSettingsClicked()
{
    QSettings s;
    const QString cur = s.value("curseforge/apiKey").toString();
    bool ok = false;
    const QString key = QInputDialog::getText(this, "CurseForge API Key",
        "請貼上 API Key（留空 = 清除）：", QLineEdit::Password, cur, &ok);
    if (!ok) return;
    s.setValue("curseforge/apiKey", key);
    m_curseForgeApi->setApiKey(key);
    // 同步更新所有內容頁
    m_modBrowser->setCurseForgeApi(m_curseForgeApi);
    m_resPack->setCurseForgeApi(m_curseForgeApi);
    m_datapack->setCurseForgeApi(m_curseForgeApi);
    QMessageBox::information(this, "已儲存",
        key.isEmpty() ? "已清除 API Key。" : "API Key 已儲存。");
}
