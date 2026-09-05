#include "ConsolePanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>

ConsolePanel::ConsolePanel(QWidget *parent) : QWidget(parent)
{
    setObjectName("ConsolePanel");
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    m_log = new QPlainTextEdit(this);
    m_log->setObjectName("ConsoleLog");
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(5000);
    layout->addWidget(m_log, 1);

    // 底部指令列
    auto *cmdBar = new QWidget(this);
    cmdBar->setStyleSheet("background:#17181a; border-top:1px solid #2c2f33;");
    auto *cmdLayout = new QHBoxLayout(cmdBar);
    cmdLayout->setContentsMargins(8, 6, 8, 6);
    cmdLayout->setSpacing(6);

    m_input = new QLineEdit(cmdBar);
    m_input->setObjectName("ConsoleInput");
    m_input->setPlaceholderText("輸入伺服器指令後按 Enter 或點「發送」（例如：say hello / whitelist add xxx）");
    m_input->setStyleSheet("border:1px solid #3a3d42; border-radius:6px; padding:6px 10px;");

    m_send = new QPushButton("發送", cmdBar);
    m_send->setObjectName("PrimaryButton");
    m_send->setFixedWidth(64);

    auto sendCmd = [this]() {
        const QString cmd = m_input->text().trimmed();
        if (cmd.isEmpty()) return;
        emit commandEntered(cmd);
        m_log->appendPlainText("> " + cmd);
        m_input->clear();
    };
    connect(m_input, &QLineEdit::returnPressed, this, sendCmd);
    connect(m_send,  &QPushButton::clicked,     this, sendCmd);

    cmdLayout->addWidget(m_input, 1);
    cmdLayout->addWidget(m_send);
    layout->addWidget(cmdBar);
}

void ConsolePanel::appendLine(const QString &serverId, const QString &line)
{
    const QString trimmed = line.trimmed();
    if (trimmed.isEmpty()) return;
    m_serverLogs[serverId].append(trimmed);
    while (m_serverLogs[serverId].size() > 5000) {
        m_serverLogs[serverId].removeFirst();
    }
    if (serverId != m_activeServerId) {
        return;
    }
    m_log->appendPlainText(trimmed);
}

void ConsolePanel::clear()
{
    clearServer(m_activeServerId);
}

void ConsolePanel::clearServer(const QString &serverId)
{
    if (serverId.isEmpty()) return;
    m_serverLogs.remove(serverId);
    if (serverId == m_activeServerId) {
        m_log->clear();
    }
}

void ConsolePanel::setActiveServer(const QString &serverId)
{
    if (m_activeServerId == serverId) return;
    m_activeServerId = serverId;
    renderActiveServerLog();
}

void ConsolePanel::renderActiveServerLog()
{
    m_log->clear();
    if (m_activeServerId.isEmpty()) return;
    const QStringList lines = m_serverLogs.value(m_activeServerId);
    for (const QString &line : lines) {
        m_log->appendPlainText(line);
    }
}
