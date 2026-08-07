#include "ModBrowserPage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QMessageBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>

ModBrowserPage::ModBrowserPage(const QString &gameVersion,
                                const QString &loader,
                                QWidget *parent)
    : QWidget(parent), m_gameVersion(gameVersion), m_loader(loader)
{
    m_api = new ModrinthApi(this);
    connect(m_api, &ModrinthApi::searchFinished, this, &ModBrowserPage::onSearchResults);
    connect(m_api, &ModrinthApi::versionFilesFinished, this, &ModBrowserPage::onVersionsReady);
    connect(m_api, &ModrinthApi::errorOccurred, this, [this](const QString &err) {
        QMessageBox::warning(this, "錯誤", "搜尋失敗：" + err);
    });
    setupUi();
}

void ModBrowserPage::setContext(const QString &gameVersion, const QString &loader,
                                 const QString &serverDir)
{
    m_gameVersion = gameVersion;
    m_loader = loader;
    m_serverDir = serverDir;
    refreshInstalledList();
}

void ModBrowserPage::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);

    m_tabs = new QTabWidget(this);

    // ===== 搜尋頁 =====
    auto *searchWidget = new QWidget();
    auto *searchLayout = new QVBoxLayout(searchWidget);
    searchLayout->setContentsMargins(12, 12, 12, 12);
    searchLayout->setSpacing(8);

    auto *searchRow = new QHBoxLayout();
    m_searchInput = new QLineEdit();
    m_searchInput->setPlaceholderText("搜尋 Mod 名稱...");
    m_searchBtn = new QPushButton("搜尋");
    m_searchBtn->setObjectName("PrimaryButton");
    connect(m_searchBtn, &QPushButton::clicked, this, &ModBrowserPage::onSearchClicked);
    connect(m_searchInput, &QLineEdit::returnPressed, this, &ModBrowserPage::onSearchClicked);
    searchRow->addWidget(m_searchInput, 1);
    searchRow->addWidget(m_searchBtn);
    searchLayout->addLayout(searchRow);

    m_resultTable = new QTableWidget();
    m_resultTable->setColumnCount(3);
    m_resultTable->setHorizontalHeaderLabels({"名稱", "描述", "下載數"});
    m_resultTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_resultTable->setColumnWidth(0, 140);
    m_resultTable->setColumnWidth(2, 80);
    m_resultTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_resultTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_resultTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    connect(m_resultTable, &QTableWidget::cellClicked, this, [this](int row, int) {
        onModSelected(row);
    });
    searchLayout->addWidget(m_resultTable, 1);

    auto *filesLabel = new QLabel("可下載版本：");
    searchLayout->addWidget(filesLabel);

    m_filesTable = new QTableWidget();
    m_filesTable->setColumnCount(2);
    m_filesTable->setHorizontalHeaderLabels({"檔名", "Primary"});
    m_filesTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_filesTable->setColumnWidth(1, 60);
    m_filesTable->setMaximumHeight(130);
    m_filesTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_filesTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    searchLayout->addWidget(m_filesTable);

    m_statusLabel = new QLabel("");
    searchLayout->addWidget(m_statusLabel);

    m_progressBar = new QProgressBar();
    m_progressBar->setVisible(false);
    searchLayout->addWidget(m_progressBar);

    auto *dlRow = new QHBoxLayout();
    m_downloadBtn = new QPushButton("下載 Mod 到伺服器");
    m_downloadBtn->setObjectName("PrimaryButton");
    m_downloadBtn->setEnabled(false);
    connect(m_downloadBtn, &QPushButton::clicked, this, &ModBrowserPage::onDownloadClicked);
    dlRow->addStretch();
    dlRow->addWidget(m_downloadBtn);
    searchLayout->addLayout(dlRow);

    m_tabs->addTab(searchWidget, "搜尋 Mod");

    // ===== 已安裝頁 =====
    auto *installedWidget = new QWidget();
    auto *installedLayout = new QVBoxLayout(installedWidget);
    installedLayout->setContentsMargins(12, 12, 12, 12);
    installedLayout->setSpacing(8);

    m_installedTable = new QTableWidget();
    m_installedTable->setColumnCount(3);
    m_installedTable->setHorizontalHeaderLabels({"檔名", "狀態", "大小"});
    m_installedTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_installedTable->setColumnWidth(1, 70);
    m_installedTable->setColumnWidth(2, 80);
    m_installedTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_installedTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    installedLayout->addWidget(m_installedTable, 1);

    auto *modBtnRow = new QHBoxLayout();
    m_toggleBtn = new QPushButton("啟用/停用");
    m_deleteBtn = new QPushButton("刪除");
    auto *refreshBtn = new QPushButton("重新整理");
    connect(m_toggleBtn,  &QPushButton::clicked, this, &ModBrowserPage::onToggleMod);
    connect(m_deleteBtn,  &QPushButton::clicked, this, &ModBrowserPage::onDeleteMod);
    connect(refreshBtn,   &QPushButton::clicked, this, &ModBrowserPage::refreshInstalledList);
    modBtnRow->addWidget(m_toggleBtn);
    modBtnRow->addWidget(m_deleteBtn);
    modBtnRow->addStretch();
    modBtnRow->addWidget(refreshBtn);
    installedLayout->addLayout(modBtnRow);

    m_tabs->addTab(installedWidget, "已安裝 Mod");

    layout->addWidget(m_tabs);
}

