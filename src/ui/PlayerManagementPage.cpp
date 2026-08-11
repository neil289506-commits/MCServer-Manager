#include "PlayerManagementPage.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QHeaderView>
#include <QMessageBox>
#include <QFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>

PlayerManagementPage::PlayerManagementPage(QWidget *parent) : QWidget(parent)
{
    setupUi();
}

void PlayerManagementPage::setProcessManager(ServerProcessManager *pm)
{
    m_procMgr = pm;
    if (!m_procMgr) return;

    // 監聽整個 Console 輸出，只要偵測到 list 指令的回應格式
    // 就解析出目前在線玩家，更新 m_onlineTable。
    connect(m_procMgr, &ServerProcessManager::logLine,
            this, &PlayerManagementPage::onServerLogLine);
}

void PlayerManagementPage::onRefreshOnlinePlayers()
{
    if (m_server.rootDir.isEmpty()) return;
    if (!m_procMgr || !m_procMgr->isRunning(m_server.rootDir)) {
        QMessageBox::information(this, "提示", "伺服器未執行，無法取得在線玩家清單。");
        return;
    }
    sendCmd("list");
}

void PlayerManagementPage::onServerLogLine(const QString &serverId, const QString &line)
{
    if (serverId != m_server.rootDir) return;
    parseListOutput(line);
}

void PlayerManagementPage::parseListOutput(const QString &line)
{
    // Vanilla/Paper/Spigot 的 list 指令輸出格式（英文語系伺服器，Minecraft 內建固定用英文）：
    //   "There are 2 of a max of 20 players online: Steve, Alex"
    //   "There are 0 of a max of 20 players online: "（無人時冒號後面空白）
    static const QRegularExpression re(
        R"(There are (\d+) of a max(?:imum)? of \d+ players online:\s*(.*))");
    const auto match = re.match(line);
    if (!match.hasMatch()) return;

    const int count = match.captured(1).toInt();
    const QString namesRaw = match.captured(2).trimmed();

    m_onlineTable->setRowCount(0);
    if (count == 0 || namesRaw.isEmpty()) return;

    const auto names = namesRaw.split(",", Qt::SkipEmptyParts);
    for (const QString &rawName : names) {
        const QString name = rawName.trimmed();
        if (name.isEmpty()) continue;
        const int row = m_onlineTable->rowCount();
        m_onlineTable->insertRow(row);
        m_onlineTable->setItem(row, 0, new QTableWidgetItem(name));
        // Console 的 list 指令不會回傳 UUID，留空；
        // 若需要 UUID 可另外解析 usercache.json，這裡先滿足「能選到玩家操作」的需求。
        m_onlineTable->setItem(row, 1, new QTableWidgetItem(""));
    }
}

void PlayerManagementPage::sendCmd(const QString &cmd)
{
    if (m_procMgr && m_procMgr->isRunning(m_server.rootDir))
        m_procMgr->sendCommand(m_server.rootDir, cmd);
    else
        QMessageBox::warning(this, "伺服器未執行", "請先啟動伺服器才能執行此操作。");
}

