#include "DashboardPage.h"
#include "EulaDialog.h"
#include "../network/TailscaleHelper.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QStyle>
#include <QGuiApplication>
#include <QClipboard>
#include <QNetworkInterface>
#include <QMessageBox>
#include <QDesktopServices>
#include <QUrl>

DashboardPage::DashboardPage(QWidget *parent) : QWidget(parent)
{
    setObjectName("DashboardPage");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(24, 24, 24, 24);
    layout->setSpacing(12);

    m_nameLabel = new QLabel("尚未選擇伺服器", this);
    m_nameLabel->setObjectName("DashboardTitle");
    layout->addWidget(m_nameLabel);

    m_infoLabel = new QLabel(this);
    m_infoLabel->setObjectName("DashboardInfo");
    layout->addWidget(m_infoLabel);

    m_pathLabel = new QLabel(this);
    m_pathLabel->setObjectName("PathPreview");
    m_pathLabel->setWordWrap(true);
    layout->addWidget(m_pathLabel);

    m_statusLabel = new QLabel(this);
    m_statusLabel->setObjectName("StatusBadge");
    layout->addWidget(m_statusLabel);

    // 主按鈕列
    auto *btnRow = new QHBoxLayout();

    m_startStopBtn = new QPushButton("啟動伺服器", this);
    m_startStopBtn->setObjectName("PrimaryButton");
    connect(m_startStopBtn, &QPushButton::clicked, this, [this]() {
        if (!m_running) {
            if (!EulaDialog::isEulaAccepted(m_current.rootDir)) {
                EulaDialog dlg(m_current.rootDir, this);
                if (dlg.exec() != QDialog::Accepted) return;
            }
        }
        emit startStopToggled(m_current.rootDir, !m_running);
    });

    m_pauseBtn = new QPushButton("暫停", this);
    m_pauseBtn->setEnabled(false);
    connect(m_pauseBtn, &QPushButton::clicked, this, [this]() {
        emit pauseResumeToggled(m_current.rootDir, !m_paused);
    });

    m_copyIpBtn = new QPushButton("複製 IP", this);
    connect(m_copyIpBtn, &QPushButton::clicked, this, [this]() {
        // 區域網路 IP 當保底方案——不管 Tailscale 有沒有裝、有沒有連線，
        // 這組都算得出來，確保按鈕永遠有東西可以複製，不會什麼都沒做。
        QString localIp = "127.0.0.1";
        for (const auto &addr : QNetworkInterface::allAddresses())
            if (addr.protocol() == QAbstractSocket::IPv4Protocol && !addr.isLoopback())
                { localIp = addr.toString(); break; }
        const QString localFull = localIp + ":" + QString::number(m_current.port);

        const TailscaleHelper::Result ts = TailscaleHelper::getTailscaleIPv4();

        if (ts.connected) {
            // 最理想的情況：Tailscale 已安裝且連線中，直接給對方這組位址，
            // 只要對方也在同一個 tailnet 裡就能連，完全不用碰路由器設定。
            const QString full = ts.ip + ":" + QString::number(m_current.port);
            QGuiApplication::clipboard()->setText(full);
            QMessageBox::information(this, "已複製 Tailscale IP",
                "已複製：" + full + "\n\n對方只要也加入你的 Tailscale 網路就能直接連線，不需要另外設定連接埠轉發。");
            return;
        }

        if (ts.installed) {
            // 裝了但沒連線（例如還沒登入）：先給區網 IP 保底，順便提醒
            // 使用者把 Tailscale 接上，下次點才能直接拿到可跨網路使用的位址。
            QGuiApplication::clipboard()->setText(localFull);
            QMessageBox::information(this, "已複製區域網路 IP",
                "已複製：" + localFull + "\n\n偵測到 Tailscale 已安裝但目前未連線："
                + ts.errorMessage + "\n請開啟 Tailscale 並登入後再試一次，即可改用不用轉接連接埠的 Tailscale IP。");
            return;
        }

        // 完全沒裝：一樣先給區網 IP 保底，並建議安裝 Tailscale——
        // 用 Yes/No 對話框讓使用者可以直接點開下載頁，不用自己找網址。
        QGuiApplication::clipboard()->setText(localFull);
        const auto choice = QMessageBox::question(this, "建議安裝 Tailscale",
            "已複製區域網路 IP：" + localFull + "\n\n"
            "這組 IP 只能在同一個區域網路（同一個 Wi-Fi/路由器）內連線；"
            "如果朋友在外部網路，需要自行設定路由器的連接埠轉發（Port Forwarding），設定較麻煩且有安全疑慮。\n\n"
            "建議安裝 Tailscale：裝好登入後，複製 IP 會自動改用 Tailscale 位址，"
            "對方只要也加入同一個網路就能直接連線，不用碰路由器。\n\n"
            "要現在前往下載頁嗎？",
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (choice == QMessageBox::Yes)
            QDesktopServices::openUrl(QUrl("https://tailscale.com/download"));
    });

    m_openFolderBtn = new QPushButton("📁 開啟資料夾", this);
    connect(m_openFolderBtn, &QPushButton::clicked, this, [this]() {
        if (!m_current.rootDir.isEmpty())
            QDesktopServices::openUrl(QUrl::fromLocalFile(m_current.rootDir));
    });

    btnRow->addWidget(m_startStopBtn);
    btnRow->addWidget(m_pauseBtn);
    btnRow->addWidget(m_copyIpBtn);
    btnRow->addWidget(m_openFolderBtn);
    btnRow->addStretch();

    // 刪除按鈕放最右側
    m_deleteBtn = new QPushButton("刪除伺服器", this);
    m_deleteBtn->setStyleSheet(
        "QPushButton{background:#8b0000;color:#fff;border-radius:8px;padding:8px 16px;}"
        "QPushButton:hover{background:#a00000;}");
    connect(m_deleteBtn, &QPushButton::clicked, this, [this]() {
        if (m_current.rootDir.isEmpty()) return;
        if (m_running) {
            QMessageBox::warning(this, "無法刪除", "請先停止伺服器再刪除。");
            return;
        }
        for (int i = 1; i <= 3; ++i) {
            const QString msg = i == 1
                ? QString("確定要刪除伺服器「%1」嗎？\n此操作會永久刪除所有資料，無法復原！").arg(m_current.name)
                : QString("第 %1 次確認：真的確定要刪除「%2」嗎？").arg(i).arg(m_current.name);
            if (QMessageBox::warning(this, QString("刪除確認（%1/3）").arg(i),
                    msg, QMessageBox::Yes | QMessageBox::No) != QMessageBox::Yes)
                return;
        }
        emit deleteServerRequested(m_current.rootDir);
    });
    btnRow->addWidget(m_deleteBtn);
    layout->addLayout(btnRow);
    layout->addStretch();
}

void DashboardPage::showServer(const ServerInstance &server, bool isRunning, bool isPaused)
{
    m_current  = server;
    m_running  = isRunning;
    m_paused   = isPaused;

    m_nameLabel->setText(server.name);
    m_infoLabel->setText(
        QString("%1  %2  載入器：%3")
        .arg(modloaderName(server.loaderType),
             server.gameVersion,
             server.loaderVersion.isEmpty() ? "N/A" : server.loaderVersion));
    m_pathLabel->setText("路徑：" + server.rootDir);

    QString status;
    if      (!isRunning) status = "○ 已停止";
    else if (isPaused)   status = "⏸ 已暫停";
    else                 status = "● 執行中";
    m_statusLabel->setText(status);

    m_startStopBtn->setText(isRunning ? "停止伺服器" : "啟動伺服器");
    m_pauseBtn->setEnabled(isRunning);
    m_pauseBtn->setText(isPaused ? "繼續" : "暫停");
    m_openFolderBtn->setEnabled(!server.rootDir.isEmpty());
}
