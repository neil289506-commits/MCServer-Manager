#include "SpigotBuildToolsRunner.h"
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QProcess>
#include <QDesktopServices>
#include <QUrl>
#include <QWidget>
#include <QFileDialog>
#include <QMessageBox>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

// 固定釘住 Jenkins 上的一個特定建置編號，而不是 lastSuccessfulBuild——
// 這是刻意的選擇：這個編號是有實際驗證過可以正常運作的版本，往後如果
// SpigotMC 那邊的 lastSuccessfulBuild 又壞了或行為改變，這裡不會跟著遭殃。
// 缺點是新的 Minecraft 版本如果需要更新版的 BuildTools 才支援，
// 這裡就得手動更新這個數字——目前先照需求釘死。
static const char *kBuildToolsUrl =
    "https://hub.spigotmc.org/jenkins/job/BuildTools/200/artifact/target/BuildTools.jar";

// getbukkit.org 沒有公開、可依版本組出網址的 API，這組連結是針對某個
// 特定版本的下載頁——之後要換版本得自己去 getbukkit.org 重新複製連結
// 更新這裡。這也是為什麼 Bukkit 的自動化只做到「幫你把下載頁打開」，
// 剩下的（挑對版本、按下載）留給使用者自己在頁面上完成。
static const char *kGetBukkitUrl = "https://getbukkit.org/get/qsO1otRtnFoA6vttFrsizKKYGz9WV5Mu";

SpigotBuildToolsRunner::SpigotBuildToolsRunner(QObject *parent)
    : QObject(parent), m_nam(new QNetworkAccessManager(this))
{
}

QString SpigotBuildToolsRunner::buildToolsWorkDir() const
{
    // 放在程式的 AppData 資料目錄底下，跟任何一個伺服器資料夾分開，
    // BuildTools.jar 本身、還有它編譯時產生的原始碼/Maven 快取都能在
    // 下次編譯（同版本或不同伺服器）時重複利用。
    const QString base = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return QDir(base).filePath("BuildTools");
}

void SpigotBuildToolsRunner::start(ModloaderType loader, const QString &mcVersion, const QString &javaPath)
{
    if (loader != ModloaderType::Spigot && loader != ModloaderType::Bukkit) {
        emit builderLaunchFailed("SpigotBuildToolsRunner 只支援 Spigot/Bukkit");
        return;
    }

    m_loader    = loader;
    m_mcVersion = mcVersion.trimmed();
    m_javaPath  = javaPath;

    if (loader == ModloaderType::Bukkit) {
        // Bukkit 不用編譯，直接打開瀏覽器讓使用者自己去 getbukkit.org 下載，
        // 這個連結目前對應的是一個固定版本，不同版本需要自己去網站重新找。
        emit statusMessage("正在開啟瀏覽器前往 getbukkit.org 下載頁...");
        if (!QDesktopServices::openUrl(QUrl(kGetBukkitUrl))) {
            emit builderLaunchFailed("無法開啟瀏覽器，請手動前往：" + QString(kGetBukkitUrl));
            return;
        }
        emit builderLaunched();
        return;
    }

    if (m_mcVersion.isEmpty()) {
        emit builderLaunchFailed("請先填入要編譯的 Minecraft 版本號");
        return;
    }

    QDir().mkpath(buildToolsWorkDir());
    emit statusMessage("正在下載 BuildTools.jar...");
    downloadBuildToolsJar();
}

void SpigotBuildToolsRunner::downloadBuildToolsJar()
{
    const QUrl url(kBuildToolsUrl);
    auto *reply = m_nam->get(QNetworkRequest(url));

    connect(reply, &QNetworkReply::finished, this, [this, reply]() {
        reply->deleteLater();
        const QString jarPath = QDir(buildToolsWorkDir()).filePath("BuildTools.jar");

        if (reply->error() != QNetworkReply::NoError) {
            // 下載失敗但本機已經有舊版快取時，沿用舊版繼續（BuildTools.jar
            // 版本雖然可能舊，但對已經支援的版本仍然堪用）；完全沒有時才中止。
            if (QFileInfo::exists(jarPath)) {
                emit statusMessage(QStringLiteral(
                    "下載 BuildTools.jar 失敗（%1），改用本機已快取的版本繼續。")
                    .arg(reply->errorString()));
                onBuildToolsDownloaded(true, {});
            } else {
                onBuildToolsDownloaded(false, QStringLiteral(
                    "下載 BuildTools.jar 失敗：%1").arg(reply->errorString()));
            }
            return;
        }

        QFile f(jarPath);
        if (!f.open(QIODevice::WriteOnly)) {
            onBuildToolsDownloaded(false, QStringLiteral("無法寫入 %1").arg(jarPath));
            return;
        }
        f.write(reply->readAll());
        f.close();
        onBuildToolsDownloaded(true, {});
    });
}

