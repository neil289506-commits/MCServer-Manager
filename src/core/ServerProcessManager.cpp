#include "ServerProcessManager.h"
#include <QTimer>
#include <QFile>
#include <QDir>
#include <windows.h>
#include <tlhelp32.h>

static QString lockPath(const QString &serverId) {
    return serverId + "/.server.lock";
}
static void writeLock(const QString &serverId) {
    QFile f(lockPath(serverId));
    f.open(QIODevice::WriteOnly);
    f.write(QByteArray::number((qint64)GetCurrentProcessId()));
    f.close();
}
static void removeLock(const QString &serverId) {
    QFile::remove(lockPath(serverId));
}

ServerProcessManager::ServerProcessManager(QObject *parent) : QObject(parent) {}

void ServerProcessManager::start(const QString &serverId, const QString &workingDir,
                                  const QString &jarFileName, const QString &javaPath,
                                  int minMemoryMb, int maxMemoryMb)
{
    if (m_running.contains(serverId)) return;

    auto *process = new QProcess(this);
    process->setWorkingDirectory(workingDir);
    process->setProcessChannelMode(QProcess::MergedChannels);

    const QString java = javaPath.isEmpty() ? "java" : javaPath;
    const QStringList args = {
        QString("-Xms%1M").arg(minMemoryMb),
        QString("-Xmx%1M").arg(maxMemoryMb),
        "-Dfile.encoding=UTF-8",
        "-jar", jarFileName, "nogui"
    };

    connect(process, &QProcess::readyReadStandardOutput, this, [this, serverId, process]() {
        const QByteArray raw = process->readAllStandardOutput();
        // 嘗試 UTF-8，失敗則用系統本地編碼（Windows GBK/Big5）
        QString text = QString::fromUtf8(raw);
        if (text.contains(QChar(0xFFFD))) {
            text = QString::fromLocal8Bit(raw);
        }
        for (const QString &line : text.split('\n', Qt::SkipEmptyParts))
            emit logLine(serverId, line.trimmed());
    });

    connect(process, &QProcess::started, this, [this, serverId]() {
        writeLock(serverId);
        emit started(serverId);
    });

    connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished), this,
        [this, serverId](int exitCode, QProcess::ExitStatus status) {
            removeLock(serverId);
            if (m_running.contains(serverId) && m_running[serverId].watchdog)
                m_running[serverId].watchdog->stop();
            const bool wasStop = m_running.value(serverId).stopRequested;
            m_running.remove(serverId);
            emit stopped(serverId, exitCode);
            if (status == QProcess::CrashExit && !wasStop)
                emit crashed(serverId, QStringLiteral("行程異常結束 (exit %1)").arg(exitCode));
        });

    connect(process, &QProcess::errorOccurred, this, [this, serverId](QProcess::ProcessError err) {
        removeLock(serverId);
        emit logLine(serverId, QStringLiteral("[行程錯誤] %1").arg(static_cast<int>(err)));
    });

    // Watchdog：每 5 秒確認行程還活著
    auto *watchdog = new QTimer(this);
    watchdog->setInterval(5000);
    connect(watchdog, &QTimer::timeout, this, [this, serverId, process, watchdog]() {
        if (process->state() == QProcess::NotRunning) {
            removeLock(serverId);
            emit javaMissing(serverId);
            watchdog->stop();
        }
    });
    watchdog->start();

    RunningServer rs;
    rs.process    = process;
    rs.workingDir = workingDir;
    rs.watchdog   = watchdog;
    m_running.insert(serverId, rs);

    process->start(java, args);
}

// 真正的暫停：用 SuspendThread 暫停 Java 行程的所有執行緒
void ServerProcessManager::pause(const QString &serverId)
{
    if (!m_running.contains(serverId)) return;
    auto &rs = m_running[serverId];
    if (rs.paused) return;

    const DWORD pid = static_cast<DWORD>(rs.process->processId());
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return;

    THREADENTRY32 te;
    te.dwSize = sizeof(THREADENTRY32);
    if (Thread32First(snapshot, &te)) {
        do {
            if (te.th32OwnerProcessID == pid) {
                HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                if (hThread) { SuspendThread(hThread); CloseHandle(hThread); }
            }
        } while (Thread32Next(snapshot, &te));
    }
    CloseHandle(snapshot);
    rs.paused = true;
    emit logLine(serverId, "[系統] 伺服器已暫停（SuspendThread）");
}

