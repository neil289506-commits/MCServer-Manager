#include "ContentBrowserPage.h"
#include "../utils/NestedZipExtractor.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QFileDialog>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

ContentBrowserPage::ContentBrowserPage(ContentType type, QWidget *parent)
    : QWidget(parent), m_type(type)
{
    m_modrinth = new ModrinthApi(this);
    connect(m_modrinth, &ModrinthApi::searchFinished,      this, &ContentBrowserPage::onModrinthResults);
    connect(m_modrinth, &ModrinthApi::versionFilesFinished,this, &ContentBrowserPage::onModrinthFiles);
    connect(m_modrinth, &ModrinthApi::errorOccurred, this, [this](const QString &e){
        m_statusLabel->setText("Modrinth 錯誤：" + e);
    });
    setupUi();
}

void ContentBrowserPage::setCurseForgeApi(CurseForgeApi *api)
{
    m_curseForge = api;
    if (!m_curseForge) return;
    connect(m_curseForge, &CurseForgeApi::searchFinished,      this, &ContentBrowserPage::onCurseForgeResults);
    connect(m_curseForge, &CurseForgeApi::modFilesFinished,    this, &ContentBrowserPage::onCurseForgeFiles);
    connect(m_curseForge, &CurseForgeApi::downloadUrlFinished, this, &ContentBrowserPage::onCurseForgeFileUrl);
    connect(m_curseForge, &CurseForgeApi::errorOccurred, this, [this](const QString &e){
        m_statusLabel->setText("CurseForge 錯誤：" + e);
    });
}

void ContentBrowserPage::setContext(const QString &gameVersion, const QString &loader, const QString &serverDir)
{
    m_gameVersion = gameVersion;
    m_loader      = loader;
    m_serverDir   = serverDir;
    refreshInstalledList();
}

QString ContentBrowserPage::contentFolder() const
{
    switch (m_type) {
    case ContentType::Mod:          return m_serverDir + "/mods";
    case ContentType::ResourcePack: return m_serverDir + "/resourcepacks";
    case ContentType::Datapack:     return m_serverDir + "/world/datapacks";
    }
    return m_serverDir;
}

QString ContentBrowserPage::modrinthProjectType() const
{
    switch (m_type) {
    case ContentType::Mod:          return "mod";
    case ContentType::ResourcePack: return "resourcepack";
    case ContentType::Datapack:     return "datapack";
    }
    return "mod";
}

int ContentBrowserPage::curseForgeClassId() const
{
    switch (m_type) {
    case ContentType::Mod:          return 6;
    case ContentType::ResourcePack: return 12;
    case ContentType::Datapack:     return 6945;
    }
    return 6;
}

int ContentBrowserPage::curseForgeLoaderType() const
{
    // 數值對應官方文件 ModLoaderType 列舉，抽成獨立函式是因為
    // onSearchClicked（搜尋時過濾）跟 onItemSelected（選中模組後查
    // 檔案清單時過濾）都需要同一份對應表，原本兩邊各寫一次容易漏改。
    if (m_loader == "fabric")   return 4;
    if (m_loader == "forge")    return 1;
    if (m_loader == "neoforge") return 6;
    if (m_loader == "quilt")    return 5;
    return 0;
}

QString ContentBrowserPage::fileExtension() const
{
    switch (m_type) {
    case ContentType::Mod:          return "*.jar *.jar.off";
    case ContentType::ResourcePack: return "*.zip *.zip.off";
    case ContentType::Datapack:     return "*.zip *.zip.off";
    }
    return "*.jar *.zip";
}

