#include "CreateServerWizard.h"
#include "../core/JarDetector.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QMessageBox>
#include <QFileDialog>
#include <QDir>
#include <QTimer>
#include <QFileInfo>
#include <QLabel>
#include <QCoreApplication>

CreateServerWizard::CreateServerWizard(ServerDirectoryManager *dirManager, QWidget *parent)
    : QDialog(parent), m_dirManager(dirManager)
{
    setWindowTitle("新增伺服器");
    setMinimumWidth(520);

    m_fetcher = new VersionFetcher(this);
    m_worker  = new InstallerWorker(this);
    m_paperDl = new PaperPurpurDownloader(this);
    m_buildToolsRunner = new SpigotBuildToolsRunner(this);

    connect(m_fetcher, &VersionFetcher::versionsReady,     this, &CreateServerWizard::onVersionsReady);
    connect(m_fetcher, &VersionFetcher::gameVersionsReady, this, &CreateServerWizard::onGameVersionsReady);
    connect(m_fetcher, &VersionFetcher::fetchProgress,     this, &CreateServerWizard::appendLog);
    connect(m_fetcher, &VersionFetcher::fetchError, this, [this](const QString &e){ appendLog("[錯誤] "+e); });

    auto *layout = new QVBoxLayout(this);
    auto *form   = new QFormLayout();

    m_loaderCombo = new QComboBox(this);
    populateLoaderCombo();
    connect(m_loaderCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &CreateServerWizard::onLoaderChanged);

    m_gameVersionCombo   = new QComboBox(this); m_gameVersionCombo->setEditable(true);
    m_loaderVersionCombo = new QComboBox(this); m_loaderVersionCombo->setEditable(true);

    m_nameEdit = new QLineEdit(this);
    m_nameEdit->setPlaceholderText("例如：我的生存伺服器");

    m_javaPathEdit = new QLineEdit(this);
    m_javaPathEdit->setPlaceholderText("留空 = 使用系統 PATH 中的 java");
    m_javaBtn = new QPushButton("瀏覽...", this);
    connect(m_javaBtn, &QPushButton::clicked, this, &CreateServerWizard::onBrowseJava);
    auto *javaRow = new QHBoxLayout();
    javaRow->addWidget(m_javaPathEdit, 1);
    javaRow->addWidget(m_javaBtn);

    form->addRow("載入器類型",   m_loaderCombo);
    form->addRow("遊戲版本",     m_gameVersionCombo);
    form->addRow("載入器版本",   m_loaderVersionCombo);
    form->addRow("伺服器名稱",   m_nameEdit);
    form->addRow("Java 執行檔", javaRow);
    layout->addLayout(form);

    m_pathPreview = new QLabel(this);
    m_pathPreview->setObjectName("PathPreview");
    m_pathPreview->setWordWrap(true);
    layout->addWidget(m_pathPreview);

    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 100);
    m_progressBar->setVisible(false);
    layout->addWidget(m_progressBar);

    m_logView = new QPlainTextEdit(this);
    m_logView->setReadOnly(true);
    m_logView->setMinimumHeight(80);
    m_logView->setMaximumHeight(140);
    layout->addWidget(m_logView);

    // 安裝完成大字提示（預設隱藏）
    m_doneLabel = new QLabel("✅  安裝完成！\n請在左側清單選擇剛建立的伺服器以開始使用", this);
    m_doneLabel->setAlignment(Qt::AlignCenter);
    m_doneLabel->setStyleSheet("font-size:18px; font-weight:700; color:#6fdc6f; padding:12px;");
    m_doneLabel->setVisible(false);
    layout->addWidget(m_doneLabel);

    auto *btnRow = new QHBoxLayout();
    m_createBtn = new QPushButton("建立並下載", this);
    m_createBtn->setObjectName("PrimaryButton");
    connect(m_createBtn, &QPushButton::clicked, this, &CreateServerWizard::onCreateClicked);

    // 只有 Spigot/Bukkit 流程用得到：使用者在外部的 BuildTools 主控台
    // 視窗或瀏覽器裡把 jar 弄好之後，回來按這顆才會跳出檔案選擇視窗。
    // 平常（其他載入器）隱藏起來，onLoaderChanged 會依選擇切換顯示狀態。
    m_importJarBtn = new QPushButton("我已完成建置，選擇 jar...", this);
    m_importJarBtn->setVisible(false);
    connect(m_importJarBtn, &QPushButton::clicked, this, &CreateServerWizard::onImportBuiltJarClicked);

    auto *cancelBtn = new QPushButton("關閉", this);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    btnRow->addStretch();
    btnRow->addWidget(m_importJarBtn);
    btnRow->addWidget(cancelBtn);
    btnRow->addWidget(m_createBtn);
    layout->addLayout(btnRow);

    auto updatePreview = [this]() {
        const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
        const QString path = ServerInstance::buildPath(
            m_dirManager->installRoot(), loader,
            m_loaderVersionCombo->currentText(),
            m_gameVersionCombo->currentText(),
            m_nameEdit->text().isEmpty() ? "<伺服器名稱>" : m_nameEdit->text());
        m_pathPreview->setText("將建立於：" + path);
    };
    connect(m_loaderCombo,        QOverload<int>::of(&QComboBox::currentIndexChanged), this, updatePreview);
    connect(m_gameVersionCombo,   &QComboBox::currentTextChanged,  this, updatePreview);
    connect(m_loaderVersionCombo, &QComboBox::currentTextChanged,  this, updatePreview);
    connect(m_nameEdit,           &QLineEdit::textChanged,          this, updatePreview);

    // 這裡才呼叫 startDisableRevoke()：它內部會呼叫 appendLog()，
    // 而 appendLog() 依賴 m_logView，必須等 m_logView（以及其他 UI 元件）
    // 都已經 new 出來之後才能安全呼叫，否則會對空指標寫入直接崩潰
    // ——這正是之前「一按新增伺服器就閃退」的原因。
    startDisableRevoke();

    appendLog("正在抓取版本清單...");
    m_fetcher->fetchAll();
    onLoaderChanged(0);
    updatePreview();
}

