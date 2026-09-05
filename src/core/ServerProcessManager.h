#pragma once
#include <QObject>
#include <QProcess>
#include <QMap>
#include <QString>
#include <QTimer>
#include <QCoreApplication>

class ServerProcessManager : public QObject
{
    Q_OBJECT
public:
    explicit ServerProcessManager(QObject *parent = nullptr);

    void start(const QString &serverId, const QString &workingDir,
               const QString &jarFileName, const QString &javaPath,
               int minMemoryMb, int maxMemoryMb);

    void stop(const QString &serverId, int gracefulTimeoutMs = 15000);
    void pause(const QString &serverId);   // 發送 stop 命令
    void resume(const QString &serverId);  // 保留相容，實際上行程已停
    void restart(const QString &serverId, int gracefulTimeoutMs = 15000);
    void sendCommand(const QString &serverId, const QString &command);

    bool isRunning(const QString &serverId) const;
    bool isPaused(const QString &serverId) const;
    qint64 processId(const QString &serverId) const; // 供效能監控查詢 Java 行程 PID，0 = 未執行
    QStringList runningServerIds() const;

    // 不依賴行程，直接讀 lock 檔（供 scanServers 使用）
    static bool isServerLocked(const QString &serverId);

signals:
    void logLine(const QString &serverId, const QString &line);
    void started(const QString &serverId);
    void stopped(const QString &serverId, int exitCode);
    void crashed(const QString &serverId, const QString &reason);
    void javaMissing(const QString &serverId);

private:
    struct RunningServer {
        QProcess *process    = nullptr;
        QString   workingDir;
        bool      stopRequested = false;
        bool      paused        = false;
        QTimer   *watchdog      = nullptr;
    };
    QMap<QString, RunningServer> m_running;
};
