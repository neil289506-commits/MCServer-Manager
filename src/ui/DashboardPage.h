#pragma once
#include <QWidget>
#include <QLabel>
#include <QPushButton>
#include "../core/ServerInstance.h"

class DashboardPage : public QWidget
{
    Q_OBJECT
public:
    explicit DashboardPage(QWidget *parent = nullptr);
    void showServer(const ServerInstance &server, bool isRunning, bool isPaused = false);

signals:
    void startStopToggled(const QString &serverId, bool start);
    void pauseResumeToggled(const QString &serverId, bool pause);
    void deleteServerRequested(const QString &serverId);
    void openFolderRequested(const QString &path);

private:
    QLabel      *m_nameLabel    = nullptr;
    QLabel      *m_infoLabel    = nullptr;
    QLabel      *m_pathLabel    = nullptr;
    QLabel      *m_statusLabel  = nullptr;
    QPushButton *m_startStopBtn = nullptr;
    QPushButton *m_pauseBtn     = nullptr;
    QPushButton *m_copyIpBtn    = nullptr;
    QPushButton *m_openFolderBtn= nullptr;
    QPushButton *m_deleteBtn    = nullptr;

    ServerInstance m_current;
    bool m_running = false;
    bool m_paused  = false;
};