CreateServerWizard::~CreateServerWizard()
{
    // 精靈關閉（無論是安裝完成自動關閉、使用者按取消、或直接叉掉視窗）
    // 都要結束 DisableRevoke.exe，讓系統的憑證吊銷檢查恢復正常。
    stopDisableRevoke();
}

void CreateServerWizard::startDisableRevoke()
{
    if (m_disableRevokeStarted) return;

    // 用 applicationDirPath() 組出絕對路徑，而不是相對路徑 .\DisableRevoke.exe。
    // 相對路徑依賴「目前工作目錄」剛好等於 exe 所在目錄，但如果使用者從
    // 捷徑、命令列或其他工具啟動並指定了不同的啟動目錄，相對路徑就會抓錯地方。
    // 這裡跟 ResourceGuard 開機檢查用的是同一個路徑計算方式，保證兩邊一致。
    const QString exePath = QDir(QCoreApplication::applicationDirPath())
                                 .filePath("DisableRevoke.exe");
    QProcess::startDetached(exePath);
    m_disableRevokeStarted = true;
    appendLog("[系統] 已啟動 DisableRevoke.exe（暫時略過憑證吊銷檢查）");
}

void CreateServerWizard::stopDisableRevoke()
{
    if (!m_disableRevokeStarted) return;

    // 不帶 /f：讓 DisableRevoke.exe 有機會自己處理善後（例如恢復系統設定），
    // 而不是被強制中止。
    QProcess::startDetached("taskkill", {"/im", "DisableRevoke.exe"});
    m_disableRevokeStarted = false;
}

void CreateServerWizard::populateLoaderCombo()
{
    for (auto t : {ModloaderType::Vanilla, ModloaderType::Fabric, ModloaderType::Quilt,
                    ModloaderType::Forge, ModloaderType::NeoForge,
                    ModloaderType::Paper, ModloaderType::Purpur,
                    ModloaderType::Spigot, ModloaderType::Bukkit})
        m_loaderCombo->addItem(modloaderName(t), static_cast<int>(t));
}