// 繼續：ResumeThread
void ServerProcessManager::resume(const QString &serverId)
{
    if (!m_running.contains(serverId)) return;
    auto &rs = m_running[serverId];
    if (!rs.paused) return;

    const DWORD pid = static_cast<DWORD>(rs.process->processId());
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return;

    THREADENTRY32 te;
    te.dwSize = sizeof(THREADENTRY32);
    if (Thread32First(snapshot, &te)) {
        do {
            if (te.th32OwnerProcessID == pid) {
                HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, te.th32ThreadID);
                if (hThread) { ResumeThread(hThread); CloseHandle(hThread); }
            }
        } while (Thread32Next(snapshot, &te));
    }
    CloseHandle(snapshot);
    rs.paused = false;
    emit logLine(serverId, "[系統] 伺服器已繼續執行");
}

void ServerProcessManager::stop(const QString &serverId, int gracefulTimeoutMs)
{
    if (!m_running.contains(serverId)) return;
    auto &rs = m_running[serverId];

    // 若暫停中先恢復，否則 stop 命令無法被處理
    if (rs.paused) resume(serverId);

    rs.stopRequested = true;
    rs.process->write("stop\n");

    QTimer::singleShot(gracefulTimeoutMs, this, [this, serverId]() {
        if (!m_running.contains(serverId)) return;
        emit logLine(serverId, "[警告] 逾時，強制終止");
        auto *p = m_running[serverId].process;
        p->terminate();
        if (!p->waitForFinished(3000)) p->kill();
    });
}

void ServerProcessManager::restart(const QString &serverId, int gracefulTimeoutMs)
{
    stop(serverId, gracefulTimeoutMs);
}

void ServerProcessManager::sendCommand(const QString &serverId, const QString &command)
{
    if (!m_running.contains(serverId)) return;
    auto &rs = m_running[serverId];

    // Console 允許使用者手動輸入任意命令，包括直接打 "stop"（不透過
    // 儀表板的停止按鈕）。如果此時伺服器處於「暫停」狀態（SuspendThread
    // 凍結了所有執行緒），命令寫進 stdin 緩衝區後行程完全無法處理，
    // 會卡在那裡永遠不會真正關閉 —— 鎖檔案不會被刪除、儀表板也不會更新。
    // 這裡跟 stop() 用同一套邏輯：送出任何命令前，若目前是暫停狀態就先
    // 自動恢復執行緒，確保命令真的能被處理。
    if (rs.paused) {
        emit logLine(serverId, "[系統] 偵測到伺服器暫停中，自動恢復以處理命令");
        resume(serverId);
    }

    // 使用者手動輸入的 stop 命令，效果等同於呼叫 stop()：
    // 標記 stopRequested，讓行程正常結束時不會被誤判為 crash，
    // 且行程結束後既有的 finished handler 會自動刪除 .server.lock
    // 並發出 stopped 訊號，MainWindow 收到後會刷新儀表板 —— 這段
    // 邏輯本來就有，不需要額外處理，這裡只要正確標記意圖即可。
    if (command.trimmed().compare("stop", Qt::CaseInsensitive) == 0) {
        rs.stopRequested = true;
    }

    rs.process->write(command.toUtf8() + "\n");
}

bool ServerProcessManager::isRunning(const QString &serverId) const
{
    return m_running.contains(serverId);
}

bool ServerProcessManager::isPaused(const QString &serverId) const
{
    if (!m_running.contains(serverId)) return false;
    return m_running[serverId].paused;
}

qint64 ServerProcessManager::processId(const QString &serverId) const
{
    if (!m_running.contains(serverId)) return 0;
    QProcess *p = m_running[serverId].process;
    return p ? p->processId() : 0;
}

bool ServerProcessManager::isServerLocked(const QString &serverId)
{
    return QFile::exists(lockPath(serverId));
}

QStringList ServerProcessManager::runningServerIds() const
{
    return m_running.keys();
}