void ContentBrowserPage::setupUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_tabs = new QTabWidget(this);

    // ===== 搜尋頁 =====
    auto *searchWidget = new QWidget();
    auto *sl = new QVBoxLayout(searchWidget);
    sl->setContentsMargins(12, 12, 12, 12);
    sl->setSpacing(8);

    // 平台選擇 + 搜尋列
    auto *topRow = new QHBoxLayout();
    auto *platLabel = new QLabel("平台：");
    m_platformCombo = new QComboBox();
    m_platformCombo->addItems({"Modrinth", "CurseForge"});
    connect(m_platformCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &ContentBrowserPage::onPlatformChanged);

    m_searchInput = new QLineEdit();
    m_searchInput->setPlaceholderText("搜尋名稱...");
    m_searchBtn = new QPushButton("搜尋");
    m_searchBtn->setObjectName("PrimaryButton");
    connect(m_searchBtn, &QPushButton::clicked, this, &ContentBrowserPage::onSearchClicked);
    connect(m_searchInput, &QLineEdit::returnPressed, this, &ContentBrowserPage::onSearchClicked);

    topRow->addWidget(platLabel);
    topRow->addWidget(m_platformCombo);
    topRow->addSpacing(12);
    topRow->addWidget(m_searchInput, 1);
    topRow->addWidget(m_searchBtn);
    sl->addLayout(topRow);

    // 結果表格
    m_resultTable = new QTableWidget(0, 3);
    m_resultTable->setHorizontalHeaderLabels({"名稱", "描述", "下載數"});
    m_resultTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_resultTable->setColumnWidth(0, 140);
    m_resultTable->setColumnWidth(2, 80);
    m_resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(m_resultTable, &QTableWidget::cellClicked, this, [this](int row, int){
        onItemSelected(row);
    });
    sl->addWidget(m_resultTable, 1);

    // 版本檔案表格（只顯示符合當前遊戲版本的）
    auto *filesLabel = new QLabel("符合版本的檔案：");
    sl->addWidget(filesLabel);

    m_filesTable = new QTableWidget(0, 2);
    m_filesTable->setHorizontalHeaderLabels({"檔名", "Primary"});
    m_filesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_filesTable->setColumnWidth(1, 60);
    m_filesTable->setMaximumHeight(120);
    m_filesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_filesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    sl->addWidget(m_filesTable);

    m_statusLabel = new QLabel("");
    m_statusLabel->setStyleSheet("color:#9aa0a6; font-size:11px;");
    sl->addWidget(m_statusLabel);

    m_progressBar = new QProgressBar();
    m_progressBar->setVisible(false);
    sl->addWidget(m_progressBar);

    auto *dlRow = new QHBoxLayout();
    m_downloadBtn = new QPushButton("下載到伺服器");
    m_downloadBtn->setObjectName("PrimaryButton");
    m_downloadBtn->setEnabled(false);
    connect(m_downloadBtn, &QPushButton::clicked, this, &ContentBrowserPage::onDownloadClicked);
    dlRow->addStretch();
    dlRow->addWidget(m_downloadBtn);
    sl->addLayout(dlRow);

    m_tabs->addTab(searchWidget, "搜尋");

    // ===== 已安裝頁 =====
    auto *instWidget = new QWidget();
    auto *il = new QVBoxLayout(instWidget);
    il->setContentsMargins(12, 12, 12, 12);
    il->setSpacing(8);

    m_installedTable = new QTableWidget(0, 3);
    m_installedTable->setHorizontalHeaderLabels({"檔名", "狀態", "大小"});
    m_installedTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_installedTable->setColumnWidth(1, 70);
    m_installedTable->setColumnWidth(2, 80);
    m_installedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_installedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    il->addWidget(m_installedTable, 1);

    auto *btnRow = new QHBoxLayout();
    m_toggleBtn     = new QPushButton("啟用/停用");
    m_deleteBtn     = new QPushButton("刪除");
    m_bulkImportBtn = new QPushButton("批量匯入...");
    m_bulkImportBtn->setObjectName("PrimaryButton");
    auto *refreshBtn = new QPushButton("重新整理");

    connect(m_toggleBtn,     &QPushButton::clicked, this, &ContentBrowserPage::onToggleItem);
    connect(m_deleteBtn,     &QPushButton::clicked, this, &ContentBrowserPage::onDeleteItem);
    connect(m_bulkImportBtn, &QPushButton::clicked, this, &ContentBrowserPage::onBulkImport);
    connect(refreshBtn,      &QPushButton::clicked, this, &ContentBrowserPage::refreshInstalledList);

    btnRow->addWidget(m_bulkImportBtn);
    btnRow->addWidget(m_toggleBtn);
    btnRow->addWidget(m_deleteBtn);
    btnRow->addStretch();
    btnRow->addWidget(refreshBtn);
    il->addLayout(btnRow);

    m_tabs->addTab(instWidget, "已安裝");
    outer->addWidget(m_tabs);
}