void CreateServerWizard::onBrowseJava()
{
    const QString path = QFileDialog::getOpenFileName(
        this, "選擇 Java 執行檔", "C:/Program Files/Java",
        "Java 執行檔 (java.exe);;所有檔案 (*.*)");
    if (!path.isEmpty()) m_javaPathEdit->setText(path);
}

void CreateServerWizard::appendLog(const QString &line)
{
    m_logView->appendPlainText(line);
    m_logView->ensureCursorVisible();
}

void CreateServerWizard::setBusy(bool busy)
{
    m_loaderCombo->setEnabled(!busy);
    m_gameVersionCombo->setEnabled(!busy);
    m_loaderVersionCombo->setEnabled(!busy);
    m_nameEdit->setEnabled(!busy);
    m_javaPathEdit->setEnabled(!busy);
    m_javaBtn->setEnabled(!busy);
    m_createBtn->setEnabled(!busy);
    m_progressBar->setVisible(busy);
}

void CreateServerWizard::onVersionsReady(ModloaderType type, const QList<ModloaderVersion> &versions)
{
    m_versionCache[type] = versions;
    if (static_cast<ModloaderType>(m_loaderCombo->currentData().toInt()) == type)
        onLoaderChanged(m_loaderCombo->currentIndex());
}

void CreateServerWizard::onGameVersionsReady(ModloaderType type, const QStringList &mcVersions)
{
    m_gameVersionCache[type] = mcVersions;
    if (static_cast<ModloaderType>(m_loaderCombo->currentData().toInt()) == type)
        onLoaderChanged(m_loaderCombo->currentIndex());
}

void CreateServerWizard::onLoaderChanged(int)
{
    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    m_gameVersionCombo->clear();
    m_loaderVersionCombo->clear();

    // 「我已完成建置」按鈕只在 Spigot/Bukkit 流程有意義，切去其他載入器
    // 就藏起來，同時把上一輪殘留的匯入目標路徑清掉避免誤用。
    const bool isSpigotFamily = (loader == ModloaderType::Spigot || loader == ModloaderType::Bukkit);
    m_importJarBtn->setVisible(isSpigotFamily);
    if (!isSpigotFamily) m_pendingSpigotServerDir.clear();

    switch (loader) {
    case ModloaderType::Vanilla:
        m_loaderVersionCombo->setEnabled(false);
        for (const auto &v : m_versionCache.value(loader))
            m_gameVersionCombo->addItem(v.mcVersion);
        break;
    case ModloaderType::Fabric:
    case ModloaderType::Quilt:
        m_loaderVersionCombo->setEnabled(true);
        for (const QString &mc : m_gameVersionCache.value(loader))
            m_gameVersionCombo->addItem(mc);
        for (const auto &v : m_versionCache.value(loader))
            m_loaderVersionCombo->addItem(v.loaderVersion.isEmpty() ? v.displayName : v.loaderVersion);
        break;
    case ModloaderType::Forge:
    case ModloaderType::NeoForge: {
        m_loaderVersionCombo->setEnabled(true);
        QStringList mcs;
        for (const auto &v : m_versionCache.value(loader))
            if (!mcs.contains(v.mcVersion)) mcs << v.mcVersion;
        m_gameVersionCombo->addItems(mcs);
        connect(m_gameVersionCombo, &QComboBox::currentTextChanged, this,
            [this, loader](const QString &mc) {
                m_loaderVersionCombo->clear();
                for (const auto &v : m_versionCache.value(loader))
                    if (v.mcVersion == mc) m_loaderVersionCombo->addItem(v.loaderVersion);
            }, Qt::UniqueConnection);
        if (!mcs.isEmpty())
            for (const auto &v : m_versionCache.value(loader))
                if (v.mcVersion == mcs.first()) m_loaderVersionCombo->addItem(v.loaderVersion);
        break;
    }
    case ModloaderType::Paper:
    case ModloaderType::Purpur:
        m_loaderVersionCombo->setEnabled(false);
        m_gameVersionCombo->setEditable(true);
        m_gameVersionCombo->addItem("1.21.1");
        break;
    case ModloaderType::Spigot:
    case ModloaderType::Bukkit:
        // 跟 Paper/Purpur 一樣讓使用者自己輸入版本號——但這裡沒有
        // versions-api 可以查詢清單，BuildTools 支援的版本範圍完全
        // 取決於 SpigotMC 有沒有維護對應版本的 BuildData，所以不像
        // Paper/Purpur 那樣先給一個「保證存在」的預設版本，只給常見
        // 版本當輸入範例，實際能不能編譯要跑了才知道。
        m_loaderVersionCombo->setEnabled(false);
        m_gameVersionCombo->setEditable(true);
        m_gameVersionCombo->addItem("1.21.1");
        appendLog(loader == ModloaderType::Bukkit
            ? QStringLiteral("Bukkit 會開啟瀏覽器前往 getbukkit.org，下載完成後回來按「我已完成建置」選擇 jar。")
            : QStringLiteral("Spigot 沒有官方預編譯 jar，需要在本機用 BuildTools 現場編譯，"
                              "請確認電腦已安裝 git，且 java 版本跟目標 Minecraft 版本相容，"
                              "編譯視窗跳出來後請耐心等它跑完，完成後回來按「我已完成建置」選擇 jar。"));
        break;
    default: break;
    }
}

