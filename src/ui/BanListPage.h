#pragma once
#include <QWidget>
#include <QTableWidget>
#include <QPushButton>
#include <QTabWidget>
#include "../core/ServerInstance.h"
#include "../core/ServerProcessManager.h"

// 封鎖名單分頁：直接讀寫 banned-players.json / banned-ips.json，
// 不需要伺服器啟動也能查看和解除封鎖。若伺服器目前正在執行中，
// 解除封鎖時會額外送出 pardon 命令讓伺服器記憶體內的狀態同步更新
// （否則要等伺服器重啟才會重新讀取這兩個檔案）。
class BanListPage : public QWidget
{
    Q_OBJECT
public:
    explicit BanListPage(QWidget *parent = nullptr);
    void loadServer(const ServerInstance &server);
    void setProcessManager(ServerProcessManager *pm);

private slots:
    void onPardonPlayer();
    void onPardonIp();
    void refreshLists();

private:
    void setupUi();

    ServerInstance m_server;
    ServerProcessManager *m_procMgr = nullptr;

    QTabWidget *m_tabs;

    // 玩家封鎖清單
    QTableWidget *m_playerTable; // 欄位：玩家名稱, UUID, 原因, 到期時間
    QPushButton  *m_pardonPlayerBtn;

    // IP 封鎖清單
    QTableWidget *m_ipTable; // 欄位：IP, 原因, 到期時間
    QPushButton  *m_pardonIpBtn;
};