void ContentBrowserPage::onPlatformChanged()
{
    m_resultTable->setRowCount(0);
    m_filesTable->setRowCount(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("已切換平台，請重新搜尋");

    const bool isCF = (m_platformCombo->currentIndex() == 1);
    if (isCF && (!m_curseForge || !m_curseForge->hasApiKey())) {
        m_statusLabel->setText("CurseForge 需要 API Key，請至設定輸入");
    }
}

void ContentBrowserPage::onSearchClicked()
{
    const QString query = m_searchInput->text().trimmed();
    if (query.isEmpty()) return;

    m_resultTable->setRowCount(0);
    m_filesTable->setRowCount(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("搜尋中...");

    if (m_platformCombo->currentIndex() == 0) {
        // Modrinth — 傳入 gameVersion 和 loader 讓 API 自動篩選符合版本
        m_modrinth->searchMods(query, m_gameVersion, m_loader, modrinthProjectType());
    } else {
        if (!m_curseForge || !m_curseForge->hasApiKey()) {
            m_statusLabel->setText("請先在設定輸入 CurseForge API Key");
            return;
        }
        // CurseForge loader 對應數字
        m_curseForge->searchMods(query, m_gameVersion, curseForgeLoaderType(), curseForgeClassId());
    }
}

void ContentBrowserPage::onModrinthResults(const QVector<ModrinthModSummary> &results)
{
    m_statusLabel->setText(QString("找到 %1 個結果（已篩選 %2 版本）").arg(results.size()).arg(m_gameVersion));
    m_resultTable->setRowCount(results.size());
    for (int i = 0; i < results.size(); ++i) {
        const auto &mod = results[i];
        auto *nameItem = new QTableWidgetItem(mod.title);
        nameItem->setData(Qt::UserRole, mod.projectId);
        nameItem->setData(Qt::UserRole + 1, 0); // platform: 0=Modrinth
        m_resultTable->setItem(i, 0, nameItem);
        m_resultTable->setItem(i, 1, new QTableWidgetItem(mod.description));
        m_resultTable->setItem(i, 2, new QTableWidgetItem(QString::number(mod.downloads)));
    }
}

void ContentBrowserPage::onCurseForgeResults(const QVector<CurseForgeModSummary> &results)
{
    m_statusLabel->setText(QString("CurseForge 找到 %1 個結果").arg(results.size()));
    m_resultTable->setRowCount(results.size());
    for (int i = 0; i < results.size(); ++i) {
        const auto &mod = results[i];
        auto *nameItem = new QTableWidgetItem(mod.name);
        nameItem->setData(Qt::UserRole,     mod.modId);
        nameItem->setData(Qt::UserRole + 1, 1); // platform: 1=CurseForge
        m_resultTable->setItem(i, 0, nameItem);
        m_resultTable->setItem(i, 1, new QTableWidgetItem(mod.summary));
        m_resultTable->setItem(i, 2, new QTableWidgetItem(QString::number(mod.downloadCount)));
    }
}

void ContentBrowserPage::onItemSelected(int row)
{
    if (row < 0 || row >= m_resultTable->rowCount()) return;
    m_filesTable->setRowCount(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("正在取得版本清單...");

    auto *nameItem = m_resultTable->item(row, 0);
    const int platform = nameItem->data(Qt::UserRole + 1).toInt();

    if (platform == 0) {
        m_currentProjectId = nameItem->data(Qt::UserRole).toString();
        // Modrinth — 只拿符合 gameVersion 的檔案
        m_modrinth->fetchVersionFiles(m_currentProjectId, m_gameVersion, m_loader);
    } else {
        m_pendingCFModId = nameItem->data(Qt::UserRole).toLongLong();
        // 真正去查這個模組在目前遊戲版本／載入器下有哪些檔案可選，
        // 而不是像之前那樣塞一個假的佔位列——那樣使用者永遠沒有真正的
        // fileId，點下載時 fetchDownloadUrl(modId, 0) 一定會被
        // 「無效的 modId 或 fileId」擋下來。
        m_curseForge->fetchModFiles(m_pendingCFModId, m_gameVersion, curseForgeLoaderType());
    }
}

void ContentBrowserPage::onModrinthFiles(const QVector<ModrinthFileInfo> &files)
{
    m_filesTable->setRowCount(files.size());
    for (int i = 0; i < files.size(); ++i) {
        const auto &f = files[i];
        auto *nameItem = new QTableWidgetItem(f.filename);
        nameItem->setData(Qt::UserRole, f.downloadUrl);
        m_filesTable->setItem(i, 0, nameItem);
        m_filesTable->setItem(i, 1, new QTableWidgetItem(f.isPrimary ? "✓" : ""));
    }
    if (!files.isEmpty()) {
        m_filesTable->selectRow(0);
        m_downloadBtn->setEnabled(true);
        m_statusLabel->setText(QString("找到 %1 個符合 %2 版本的檔案").arg(files.size()).arg(m_gameVersion));
    } else {
        m_statusLabel->setText(QString("此版本（%1）沒有相容的檔案").arg(m_gameVersion));
    }
}

void ContentBrowserPage::onCurseForgeFiles(qint64 modId, const QVector<CurseForgeFileInfo> &files)
{
    // 使用者可能在這個回應回來之前就已經點了別的模組，這種過時回應
    // 直接丟掉，不然會把上一個模組的檔案清單誤植到目前選取的模組上。
    if (modId != m_pendingCFModId) return;

    m_filesTable->setRowCount(files.size());
    for (int i = 0; i < files.size(); ++i) {
        const auto &f = files[i];
        auto *nameItem = new QTableWidgetItem(f.displayName);
        // 真正的 fileId 存在 UserRole 裡，onDownloadClicked 直接從這裡讀，
        // 不再依賴任何成員變數暫存 —— 這就是原本 bug 的根本修法。
        nameItem->setData(Qt::UserRole, f.fileId);
        m_filesTable->setItem(i, 0, nameItem);

        const double sizeMb = f.fileLength / 1024.0 / 1024.0;
        const QString sizeText = QString::number(sizeMb, 'f', 2) + " MB";
        m_filesTable->setItem(i, 1, new QTableWidgetItem(f.fileDate.isEmpty() ? sizeText
                                                                               : (f.fileDate + "  ·  " + sizeText)));
    }

    if (!files.isEmpty()) {
        m_filesTable->selectRow(0);
        m_downloadBtn->setEnabled(true);
        m_statusLabel->setText(QString("找到 %1 個符合 %2 版本的檔案").arg(files.size()).arg(m_gameVersion));
    } else {
        m_statusLabel->setText(QString("此模組沒有符合 %1 版本的檔案").arg(m_gameVersion));
    }
}

void ContentBrowserPage::onCurseForgeFileUrl(const QString &url)
{
    if (url.isEmpty()) {
        m_statusLabel->setText("CurseForge 未回傳下載連結");
        return;
    }
    const QString filename = url.split('/').last();
    downloadFile(url, filename);
}

void ContentBrowserPage::onDownloadClicked()
{
    if (m_serverDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "請先在左側選擇一個伺服器");
        return;
    }
    const int row = m_filesTable->currentRow();
    if (row < 0) { QMessageBox::information(this, "提示", "請先選擇要下載的版本"); return; }

    const int platform = m_resultTable->item(m_resultTable->currentRow(), 0)
                             ? m_resultTable->item(m_resultTable->currentRow(), 0)->data(Qt::UserRole + 1).toInt()
                             : 0;

    if (platform == 1 && m_curseForge) {
        // CurseForge：fileId 是使用者在 m_filesTable 選的那一列，
        // 存在該列 item 的 UserRole 裡（由 onCurseForgeFiles 填入），
        // 不再是永遠是 0 的成員變數。
        const qint64 fileId = m_filesTable->item(row, 0)->data(Qt::UserRole).toLongLong();
        if (fileId <= 0) {
            QMessageBox::warning(this, "錯誤", "找不到這個檔案的 fileId，請重新選擇模組。");
            return;
        }
        m_statusLabel->setText("正在取得 CurseForge 下載連結...");
        m_curseForge->fetchDownloadUrl(m_pendingCFModId, fileId);
    } else {
        const QString url      = m_filesTable->item(row, 0)->data(Qt::UserRole).toString();
        const QString filename = m_filesTable->item(row, 0)->text();
        downloadFile(url, filename);
    }
}

void ContentBrowserPage::downloadFile(const QString &url, const QString &filename)
{
    const QString folder = contentFolder();
    QDir().mkpath(folder);
    const QString dest = folder + "/" + filename;

    if (QFile::exists(dest)) {
        if (QMessageBox::question(this, "覆蓋？",
            filename + " 已存在，是否覆蓋？") != QMessageBox::Yes) return;
    }

    m_progressBar->setVisible(true);
    m_progressBar->setValue(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("正在下載：" + filename);

    auto *nam   = new QNetworkAccessManager(this);
    auto *reply = nam->get(QNetworkRequest(QUrl(url)));

    connect(reply, &QNetworkReply::downloadProgress, this,
        [this](qint64 recv, qint64 total) {
            if (total > 0) m_progressBar->setValue(int(recv * 100 / total));
            else m_progressBar->setRange(0, 0);
        });

    connect(reply, &QNetworkReply::finished, this,
        [this, reply, dest, filename, nam]() {
            m_progressBar->setRange(0, 100);
            m_progressBar->setVisible(false);
            m_downloadBtn->setEnabled(true);
            reply->deleteLater();
            nam->deleteLater();

            if (reply->error() != QNetworkReply::NoError) {
                m_statusLabel->setText("下載失敗：" + reply->errorString());
                return;
            }
            QFile f(dest);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(reply->readAll());
                f.close();
                m_statusLabel->setText("✅ 下載完成：" + filename);
                m_tabs->setCurrentIndex(1);
                refreshInstalledList();
            } else {
                m_statusLabel->setText("無法寫入：" + dest);
            }
        });
}

void ContentBrowserPage::onBulkImport()
{
    if (m_serverDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "請先在左側選擇一個伺服器"); return;
    }

    // 根據類型決定篩選器與目標
    QString filter;
    NestedZipExtractor::TargetType zipTarget;
    
    switch (m_type) {
    case ContentType::Mod:
        filter = "Mod 檔案 (*.jar)";
        zipTarget = NestedZipExtractor::TargetType::ResourcePack; // 不會用到
        break;
    case ContentType::ResourcePack:
        filter = "資源包 (*.zip *.zip.off)";
        zipTarget = NestedZipExtractor::TargetType::ResourcePack;
        break;
    case ContentType::Datapack:
        filter = "資料包 (*.zip *.zip.off)";
        zipTarget = NestedZipExtractor::TargetType::Datapack;
        break;
    }

    const QStringList files = QFileDialog::getOpenFileNames(
        this, "批量匯入", QDir::homePath(), filter);
    if (files.isEmpty()) return;

    const QString folder = contentFolder();
    QDir().mkpath(folder);

    int ok = 0, skip = 0, corrupted = 0;
    
    for (const QString &src : files) {
        const QString filename = QFileInfo(src).fileName();
        const QString dest = folder + "/" + filename;
        
        if (QFile::exists(dest)) { 
            ++skip; 
            continue; 
        }

        // Mod 直接複製
        if (m_type == ContentType::Mod) {
            if (QFile::copy(src, dest)) ++ok;
            continue;
        }

        // 資源包／資料包：嵌套解壓支援
        QString extractError;
        const QString extractedPath = NestedZipExtractor::extractUntilFound(
            src, zipTarget, &extractError);

        if (extractedPath.isEmpty()) {
            ++corrupted;
            QMessageBox::warning(this, "檔案損毀", 
                QString("無法處理 %1：\n%2").arg(filename, extractError));
            continue;
        }

        // 複製解壓結果
        if (QFile::copy(extractedPath, dest)) {
            ++ok;
        }
    }

    QString message;
    if (corrupted > 0) {
        message = QString("批量匯入完成\n"
                          "成功: %1 個\n"
                          "跳過: %2 個（已存在）\n"
                          "損毀: %3 個（無法解壓或缺少標記檔案）")
                          .arg(ok).arg(skip).arg(corrupted);
        QMessageBox::warning(this, "匯入完成（含錯誤）", message);
    } else {
        message = QString("成功匯入 %1 個檔案，跳過 %2 個（已存在）").arg(ok).arg(skip);
        QMessageBox::information(this, "匯入完成", message);
    }

    refreshInstalledList();
}

void ContentBrowserPage::refreshInstalledList()
{
    m_installedTable->setRowCount(0);
    if (m_serverDir.isEmpty()) return;

    const QString folder = contentFolder();
    QDir dir(folder);
    if (!dir.exists()) return;

    // 顯示啟用（.jar/.zip）和停用（.jar.off/.zip.off）
    const QStringList nameFilters = {"*.jar", "*.jar.off", "*.zip", "*.zip.off"};
    const auto entries = dir.entryInfoList(nameFilters, QDir::Files, QDir::Name);
    m_installedTable->setRowCount(entries.size());

    for (int i = 0; i < entries.size(); ++i) {
        const QFileInfo &fi = entries[i];
        const bool enabled  = !fi.fileName().endsWith(".off");

        auto *nameItem = new QTableWidgetItem(fi.fileName());
        nameItem->setData(Qt::UserRole, fi.absoluteFilePath());
        m_installedTable->setItem(i, 0, nameItem);

        auto *statusItem = new QTableWidgetItem(enabled ? "✓ 啟用" : "✗ 停用");
        statusItem->setForeground(QColor(enabled ? "#6fdc6f" : "#ff6b6b"));
        m_installedTable->setItem(i, 1, statusItem);

        m_installedTable->setItem(i, 2,
            new QTableWidgetItem(QString("%1 KB").arg(fi.size() / 1024)));
    }
}

void ContentBrowserPage::onToggleItem()
{
    const int row = m_installedTable->currentRow();
    if (row < 0) { QMessageBox::information(this, "提示", "請先選擇一個檔案"); return; }

    const QString path = m_installedTable->item(row, 0)->data(Qt::UserRole).toString();
    if (path.endsWith(".off"))
        QFile::rename(path, path.left(path.length() - 4));
    else
        QFile::rename(path, path + ".off");
    refreshInstalledList();
}

void ContentBrowserPage::onDeleteItem()
{
    const int row = m_installedTable->currentRow();
    if (row < 0) { QMessageBox::information(this, "提示", "請先選擇一個檔案"); return; }

    const QString path = m_installedTable->item(row, 0)->data(Qt::UserRole).toString();
    const QString name = QFileInfo(path).fileName();
    if (QMessageBox::warning(this, "確認刪除",
        QString("確定要刪除 %1 嗎？").arg(name),
        QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;

    QFile::remove(path);
    refreshInstalledList();
}