// ====== 搜尋 ======

void ModBrowserPage::onSearchClicked()
{
    const QString query = m_searchInput->text().trimmed();
    if (query.isEmpty()) return;
    m_resultTable->setRowCount(0);
    m_filesTable->setRowCount(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("搜尋中...");
    m_api->searchMods(query, m_gameVersion, m_loader);
}

void ModBrowserPage::onSearchResults(const QVector<ModrinthModSummary> &results)
{
    m_statusLabel->setText(QString("找到 %1 個結果").arg(results.size()));
    m_resultTable->setRowCount(results.size());
    for (int i = 0; i < results.size(); ++i) {
        const auto &mod = results[i];
        auto *nameItem = new QTableWidgetItem(mod.title);
        nameItem->setData(Qt::UserRole, mod.projectId);
        m_resultTable->setItem(i, 0, nameItem);
        m_resultTable->setItem(i, 1, new QTableWidgetItem(mod.description));
        m_resultTable->setItem(i, 2, new QTableWidgetItem(
            QString::number(mod.downloads)));
    }
}

void ModBrowserPage::onModSelected(int row)
{
    if (row < 0 || row >= m_resultTable->rowCount()) return;
    m_currentProjectId = m_resultTable->item(row, 0)->data(Qt::UserRole).toString();
    m_filesTable->setRowCount(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("正在取得版本清單...");
    m_api->fetchVersionFiles(m_currentProjectId, m_gameVersion, m_loader);
}

void ModBrowserPage::onVersionsReady(const QVector<ModrinthFileInfo> &files)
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
        m_statusLabel->setText(QString("找到 %1 個可下載版本").arg(files.size()));
    } else {
        m_statusLabel->setText("此遊戲版本/載入器下沒有可用檔案");
    }
}

void ModBrowserPage::onDownloadClicked()
{
    if (m_serverDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "請先在左側選擇一個伺服器");
        return;
    }
    const int row = m_filesTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "請先選擇要下載的版本");
        return;
    }

    const QString url      = m_filesTable->item(row, 0)->data(Qt::UserRole).toString();
    const QString filename = m_filesTable->item(row, 0)->text();
    downloadFile(url, filename);
}