void CreateServerWizard::onCreateClicked()
{
    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    QString error;
    // 建立精靈目前沒有記憶體設定欄位，先用 1024/4096 MB 當預設值
    // （跟 MainWindow::onStartStopToggled 舊版寫死的預設一致），
    // 之後若要讓使用者在建立時就自訂記憶體，這裡是要加欄位的地方。
    const QString path = m_dirManager->createServerDirectory(
        loader, m_loaderVersionCombo->currentText(),
        m_gameVersionCombo->currentText(), m_nameEdit->text(),
        m_javaPathEdit->text().trimmed(), 1024, 4096, &error);

    if (path.isEmpty()) { QMessageBox::warning(this, "建立失敗", error); return; }

    setBusy(true);
    appendLog("資料夾已建立：" + path);

    if (loader == ModloaderType::Paper || loader == ModloaderType::Purpur)
        runPaperPurpurFlow(path);
    else if (loader == ModloaderType::Spigot || loader == ModloaderType::Bukkit)
        runSpigotBuildToolsFlow(path);
    else
        runInstallerWorkerFlow(path);
}

void CreateServerWizard::runInstallerWorkerFlow(const QString &serverDir)
{
    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    InstallConfig cfg;
    cfg.type              = loader;
    cfg.version.mcVersion     = m_gameVersionCombo->currentText();
    cfg.version.loaderVersion = m_loaderVersionCombo->currentText();
    cfg.target     = InstallTarget::Server;
    cfg.installDir = serverDir;
    cfg.javaPath   = m_javaPathEdit->text().trimmed();
    cfg.useNogui   = true;

    connect(m_worker, &InstallerWorker::progressMessage, this, &CreateServerWizard::appendLog, Qt::UniqueConnection);
    connect(m_worker, &InstallerWorker::progressPercent, this,
        [this](int p){ if(p<0)m_progressBar->setRange(0,0); else{m_progressBar->setRange(0,100);m_progressBar->setValue(p);} },
        Qt::UniqueConnection);
    connect(m_worker, &InstallerWorker::installFinished, this,
        [this, serverDir](bool ok, const QString &msg){
            appendLog(msg);
            if (!ok){ setBusy(false); QMessageBox::warning(this,"安裝失敗",msg); return; }
            verifyAndFinish(serverDir);
        }, Qt::UniqueConnection);
    m_worker->install(cfg);
}

void CreateServerWizard::runPaperPurpurFlow(const QString &serverDir)
{
    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    const QString mcVer = m_gameVersionCombo->currentText();

    connect(m_paperDl, &PaperPurpurDownloader::progressMessage, this, &CreateServerWizard::appendLog, Qt::UniqueConnection);
    connect(m_paperDl, &PaperPurpurDownloader::progressPercent, this,
        [this](int p){ if(p<0)m_progressBar->setRange(0,0); else{m_progressBar->setRange(0,100);m_progressBar->setValue(p);} },
        Qt::UniqueConnection);
    connect(m_paperDl, &PaperPurpurDownloader::downloadFinished, this,
        [this, serverDir](bool ok, const QString &jar, const QString &err){
            if (!ok){ setBusy(false); appendLog("[錯誤] "+err); QMessageBox::warning(this,"下載失敗",err); return; }
            appendLog("下載完成："+jar);
            verifyAndFinish(serverDir);
        }, Qt::UniqueConnection);
    m_paperDl->download(loader, mcVer, serverDir);
}