void SpigotBuildToolsRunner::onBuildToolsDownloaded(bool ok, const QString &errorMessage)
{
    if (!ok) {
        emit builderLaunchFailed(errorMessage);
        return;
    }
    launchBuildToolsVisibleConsole();
}

void SpigotBuildToolsRunner::launchBuildToolsVisibleConsole()
{
    const QString java = m_javaPath.isEmpty() ? "java" : m_javaPath;
    const QString jarPath = QDir(buildToolsWorkDir()).filePath("BuildTools.jar");

    // Spigot 一定會連 CraftBukkit 一起編（Spigot 疊在 CraftBukkit 上面），
    // 所以固定用 --compile SPIGOT；使用者選 Spigot 時兩個 jar 都會出現在
    // 工作目錄裡，稍後手動匯入時挑 spigot-*.jar 就好。
    const QString javaArgs = QString("-jar \"%1\" --rev %2 --compile SPIGOT")
                                  .arg(jarPath, m_mcVersion);

#ifdef Q_OS_WIN
    // 我們的主程式是 WIN32 子系統（沒有主控台），直接執行 java.exe 會讓它的
    // 輸出無處可去，使用者什麼都看不到。這裡改用 `cmd /c start` 開一個
    // 全新、看得見的主控台視窗來跑，結束後加 `& pause` 讓視窗留著，
    // 使用者才能看到最後的成功/失敗訊息，不會一閃而過。
    const QString cmdLine = QString(
        "start \"BuildTools - %1\" cmd /k \"%2 %3 & echo. & echo 建置流程結束，請確認上面有沒有錯誤，"
        "沒問題的話可以關閉這個視窗回到 MC Server Manager 匯入編譯好的 jar。\"")
        .arg(m_mcVersion, java, javaArgs);

    const bool launched = QProcess::startDetached("cmd.exe", {"/c", cmdLine}, buildToolsWorkDir());
#else
    // 非 Windows 平台沒有對應的終端機慣例可以通用，直接嘗試用系統預設
    // terminal 開一個互動 shell；不同 Linux 桌面環境的終端機程式不一致，
    // 這裡盡力而為，失敗的話至少 statusMessage 裡有完整指令可以複製手動貼上跑。
    const bool launched = QProcess::startDetached(
        "x-terminal-emulator", {"-e", QString("%1 %2").arg(java, javaArgs)}, buildToolsWorkDir());
#endif

    if (!launched) {
        emit builderLaunchFailed(QStringLiteral(
            "無法自動開啟建置視窗，請自行開啟終端機，切換到「%1」執行：\n%2 %3")
            .arg(buildToolsWorkDir(), java, javaArgs));
        return;
    }

    emit statusMessage("已開啟 BuildTools 主控台視窗，請等待編譯完成（可能需要 3~15 分鐘）。");
    emit builderLaunched();
}

void SpigotBuildToolsRunner::importBuiltJar(ModloaderType loader, const QString &mcVersion,
                                              const QString &destDir, QWidget *dialogParent)
{
    const QString startDir = (loader == ModloaderType::Spigot || loader == ModloaderType::Bukkit)
        ? buildToolsWorkDir()
        : QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);

    const QString title = (loader == ModloaderType::Bukkit)
        ? "請選擇剛才從 getbukkit.org 下載的 CraftBukkit jar"
        : "請選擇 BuildTools 編譯完成的 spigot-*.jar";

    const QString filePath = QFileDialog::getOpenFileName(
        dialogParent, title, startDir, "Jar 檔案 (*.jar)");

    if (filePath.isEmpty()) {
        emit importFailed("使用者取消了選擇檔案");
        return;
    }

    QDir().mkpath(destDir);
    const QString prefix = (loader == ModloaderType::Bukkit) ? "craftbukkit-" : "spigot-";
    const QString destJar = QDir(destDir).filePath(prefix + mcVersion + ".jar");

    QFile::remove(destJar); // QFile::copy 目的檔已存在會直接失敗，先清掉舊檔
    if (!QFile::copy(filePath, destJar)) {
        emit importFailed(QStringLiteral("複製失敗：無法把 %1 複製到 %2").arg(filePath, destJar));
        return;
    }

    emit importFinished(QFileInfo(destJar).fileName());
}
