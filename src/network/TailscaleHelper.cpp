#include "TailscaleHelper.h"
#include <QStandardPaths>
#include <QProcess>
#include <QFileInfo>
#include <QStringList>

QString TailscaleHelper::findExecutable()
{
    // 一般情況下 Tailscale 安裝後會把 tailscale.exe 加進 PATH，先試這個，
    // 這樣如果使用者是用 winget/scoop 之類裝到別的路徑也抓得到。
    const QString fromPath = QStandardPaths::findExecutable("tailscale");
    if (!fromPath.isEmpty()) return fromPath;

#ifdef Q_OS_WIN
    // PATH 裡找不到時，退而查官方安裝程式預設會放的位置——
    // 有些人裝完之後要重開機 PATH 才會生效，這段是讓「剛裝完、
    // 還沒重開機」的情況也能被偵測到。
    const QStringList candidates = {
        "C:/Program Files/Tailscale/tailscale.exe",
        "C:/Program Files (x86)/Tailscale/tailscale.exe",
    };
    for (const QString &c : candidates)
        if (QFileInfo::exists(c)) return c;
#endif

    return QString();
}

TailscaleHelper::Result TailscaleHelper::getTailscaleIPv4(int timeoutMs)
{
    Result result;

    const QString exe = findExecutable();
    if (exe.isEmpty()) {
        result.installed = false;
        result.errorMessage = "未偵測到 Tailscale";
        return result;
    }
    result.installed = true;

    QProcess proc;
    proc.start(exe, {"ip", "-4"});
    if (!proc.waitForFinished(timeoutMs)) {
        proc.kill();
        proc.waitForFinished(200);
        result.errorMessage = "Tailscale 沒有回應（可能還在啟動中），請稍後再試一次";
        return result;
    }

    if (proc.exitCode() != 0) {
        // 最常見的原因是裝了但還沒登入/加入 tailnet——`tailscale ip`
        // 這種情況下會回傳非 0 結束碼並在 stderr 印出提示。
        const QString stderrText = QString::fromUtf8(proc.readAllStandardError()).trimmed();
        result.errorMessage = stderrText.isEmpty()
            ? "Tailscale 已安裝但目前未連線，請開啟 Tailscale 並登入後再試一次"
            : "Tailscale 已安裝但目前未連線：" + stderrText;
        return result;
    }

    const QString out = QString::fromUtf8(proc.readAllStandardOutput()).trimmed();
    const QString firstLine = out.split('\n', Qt::SkipEmptyParts).value(0).trimmed();
    if (firstLine.isEmpty()) {
        result.errorMessage = "Tailscale 已安裝但目前未連線，請開啟 Tailscale 並登入後再試一次";
        return result;
    }

    result.connected = true;
    result.ip = firstLine;
    return result;
}