void PlayerManagementPage::setupUi()
{
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0,0,0,0);

    auto *tabs = new QTabWidget(this);

    // ===== 在線玩家 =====
    auto *onlineW = new QWidget();
    auto *ol = new QVBoxLayout(onlineW);
    ol->setContentsMargins(12,12,12,12); ol->setSpacing(8);

    auto *refreshRow = new QHBoxLayout();
    auto *note = new QLabel("玩家清單來自伺服器 Console 的 list 指令回應。");
    note->setStyleSheet("color:#9aa0a6; font-size:11px;");
    auto *refreshOnlineBtn = new QPushButton("重新整理", onlineW);
    connect(refreshOnlineBtn, &QPushButton::clicked, this, &PlayerManagementPage::onRefreshOnlinePlayers);
    refreshRow->addWidget(note, 1);
    refreshRow->addWidget(refreshOnlineBtn);
    ol->addLayout(refreshRow);

    m_onlineTable = new QTableWidget(0, 2);
    m_onlineTable->setHorizontalHeaderLabels({"玩家名稱", "UUID"});
    m_onlineTable->horizontalHeader()->setStretchLastSection(true);
    m_onlineTable->setColumnWidth(0, 160);
    m_onlineTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_onlineTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    ol->addWidget(m_onlineTable, 1);

    // 操作列
    auto *actRow = new QHBoxLayout();
    auto *kickBtn  = new QPushButton("踢出", onlineW);
    auto *banIpBtn = new QPushButton("封鎖 IP", onlineW);
    auto *opBtn    = new QPushButton("設為 OP", onlineW);
    auto *deopBtn  = new QPushButton("取消 OP", onlineW);
    banIpBtn->setStyleSheet("background:#8b0000;color:#fff;");
    connect(kickBtn,  &QPushButton::clicked, this, &PlayerManagementPage::onKick);
    connect(banIpBtn, &QPushButton::clicked, this, &PlayerManagementPage::onBanIp);
    connect(opBtn,    &QPushButton::clicked, this, &PlayerManagementPage::onOp);
    connect(deopBtn,  &QPushButton::clicked, this, &PlayerManagementPage::onDeop);
    actRow->addWidget(kickBtn); actRow->addWidget(banIpBtn);
    actRow->addWidget(opBtn);   actRow->addWidget(deopBtn);
    actRow->addStretch();
    ol->addLayout(actRow);

    // Give 欄位
    auto *giveRow = new QHBoxLayout();
    auto *giveLabel = new QLabel("給予物品：");
    m_giveItemEdit = new QLineEdit();
    m_giveItemEdit->setPlaceholderText("minecraft:diamond 64");
    auto *giveBtn = new QPushButton("給予");
    giveBtn->setObjectName("PrimaryButton");
    connect(giveBtn, &QPushButton::clicked, this, &PlayerManagementPage::onGiveItem);
    giveRow->addWidget(giveLabel);
    giveRow->addWidget(m_giveItemEdit, 1);
    giveRow->addWidget(giveBtn);
    ol->addLayout(giveRow);

    tabs->addTab(onlineW, "在線玩家");

    // ===== 白名單 =====
    auto *wlW = new QWidget();
    auto *wl  = new QVBoxLayout(wlW);
    wl->setContentsMargins(12,12,12,12); wl->setSpacing(8);

    auto *wlInput = new QHBoxLayout();
    m_whitelistInput = new QLineEdit();
    m_whitelistInput->setPlaceholderText("輸入玩家名稱");
    auto *wlAdd = new QPushButton("加入白名單");
    wlAdd->setObjectName("PrimaryButton");
    connect(wlAdd, &QPushButton::clicked, this, &PlayerManagementPage::onAddWhitelist);
    wlInput->addWidget(m_whitelistInput, 1); wlInput->addWidget(wlAdd);
    wl->addLayout(wlInput);

    m_whitelistTable = new QTableWidget(0, 1);
    m_whitelistTable->setHorizontalHeaderLabels({"玩家名稱"});
    m_whitelistTable->horizontalHeader()->setStretchLastSection(true);
    m_whitelistTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_whitelistTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    wl->addWidget(m_whitelistTable, 1);

    auto *wlBtnRow = new QHBoxLayout();
    auto *wlRemove = new QPushButton("從白名單移除");
    auto *wlSave   = new QPushButton("儲存");
    wlSave->setObjectName("PrimaryButton");
    connect(wlRemove, &QPushButton::clicked, this, &PlayerManagementPage::onRemoveWhitelist);
    connect(wlSave,   &QPushButton::clicked, this, &PlayerManagementPage::onSave);
    wlBtnRow->addWidget(wlRemove); wlBtnRow->addStretch(); wlBtnRow->addWidget(wlSave);
    wl->addLayout(wlBtnRow);

    tabs->addTab(wlW, "白名單");

    // ===== OP =====
    auto *opW = new QWidget();
    auto *opl = new QVBoxLayout(opW);
    opl->setContentsMargins(12,12,12,12); opl->setSpacing(8);

    auto *opInput = new QHBoxLayout();
    m_opInput = new QLineEdit();
    m_opInput->setPlaceholderText("輸入玩家名稱");
    auto *opAddBtn = new QPushButton("設為 OP");
    opAddBtn->setObjectName("PrimaryButton");
    connect(opAddBtn, &QPushButton::clicked, this, &PlayerManagementPage::onAddOp);
    opInput->addWidget(m_opInput, 1); opInput->addWidget(opAddBtn);
    opl->addLayout(opInput);

    m_opTable = new QTableWidget(0, 1);
    m_opTable->setHorizontalHeaderLabels({"OP 玩家"});
    m_opTable->horizontalHeader()->setStretchLastSection(true);
    m_opTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_opTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    opl->addWidget(m_opTable, 1);

    auto *opBtnRow = new QHBoxLayout();
    auto *opRemove = new QPushButton("取消 OP");
    auto *opSave   = new QPushButton("儲存");
    opSave->setObjectName("PrimaryButton");
    connect(opRemove, &QPushButton::clicked, this, &PlayerManagementPage::onRemoveOp);
    connect(opSave,   &QPushButton::clicked, this, &PlayerManagementPage::onSave);
    opBtnRow->addWidget(opRemove); opBtnRow->addStretch(); opBtnRow->addWidget(opSave);
    opl->addLayout(opBtnRow);

    tabs->addTab(opW, "OP");

    outer->addWidget(tabs);
}

void PlayerManagementPage::loadServer(const ServerInstance &server)
{
    m_server = server;
    refreshLists();
}

