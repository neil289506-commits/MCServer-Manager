#pragma once
#include <QWidget>
#include <QPushButton>
#include <QListWidget>
#include <QProgressBar>
#include "../core/ServerInstance.h"
#include "../core/BackupManager.h"

class BackupManagerPage : public QWidget
{
    Q_OBJECT
public:
    explicit BackupManagerPage(QWidget *parent = nullptr);

    void loadServer(const ServerInstance &server);

private slots:
    void onCreateBackup();
    void onRestoreBackup();
    void onDeleteBackup();
    void refreshBackupList();

private:
    void setupUi();

    ServerInstance m_server;
    BackupManager *m_backupMgr;

    QPushButton *m_createBtn;
    QPushButton *m_restoreBtn;
    QPushButton *m_deleteBtn;
    QListWidget *m_backupList;
    QProgressBar *m_progressBar;
};
