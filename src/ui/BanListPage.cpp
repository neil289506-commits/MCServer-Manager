#include "BanListPage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QMessageBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>

BanListPage::BanListPage(QWidget *parent) : QWidget(parent)
{
    setupUi();
}

void BanListPage::setProcessManager(ServerProcessManager *pm)
{
    m_procMgr = pm;
}

void BanListPage::setupUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);

    m_tabs = new QTabWidget(this);

    // ===== 玩家封鎖 =====
    auto *playerW = new QWidget();
    auto *pl = new QVBoxLayout(playerW);
    pl->setContentsMargins(12, 12, 12, 12);
    pl->setSpacing(8);

    auto *playerNote = new QLabel(
        "資料來源：banned-players.json（伺服器不需要啟動也能查看）", playerW);
    playerNote->setStyleSheet("color:#9aa0a6; font-size:11px;");
    pl->addWidget(playerNote);

    m_playerTable = new QTableWidget(0, 4, playerW);
    m_playerTable->setHorizontalHeaderLabels({"玩家名稱", "UUID", "原因", "到期時間"});
    m_playerTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    m_playerTable->setColumnWidth(0, 120);
    m_playerTable->setColumnWidth(1, 220);
    m_playerTable->setColumnWidth(3, 100);
    m_playerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_playerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    pl->addWidget(m_playerTable, 1);

    auto *playerBtnRow = new QHBoxLayout();
    m_pardonPlayerBtn = new QPushButton("解除封鎖（Pardon）", playerW);
    m_pardonPlayerBtn->setObjectName("PrimaryButton");
    connect(m_pardonPlayerBtn, &QPushButton::clicked, this, &BanListPage::onPardonPlayer);
    auto *refreshPlayerBtn = new QPushButton("重新整理", playerW);
    connect(refreshPlayerBtn, &QPushButton::clicked, this, &BanListPage::refreshLists);
    playerBtnRow->addWidget(m_pardonPlayerBtn);
    playerBtnRow->addStretch();
    playerBtnRow->addWidget(refreshPlayerBtn);
    pl->addLayout(playerBtnRow);

    m_tabs->addTab(playerW, "玩家封鎖");

    // ===== IP 封鎖 =====
    auto *ipW = new QWidget();
    auto *il = new QVBoxLayout(ipW);
    il->setContentsMargins(12, 12, 12, 12);
    il->setSpacing(8);

    auto *ipNote = new QLabel(
        "資料來源：banned-ips.json（伺服器不需要啟動也能查看）", ipW);
    ipNote->setStyleSheet("color:#9aa0a6; font-size:11px;");
    il->addWidget(ipNote);

    m_ipTable = new QTableWidget(0, 3, ipW);
    m_ipTable->setHorizontalHeaderLabels({"IP 位址", "原因", "到期時間"});
    m_ipTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_ipTable->setColumnWidth(0, 140);
    m_ipTable->setColumnWidth(2, 100);
    m_ipTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ipTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    il->addWidget(m_ipTable, 1);

    auto *ipBtnRow = new QHBoxLayout();
    m_pardonIpBtn = new QPushButton("解除封鎖（Pardon-IP）", ipW);
    m_pardonIpBtn->setObjectName("PrimaryButton");
    connect(m_pardonIpBtn, &QPushButton::clicked, this, &BanListPage::onPardonIp);
    auto *refreshIpBtn = new QPushButton("重新整理", ipW);
    connect(refreshIpBtn, &QPushButton::clicked, this, &BanListPage::refreshLists);
    ipBtnRow->addWidget(m_pardonIpBtn);
    ipBtnRow->addStretch();
    ipBtnRow->addWidget(refreshIpBtn);
    il->addLayout(ipBtnRow);

    m_tabs->addTab(ipW, "IP 封鎖");

    outer->addWidget(m_tabs);
}

void BanListPage::loadServer(const ServerInstance &server)
{
    m_server = server;
    refreshLists();
}