void PlayerManagementPage::refreshLists()
{
    // 白名單
    m_whitelistTable->setRowCount(0);
    m_whitelistCache.clear();
    QFile wlf(m_server.rootDir + "/whitelist.json");
    if (wlf.open(QIODevice::ReadOnly)) {
        for (const auto &v : QJsonDocument::fromJson(wlf.readAll()).array()) {
            const QString name = v.toObject().value("name").toString();
            m_whitelistCache << name;
            const int r = m_whitelistTable->rowCount();
            m_whitelistTable->insertRow(r);
            m_whitelistTable->setItem(r, 0, new QTableWidgetItem(name));
        }
    }

    // OP
    m_opTable->setRowCount(0);
    m_opCache.clear();
    QFile opf(m_server.rootDir + "/ops.json");
    if (opf.open(QIODevice::ReadOnly)) {
        for (const auto &v : QJsonDocument::fromJson(opf.readAll()).array()) {
            const QString name = v.toObject().value("name").toString();
            m_opCache << name;
            const int r = m_opTable->rowCount();
            m_opTable->insertRow(r);
            m_opTable->setItem(r, 0, new QTableWidgetItem(name));
        }
    }
}

QString selectedPlayer(QTableWidget *t, int col = 0)
{
    const int r = t->currentRow();
    if (r < 0 || !t->item(r, col)) return {};
    return t->item(r, col)->text();
}

void PlayerManagementPage::onKick()
{
    const QString p = selectedPlayer(m_onlineTable);
    if (p.isEmpty()) { QMessageBox::information(this,"提示","請先選擇玩家"); return; }
    sendCmd("kick " + p);
}

void PlayerManagementPage::onBanIp()
{
    const QString p = selectedPlayer(m_onlineTable);
    if (p.isEmpty()) { QMessageBox::information(this,"提示","請先選擇玩家"); return; }
    if (QMessageBox::warning(this, "封鎖 IP", QString("確定要封鎖 %1 的 IP 嗎？").arg(p),
            QMessageBox::Yes|QMessageBox::No) == QMessageBox::Yes)
        sendCmd("ban-ip " + p);
}

void PlayerManagementPage::onOp()
{
    const QString p = selectedPlayer(m_onlineTable);
    if (p.isEmpty()) { QMessageBox::information(this,"提示","請先選擇玩家"); return; }
    sendCmd("op " + p);
    QMessageBox::information(this, "已執行", "已對 " + p + " 執行 op 命令。");
}

void PlayerManagementPage::onDeop()
{
    const QString p = selectedPlayer(m_onlineTable);
    if (p.isEmpty()) { QMessageBox::information(this,"提示","請先選擇玩家"); return; }
    sendCmd("deop " + p);
    QMessageBox::information(this, "已執行", "已對 " + p + " 執行 deop 命令。");
}

void PlayerManagementPage::onGiveItem()
{
    const QString p = selectedPlayer(m_onlineTable);
    if (p.isEmpty()) { QMessageBox::information(this,"提示","請先選擇玩家"); return; }
    const QString item = m_giveItemEdit->text().trimmed();
    if (item.isEmpty()) { QMessageBox::information(this,"提示","請輸入物品名稱"); return; }
    sendCmd("give " + p + " " + item);
}

void PlayerManagementPage::onAddWhitelist()
{
    const QString name = m_whitelistInput->text().trimmed();
    if (name.isEmpty() || m_whitelistCache.contains(name)) return;
    m_whitelistCache << name;
    const int r = m_whitelistTable->rowCount();
    m_whitelistTable->insertRow(r);
    m_whitelistTable->setItem(r, 0, new QTableWidgetItem(name));
    m_whitelistInput->clear();
}

void PlayerManagementPage::onRemoveWhitelist()
{
    const int r = m_whitelistTable->currentRow();
    if (r < 0) return;
    m_whitelistCache.removeAt(r);
    m_whitelistTable->removeRow(r);
}

void PlayerManagementPage::onAddOp()
{
    const QString name = m_opInput->text().trimmed();
    if (name.isEmpty() || m_opCache.contains(name)) return;
    m_opCache << name;
    const int r = m_opTable->rowCount();
    m_opTable->insertRow(r);
    m_opTable->setItem(r, 0, new QTableWidgetItem(name));
    m_opInput->clear();
}

void PlayerManagementPage::onRemoveOp()
{
    const int r = m_opTable->currentRow();
    if (r < 0) return;
    m_opCache.removeAt(r);
    m_opTable->removeRow(r);
}

void PlayerManagementPage::onSave()
{
    // 白名單
    QJsonArray wla;
    for (const QString &n : qAsConst(m_whitelistCache)) {
        QJsonObject o; o["uuid"] = ""; o["name"] = n;
        wla.append(o);
    }
    QFile wlf(m_server.rootDir + "/whitelist.json");
    if (wlf.open(QIODevice::WriteOnly))
        wlf.write(QJsonDocument(wla).toJson());

    // OP
    QJsonArray opa;
    for (const QString &n : qAsConst(m_opCache)) {
        QJsonObject o; o["uuid"] = QString(); o["name"] = n; o["level"] = 4; o["bypassesPlayerLimit"] = false;
        opa.append(o);
    }
    QFile opf(m_server.rootDir + "/ops.json");
    if (opf.open(QIODevice::WriteOnly))
        opf.write(QJsonDocument(opa).toJson());

    QMessageBox::information(this, "已儲存", "白名單和 OP 已儲存。\n若伺服器執行中，需重啟才會套用。");
}
