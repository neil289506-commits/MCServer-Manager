#include "MainWindow.h"
#include "ui/CreateServerWizard.h"
#include "ui/SettingsDialog.h"
#include "security/CurseForgeSecureStorage.h"
#include <QSettings>
#include <QMessageBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QWidget>
#include <QTabWidget>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QCloseEvent>
#include <QGraphicsOpacityEffect>
#include <QPropertyAnimation>

static QString appDataRoot()
{
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(base);
    return base;
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    // 只要還有任何伺服器在執行中就拒絕關閉：直接關掉管理程式會讓
    // Java 行程變成沒人管的孤兒行程，玩家連線也會無預警斷線。
    const QStringList runningIds = m_procManager->runningServerIds();
    if (!runningIds.isEmpty()) {
        QStringList displayNames;
        for (const QString &id : runningIds) {
            QString label = id;
            for (const auto &s : m_dirManager->cachedServers()) {
                if (s.rootDir == id) { label = s.name; break; }
            }
            displayNames << label;
        }

        QMessageBox::warning(this, "無法關閉",
            QString("還有 %1 個伺服器正在執行中：\n\n%2\n\n"
                    "請先到主控台將這些伺服器關閉，再退出 MC Server Manager。")
                .arg(runningIds.size())
                .arg(displayNames.join("\n")));

        event->ignore();
        return;
    }

    event->accept();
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

        connect(&LanguageManager::instance(), &LanguageManager::languageChanged,
            this, &MainWindow::onLanguageChanged);

    connect(m_procManager, &ServerProcessManager::logLine,
            m_console, &ConsolePanel::appendLine);

    connect(m_procManager, &ServerProcessManager::started, this, [this](const QString &id) {
        m_tabWidget->setCurrentWidget(m_console);
        // 刷新儀表板讓暫停按鈕變成可按
        if (id == m_currentServerId) refreshCurrentDashboard();
    });

    connect(m_procManager, &ServerProcessManager::javaMissing, this, [this](const QString &id) {
        if (id == m_currentServerId) {
            m_console->appendLine(id, "[警告] 偵測到 java.exe 已消失");
            refreshCurrentDashboard();
        }
    });

    connect(m_procManager, &ServerProcessManager::stopped, this,
        [this](const QString &id, int) {
            m_console->clearServer(id);
            if (id == m_currentServerId) refreshCurrentDashboard();
        });
}

void MainWindow::loadCurseForgeApiKey()
{
    // 改用 CurseForgeSecureStorage：RSA 加密儲存在
    // %APPDATA%\ServerManager\CurseforgeAPI.inf，而不是明文存在 QSettings。
    // ensureKeyPairExists() 內部會自動處理首次啟動產生金鑰對的流程。
    if (!CurseForgeSecureStorage::ensureKeyPairExists()) {
        QMessageBox::warning(this, "安全模組初始化失敗",
            "CurseForge API Key 加密模組初始化失敗：\n" + CurseForgeSecureStorage::lastError() +
            "\n\nCurseForge 相關功能（Mod/資源包/資料包搜尋下載）將無法使用，"
            "其他功能不受影響。");
        return;
    }
    const QString key = CurseForgeSecureStorage::loadApiKey();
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
    m_worldMgmt   = new WorldManagementPage(this);
    m_banList     = new BanListPage(this);
    m_banList->setProcessManager(m_procManager);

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
    m_tabWidget->addTab(m_worldMgmt,   "世界");
    m_tabWidget->addTab(m_playerMgmt,  "玩家");
    m_tabWidget->addTab(m_banList,     "封鎖");
    m_tabWidget->addTab(m_backupMgr,   "備份");
    m_tabWidget->addTab(m_perfMonitor, "效能");

    rootLayout->addWidget(m_sidebar,   0);
    rootLayout->addWidget(m_tabWidget, 1);
    setCentralWidget(central);

    // 分頁切換動畫：每次切到新分頁時淡入，取代原本直接「跳」過去的
    // 生硬感。用 QGraphicsOpacityEffect + QPropertyAnimation，
    // 不用整個換成 QStackedWidget，改動範圍最小。
    connect(m_tabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        QWidget *page = m_tabWidget->widget(index);
        if (!page) return;
        auto *effect = new QGraphicsOpacityEffect(page);
        page->setGraphicsEffect(effect);
        auto *fadeIn = new QPropertyAnimation(effect, "opacity", page);
        fadeIn->setDuration(180);
        fadeIn->setStartValue(0.0);
        fadeIn->setEndValue(1.0);
        fadeIn->setEasingCurve(QEasingCurve::OutCubic);
        // 動畫結束後移除特效，避免長期掛著 QGraphicsOpacityEffect
        // 影響該分頁內部元件自己的重繪效能。
        connect(fadeIn, &QPropertyAnimation::finished, page, [page]() {
            page->setGraphicsEffect(nullptr);
        });
        fadeIn->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

void MainWindow::onLanguageChanged(LanguageManager::Language language)
{
    Q_UNUSED(language);
    retranslateUi();
}

void MainWindow::retranslateUi()
{
    setWindowTitle(TR("App.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_dashboard), TR("Dashboard.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_console), TR("Console.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_propsEditor), TR("Properties.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_modBrowser), TR("ContentBrowser.Mods"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_resPack), TR("ContentBrowser.ResourcePacks"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_datapack), TR("ContentBrowser.Datapacks"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_worldMgmt), TR("WorldManager.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_playerMgmt), TR("PlayerManager.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_banList), TR("BanList.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_backupMgr), TR("BackupManager.Title"));
    m_tabWidget->setTabText(m_tabWidget->indexOf(m_perfMonitor), TR("Performance.Title"));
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
    m_console->setActiveServer(serverId);
    for (const auto &s : m_dirManager->cachedServers()) {
        if (s.rootDir != serverId) continue;
        const bool running = m_procManager->isRunning(s.rootDir);
        const bool paused  = m_procManager->isPaused(s.rootDir);
        m_dashboard->showServer(s, running, paused);
        m_propsEditor->loadServer(s);
        m_playerMgmt->loadServer(s);
        m_backupMgr->loadServer(s);
        m_worldMgmt->loadServer(s);
        m_banList->loadServer(s);
        const QString loaderStr = modloaderName(s.loaderType).toLower();
        m_modBrowser->setContext(s.gameVersion, loaderStr, s.rootDir);
        m_resPack->setContext(s.gameVersion, loaderStr, s.rootDir);
        m_datapack->setContext(s.gameVersion, loaderStr, s.rootDir);
        break;
    }
}

void MainWindow::onStartStopToggled(const QString &serverId, bool start)
{
    for (const auto &s : m_dirManager->cachedServers()) {
        if (s.rootDir != serverId) continue;
        if (start)
            m_procManager->start(s.rootDir, s.rootDir, s.jarFileName,
                                  s.javaPath, s.minMemoryMb, s.maxMemoryMb);
        else
            m_procManager->stop(s.rootDir);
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
    SettingsDialog dialog(this);
    if (dialog.exec() != QDialog::Accepted) return;

    const QString key = CurseForgeSecureStorage::loadApiKey();
    m_curseForgeApi->setApiKey(key);
    m_modBrowser->setCurseForgeApi(m_curseForgeApi);
    m_resPack->setCurseForgeApi(m_curseForgeApi);
    m_datapack->setCurseForgeApi(m_curseForgeApi);
}