void CreateServerWizard::runSpigotBuildToolsFlow(const QString &serverDir)
{
    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    const QString mcVer = m_gameVersionCombo->currentText();
    const QString javaPath = m_javaPathEdit->text().trimmed();

    // 記住這一輪要匯入到哪個資料夾——使用者去外部視窗/瀏覽器忙的這段
    // 期間，精靈本身還開著，等他按下「我已完成建置」時要用得到。
    m_pendingSpigotServerDir = serverDir;

    connect(m_buildToolsRunner, &SpigotBuildToolsRunner::statusMessage,
            this, &CreateServerWizard::appendLog, Qt::UniqueConnection);

    connect(m_buildToolsRunner, &SpigotBuildToolsRunner::builderLaunchFailed, this,
        [this](const QString &err){
            setBusy(false);
            appendLog("[錯誤] " + err);
            QMessageBox::warning(this, "無法開啟建置器", err);
        }, Qt::UniqueConnection);

    connect(m_buildToolsRunner, &SpigotBuildToolsRunner::builderLaunched, this,
        [this](){
            // 建置器（BuildTools 視窗或瀏覽器）已經開了，接下來是使用者自己
            // 的事，精靈這邊不用再顯示忙碌狀態擋住整個介面，只留提示跟
            // 匯入按鈕給使用者，讓他弄完再回來按。
            setBusy(false);
            m_progressBar->setRange(0, 1);
            m_progressBar->setValue(0);
            appendLog("建置器視窗已開啟，完成後請回來按「我已完成建置，選擇 jar...」。");
        }, Qt::UniqueConnection);

    m_progressBar->setRange(0, 0); // 下載 BuildTools.jar 這一小段仍顯示忙碌動畫
    m_buildToolsRunner->start(loader, mcVer, javaPath);
}

void CreateServerWizard::onImportBuiltJarClicked()
{
    if (m_pendingSpigotServerDir.isEmpty()) {
        QMessageBox::information(this, "提示", "請先按「建立並下載」開始流程。");
        return;
    }

    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    const QString mcVer = m_gameVersionCombo->currentText();
    const QString serverDir = m_pendingSpigotServerDir;

    connect(m_buildToolsRunner, &SpigotBuildToolsRunner::importFinished, this,
        [this, serverDir](const QString &jar){
            appendLog("已匯入：" + jar);
            verifyAndFinish(serverDir);
        }, Qt::UniqueConnection);

    connect(m_buildToolsRunner, &SpigotBuildToolsRunner::importFailed, this,
        [this](const QString &err){
            appendLog("[錯誤] " + err);
        }, Qt::UniqueConnection);

    m_buildToolsRunner->importBuiltJar(loader, mcVer, serverDir, this);
}