void BanListPage::refreshLists()
{
    m_playerTable->setRowCount(0);
    m_ipTable->setRowCount(0);
    if (m_server.rootDir.isEmpty()) return;

    // ---- 玩家封鎖清單 ----
    QFile playerFile(m_server.rootDir + "/banned-players.json");
    if (playerFile.open(QIODevice::ReadOnly)) {
        const auto doc = QJsonDocument::fromJson(playerFile.readAll());
        for (const auto &v : doc.array()) {
            const auto obj = v.toObject();
            const int row = m_playerTable->rowCount();
            m_playerTable->insertRow(row);
            m_playerTable->setItem(row, 0, new QTableWidgetItem(obj.value("name").toString()));
            m_playerTable->setItem(row, 1, new QTableWidgetItem(obj.value("uuid").toString()));
            m_playerTable->setItem(row, 2, new QTableWidgetItem(obj.value("reason").toString()));
            const QString expires = obj.value("expires").toString();
            m_playerTable->setItem(row, 3, new QTableWidgetItem(
                expires.isEmpty() || expires == "forever" ? "永久" : expires));
        }
    }

    // ---- IP 封鎖清單 ----
    QFile ipFile(m_server.rootDir + "/banned-ips.json");
    if (ipFile.open(QIODevice::ReadOnly)) {
        const auto doc = QJsonDocument::fromJson(ipFile.readAll());
        for (const auto &v : doc.array()) {
            const auto obj = v.toObject();
            const int row = m_ipTable->rowCount();
            m_ipTable->insertRow(row);
            m_ipTable->setItem(row, 0, new QTableWidgetItem(obj.value("ip").toString()));
            m_ipTable->setItem(row, 1, new QTableWidgetItem(obj.value("reason").toString()));
            const QString expires = obj.value("expires").toString();
            m_ipTable->setItem(row, 2, new QTableWidgetItem(
                expires.isEmpty() || expires == "forever" ? "永久" : expires));
        }
    }
}

// 從 JSON 陣列中移除符合 matchKey/matchValue 的項目，回傳是否有移除到東西
static bool removeMatchingEntry(const QString &filePath, const QString &matchKey, const QString &matchValue)
{
    QFile f(filePath);
    if (!f.open(QIODevice::ReadOnly)) return false;
    auto doc = QJsonDocument::fromJson(f.readAll());
    f.close();

    QJsonArray arr = doc.array();
    QJsonArray newArr;
    bool removed = false;
    for (const auto &v : arr) {
        const auto obj = v.toObject();
        if (obj.value(matchKey).toString().compare(matchValue, Qt::CaseInsensitive) == 0) {
            removed = true;
            continue; // 跳過，等同於移除
        }
        newArr.append(obj);
    }

    if (!removed) return false;

    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) return false;
    f.write(QJsonDocument(newArr).toJson());
    f.close();
    return true;
}

void BanListPage::onPardonPlayer()
{
    const int row = m_playerTable->currentRow();
    if (row < 0) { QMessageBox::information(this, "提示", "請先選擇要解除封鎖的玩家"); return; }

    const QString name = m_playerTable->item(row, 0)->text();
    const QString uuid = m_playerTable->item(row, 1)->text();

    if (QMessageBox::question(this, "確認解除封鎖",
            QString("確定要解除 %1 的封鎖嗎？").arg(name)) != QMessageBox::Yes)
        return;

    const QString filePath = m_server.rootDir + "/banned-players.json";
    // 優先用 uuid 比對（更精確），uuid 為空時退回用名稱比對
    const QString matchKey = uuid.isEmpty() ? "name" : "uuid";
    const QString matchValue = uuid.isEmpty() ? name : uuid;

    if (!removeMatchingEntry(filePath, matchKey, matchValue)) {
        QMessageBox::warning(this, "失敗", "無法從 banned-players.json 移除該項目");
        return;
    }

    // 若伺服器目前正在執行，額外送出 pardon 命令同步記憶體內狀態，
    // 否則要等伺服器重啟才會重新讀取這個檔案，體驗上會誤以為沒生效。
    if (m_procMgr && m_procMgr->isRunning(m_server.rootDir)) {
        m_procMgr->sendCommand(m_server.rootDir, "pardon " + name);
    }

    refreshLists();
    QMessageBox::information(this, "完成", name + " 已解除封鎖。");
}

void BanListPage::onPardonIp()
{
    const int row = m_ipTable->currentRow();
    if (row < 0) { QMessageBox::information(this, "提示", "請先選擇要解除封鎖的 IP"); return; }

    const QString ip = m_ipTable->item(row, 0)->text();

    if (QMessageBox::question(this, "確認解除封鎖",
            QString("確定要解除 IP %1 的封鎖嗎？").arg(ip)) != QMessageBox::Yes)
        return;

    const QString filePath = m_server.rootDir + "/banned-ips.json";
    if (!removeMatchingEntry(filePath, "ip", ip)) {
        QMessageBox::warning(this, "失敗", "無法從 banned-ips.json 移除該項目");
        return;
    }

    if (m_procMgr && m_procMgr->isRunning(m_server.rootDir)) {
        m_procMgr->sendCommand(m_server.rootDir, "pardon-ip " + ip);
    }

    refreshLists();
    QMessageBox::information(this, "完成", "IP " + ip + " 已解除封鎖。");
}
