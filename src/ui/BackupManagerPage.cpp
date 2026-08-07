#include "BackupManagerPage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>

BackupManagerPage::BackupManagerPage(QWidget *parent)
    : QWidget(parent), m_backupMgr(new BackupManager(this))
{
    connect(m_backupMgr, &BackupManager::progressMessage, this, [this](const QString &msg) {
        // 顯示訊息（可加到狀態欄或 log）
    });
    connect(m_backupMgr, &BackupManager::progressPercent, this, [this](int percent) {
        m_progressBar->setValue(percent);
    });

    setupUi();
}

void BackupManagerPage::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel("伺服器備份");
    titleLabel->setObjectName("SectionTitle");
    layout->addWidget(titleLabel);

    auto *btnLayout = new QHBoxLayout();
    m_createBtn = new QPushButton("建立備份");
    m_createBtn->setObjectName("PrimaryButton");
    m_restoreBtn = new QPushButton("還原備份");
    m_deleteBtn = new QPushButton("刪除");

    connect(m_createBtn, &QPushButton::clicked, this, &BackupManagerPage::onCreateBackup);
    connect(m_restoreBtn, &QPushButton::clicked, this, &BackupManagerPage::onRestoreBackup);
    connect(m_deleteBtn, &QPushButton::clicked, this, &BackupManagerPage::onDeleteBackup);

    btnLayout->addWidget(m_createBtn);
    btnLayout->addWidget(m_restoreBtn);
    btnLayout->addWidget(m_deleteBtn);
    btnLayout->addStretch();
    layout->addLayout(btnLayout);

    auto *listLabel = new QLabel("備份檔案清單：");
    layout->addWidget(listLabel);

    m_backupList = new QListWidget();
    m_backupList->setSelectionMode(QAbstractItemView::SingleSelection);
    layout->addWidget(m_backupList, 1);

    m_progressBar = new QProgressBar();
    m_progressBar->setVisible(false);
    layout->addWidget(m_progressBar);
}

void BackupManagerPage::loadServer(const ServerInstance &server)
{
    m_server = server;
    refreshBackupList();
}

void BackupManagerPage::refreshBackupList()
{
    m_backupList->clear();
    if (m_server.rootDir.isEmpty()) return;

    const auto backups = m_backupMgr->listBackups(m_server.rootDir);
    for (const QString &backup : backups) {
        m_backupList->addItem(backup);
    }
}

void BackupManagerPage::onCreateBackup()
{
    if (m_server.rootDir.isEmpty()) {
        QMessageBox::warning(this, "錯誤", "未選擇伺服器");
        return;
    }

    m_progressBar->setVisible(true);
    m_progressBar->setValue(0);
    m_createBtn->setEnabled(false);

    QString error;
    const QString backupName = m_backupMgr->createBackup(m_server.rootDir, &error);
    m_progressBar->setVisible(false);
    m_createBtn->setEnabled(true);

    if (backupName.isEmpty()) {
        QMessageBox::warning(this, "備份失敗", error);
        return;
    }

    QMessageBox::information(this, "成功", QStringLiteral("備份已建立：%1").arg(backupName));
    refreshBackupList();
}

void BackupManagerPage::onRestoreBackup()
{
    const int row = m_backupList->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "請先選擇要還原的備份");
        return;
    }

    const QString backupName = m_backupList->item(row)->text();
    const QString backupPath = m_server.rootDir + "/" + backupName;

    const int ret = QMessageBox::warning(this, "確認",
        QStringLiteral("即將還原備份 %1，這會覆蓋現有檔案。確定繼續嗎？").arg(backupName),
        QMessageBox::Yes | QMessageBox::No);

    if (ret != QMessageBox::Yes) return;

    m_progressBar->setVisible(true);
    m_progressBar->setValue(0);
    m_restoreBtn->setEnabled(false);

    QString error;
    const bool success = m_backupMgr->restoreBackup(m_server.rootDir, backupPath, &error);
    m_progressBar->setVisible(false);
    m_restoreBtn->setEnabled(true);

    if (!success) {
        QMessageBox::warning(this, "還原失敗", error);
        return;
    }

    QMessageBox::information(this, "成功", "備份已還原。");
}

void BackupManagerPage::onDeleteBackup()
{
    const int row = m_backupList->currentRow();
    if (row < 0) {
        QMessageBox::information(this, "提示", "請先選擇要刪除的備份");
        return;
    }

    const QString backupName = m_backupList->item(row)->text();
    const QString backupPath = m_server.rootDir + "/" + backupName;

    const int ret = QMessageBox::warning(this, "確認",
        QStringLiteral("確定要刪除 %1 嗎？").arg(backupName),
        QMessageBox::Yes | QMessageBox::No);

    if (ret != QMessageBox::Yes) return;

    QString error;
    if (m_backupMgr->deleteBackup(backupPath, &error)) {
        QMessageBox::information(this, "成功", "備份已刪除。");
        refreshBackupList();
    } else {
        QMessageBox::warning(this, "刪除失敗", error);
    }
}