void ModBrowserPage::downloadFile(const QString &url, const QString &filename)
{
    const QString modsDir = m_serverDir + "/mods";
    QDir().mkpath(modsDir);
    const QString destPath = modsDir + "/" + filename;

    if (QFile::exists(destPath)) {
        if (QMessageBox::question(this, "覆蓋確認",
            QString("%1 已存在，確定要覆蓋嗎？").arg(filename)) != QMessageBox::Yes)
            return;
    }

    m_progressBar->setVisible(true);
    m_progressBar->setValue(0);
    m_downloadBtn->setEnabled(false);
    m_statusLabel->setText("正在下載：" + filename);

    auto *nam   = new QNetworkAccessManager(this);
    auto *reply = nam->get(QNetworkRequest(QUrl(url)));

    connect(reply, &QNetworkReply::downloadProgress, this,
        [this](qint64 received, qint64 total) {
            if (total > 0)
                m_progressBar->setValue(int(received * 100 / total));
            else
                m_progressBar->setRange(0, 0);
        });

    connect(reply, &QNetworkReply::finished, this,
        [this, reply, destPath, filename, nam]() {
            m_progressBar->setRange(0, 100);
            m_progressBar->setVisible(false);
            m_downloadBtn->setEnabled(true);
            reply->deleteLater();
            nam->deleteLater();

            if (reply->error() != QNetworkReply::NoError) {
                m_statusLabel->setText("下載失敗：" + reply->errorString());
                return;
            }

            QFile f(destPath);
            if (f.open(QIODevice::WriteOnly)) {
                f.write(reply->readAll());
                f.close();
                m_statusLabel->setText("下載完成：" + filename);
                // 切到已安裝頁並刷新
                m_tabs->setCurrentIndex(1);
                refreshInstalledList();
            } else {
                m_statusLabel->setText("無法寫入檔案：" + destPath);
            }
        });
}

// ====== 已安裝 Mod 管理 ======

void ModBrowserPage::refreshInstalledList()
{
    m_installedTable->setRowCount(0);
    if (m_serverDir.isEmpty()) return;

    const QString modsDir = m_serverDir + "/mods";
    QDir dir(modsDir);
    if (!dir.exists()) return;

    // 顯示 .jar（啟用）和 .jar.off（停用）
    const auto entries = dir.entryInfoList({"*.jar", "*.jar.off"}, QDir::Files, QDir::Name);
    m_installedTable->setRowCount(entries.size());
    for (int i = 0; i < entries.size(); ++i) {
        const QFileInfo &fi = entries[i];
        const bool enabled = fi.suffix() == "jar";

        auto *nameItem = new QTableWidgetItem(fi.fileName());
        nameItem->setData(Qt::UserRole, fi.absoluteFilePath());
        m_installedTable->setItem(i, 0, nameItem);

        auto *statusItem = new QTableWidgetItem(enabled ? "✓ 啟用" : "✗ 停用");
        statusItem->setForeground(QColor(enabled ? "#6fdc6f" : "#ff6b6b"));
        m_installedTable->setItem(i, 1, statusItem);

        m_installedTable->setItem(i, 2, new QTableWidgetItem(
            QString("%1 KB").arg(fi.size() / 1024)));
    }
}

void ModBrowserPage::onToggleMod()
{
    const int row = m_installedTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "請先選擇一個 Mod");
        return;
    }

    const QString path = m_installedTable->item(row, 0)->data(Qt::UserRole).toString();
    if (path.endsWith(".jar.off")) {
        // 停用 -> 啟用
        const QString newPath = path.left(path.length() - 4); // 移除 .off
        QFile::rename(path, newPath);
    } else {
        // 啟用 -> 停用
        QFile::rename(path, path + ".off");
    }
    refreshInstalledList();
}

void ModBrowserPage::onDeleteMod()
{
    const int row = m_installedTable->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "請先選擇一個 Mod");
        return;
    }

    const QString path = m_installedTable->item(row, 0)->data(Qt::UserRole).toString();
    const QString name = QFileInfo(path).fileName();

    if (QMessageBox::warning(this, "確認刪除",
        QString("確定要刪除 %1 嗎？此操作無法復原。").arg(name),
        QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes) return;

    QFile::remove(path);
    refreshInstalledList();
}
