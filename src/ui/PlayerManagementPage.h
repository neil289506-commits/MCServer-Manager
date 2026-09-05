#pragma once
#include <QWidget>
#include <QTableWidget>
#include <QLineEdit>
#include <QPushButton>
#include <QComboBox>
#include <QTabWidget>
#include "../core/ServerInstance.h"
#include "../core/ServerProcessManager.h"

class PlayerManagementPage : public QWidget
{
    Q_OBJECT
public:
    explicit PlayerManagementPage(QWidget *parent = nullptr);
    void loadServer(const ServerInstance &server);
    void setProcessManager(ServerProcessManager *pm);

private slots:
    void onKick();
    void onBanIp();
    void onOp();
    void onDeop();
    void onGiveItem();
    void onAddWhitelist();
    void onRemoveWhitelist();
    void onAddOp();
    void onRemoveOp();
    void onSave();
    void refreshLists();
    void onRefreshOnlinePlayers();       // 主動送出 list 命令
    void onServerLogLine(const QString &serverId, const QString &line); // 解析 list 輸出

private:
    void setupUi();
    void sendCmd(const QString &cmd);
    void parseListOutput(const QString &line); // 解析 "There are X of a max of Y players online: a, b, c"

    ServerInstance       m_server;
    ServerProcessManager *m_procMgr = nullptr;

    // 在線玩家頁
    QTableWidget *m_onlineTable = nullptr;
    QLineEdit    *m_giveItemEdit = nullptr;

    // 白名單頁
    QTableWidget *m_whitelistTable = nullptr;
    QLineEdit    *m_whitelistInput = nullptr;

    // OP 頁
    QTableWidget *m_opTable = nullptr;
    QLineEdit    *m_opInput = nullptr;

    QStringList m_whitelistCache;
    QStringList m_opCache;
};