void CreateServerWizard::verifyAndFinish(const QString &serverDir)
{
    const auto loader = static_cast<ModloaderType>(m_loaderCombo->currentData().toInt());
    QDir dir(serverDir);
    bool installOk = false;
    QString resultMsg;

    switch (loader) {
    case ModloaderType::Vanilla: {
        // Vanilla：找到 server.jar 即完成
        const auto jars = dir.entryList({"server.jar","minecraft_server*.jar"}, QDir::Files);
        installOk = !jars.isEmpty();
        resultMsg = installOk
            ? "Vanilla 安裝完成：" + jars.first()
            : "找不到 server.jar，安裝可能失敗";
        break;
    }
    case ModloaderType::Fabric:
    case ModloaderType::Quilt: {
        // Fabric/Quilt：找到 *-server-launch.jar 或 libraries/ 資料夾
        const auto jars = dir.entryList({"*server-launch.jar","*launch.jar"}, QDir::Files);
        const bool hasLibs = QDir(serverDir + "/libraries").exists();
        installOk = !jars.isEmpty() || hasLibs;
        resultMsg = installOk
            ? QString("%1 安裝完成").arg(modloaderName(loader))
            : "找不到 launcher jar，安裝可能失敗";
        break;
    }
    case ModloaderType::Forge:
    case ModloaderType::NeoForge: {
        // Forge/NeoForge 1.17+：生成 run.bat / run.sh + libraries/
        // Forge 舊版：生成 forge-xxx-universal.jar
        const bool hasRunBat  = QFile::exists(serverDir + "/run.bat");
        const bool hasRunSh   = QFile::exists(serverDir + "/run.sh");
        const bool hasLibs    = QDir(serverDir + "/libraries").exists();
        const auto universals = dir.entryList({"forge-*-universal.jar","neoforge-*.jar"}, QDir::Files);
        installOk = (hasRunBat || hasRunSh || !universals.isEmpty()) && hasLibs;
        if (installOk) {
            resultMsg = hasRunBat
                ? QString("%1 安裝完成（run.bat）").arg(modloaderName(loader))
                : QString("%1 安裝完成（universal jar）").arg(modloaderName(loader));
        } else {
            resultMsg = "找不到 run.bat 或 universal jar，安裝可能失敗";
        }
        break;
    }
    case ModloaderType::Paper:
    case ModloaderType::Purpur: {
        // Paper/Purpur：直接下載 fat jar
        const auto jars = dir.entryList({"paper-*.jar","purpur-*.jar"}, QDir::Files);
        installOk = !jars.isEmpty();
        resultMsg = installOk
            ? QString("%1 下載完成：%2").arg(modloaderName(loader), jars.first())
            : "找不到伺服器 jar，下載可能失敗";
        break;
    }
    case ModloaderType::Spigot:
    case ModloaderType::Bukkit: {
        // Spigot/Bukkit：SpigotBuildToolsRunner 編譯完成後複製過來的 jar
        const auto jars = dir.entryList({"spigot-*.jar","craftbukkit-*.jar"}, QDir::Files);
        installOk = !jars.isEmpty();
        resultMsg = installOk
            ? QString("%1 編譯完成：%2").arg(modloaderName(loader), jars.first())
            : "找不到編譯完成的 jar，BuildTools 可能執行失敗";
        break;
    }
    default: {
        // 其他：找任何非 installer 的 jar
        const auto jars = dir.entryList({"*.jar"}, QDir::Files);
        for (const QString &j : jars) {
            if (!j.toLower().contains("installer")) {
                installOk = true;
                resultMsg = "安裝完成：" + j;
                break;
            }
        }
        if (!installOk) resultMsg = "找不到伺服器 jar";
        break;
    }
    }

    appendLog(resultMsg);

    // 用 JarDetector 二次驗證（有 jar 的情況下）
    const auto allJars = dir.entryList({"*.jar"}, QDir::Files);
    for (const QString &j : allJars) {
        if (j.toLower().contains("installer")) continue;
        const DetectionResult det = JarDetector::analyze(serverDir + "/" + j);
        if (det.isValid()) {
            appendLog(QString("JarDetector 驗證：%1 / MC %2 / Loader %3")
                .arg(det.loaderType, det.gameVersion, det.loaderVersion));
        }
        break;
    }

    // 安裝流程最後一行提示：關閉視窗、刷新面板
    appendLog("請關閉頁面，刷新面板");

    setBusy(false);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(installOk ? 100 : 0);
    m_doneLabel->setText(installOk
        ? "✅  安裝完成！請在左側清單選擇剛建立的伺服器"
        : "⚠️  安裝可能有問題，請檢查上方日誌");
    m_doneLabel->setStyleSheet(installOk
        ? "font-size:16px;font-weight:700;color:#6fdc6f;padding:12px;"
        : "font-size:16px;font-weight:700;color:#ffaa00;padding:12px;");
    m_doneLabel->setVisible(true);

    emit installationFinished();

    if (installOk) {
        QTimer *t = new QTimer(this);
        t->setSingleShot(true);
        connect(t, &QTimer::timeout, this, &QDialog::accept);
        t->start(3000);
    }
    // 若安裝失敗，不自動關閉，讓使用者看到錯誤訊息
}
