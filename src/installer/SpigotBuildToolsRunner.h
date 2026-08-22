#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QProcess>
#include <QString>
#include "../ModloaderInfo.h"

// Spigot/Bukkit 沒有像 Paper/Purpur 那樣「官方直接提供編譯好的 jar」可以
// 下載——這是 Mojang 授權條款的限制：CraftBukkit/Spigot 的原始碼混合了
// Mojang 的對照表（mappings），SpigotMC 不能把反混淆後的編譯產物直接
// 公開發布，只能提供 BuildTools.jar，讓每個使用者在「自己的電腦上」
// 現場下載 Mojang mappings＋原始碼並編譯出一份只屬於自己的 jar。
//
// 所以這個類別做的事情跟 PaperPurpurDownloader 完全不同層次：
//   1. 下載（或更新）BuildTools.jar
//      https://hub.spigotmc.org/jenkins/job/BuildTools/lastSuccessfulBuild/artifact/target/BuildTools.jar
//      官方建議每次都抓最新版，因為新的 MC 版本支援是靠更新 BuildTools
//      本身加進去的，不像一般下載器裝置版本後就不會變。
//   2. 用 QProcess 執行：
//      java -Xmx2G -jar BuildTools.jar --rev <mcVersion> --compile <SPIGOT|CRAFTBUKKIT>
//   3. BuildTools 自己會去抓 Mojang mappings、CraftBukkit/Spigot 原始碼、
//      跑 Maven 編譯，全程只能看 stdout 判斷進度，沒有結構化的百分比可讀，
//      過程視版本、網路、機器效能可能要 3~15 分鐘。
//   4. 編譯完成後，把 BuildTools 工作目錄底下產生的
//      spigot-<mcVersion>.jar / craftbukkit-<mcVersion>.jar
//      搬到目標伺服器資料夾。
//
// 前置需求（不在這個類別的責任範圍內，只能在 UI 端提醒使用者）：
//   - 系統要有 git，且能連上 GitHub / Mojang 的下載節點
//   - JDK 版本要跟目標 Minecraft 版本相容
//     （1.17+ 需要 JDK17+，1.8~1.16 用 JDK8，官方 BuildTools 文件有完整對照表）
//   - 磁碟至少需要數百 MB 空間（原始碼 + Maven 依賴快取）
class SpigotBuildToolsRunner : public QObject
{
    Q_OBJECT
public:
    explicit SpigotBuildToolsRunner(QObject *parent = nullptr);

    // loader 只接受 ModloaderType::Spigot 或 ModloaderType::Bukkit，
    // 其他值會直接透過 buildFinished(false, ...) 回報錯誤。
    // javaPath 空字串代表使用系統 PATH 裡的 java。
    void build(ModloaderType loader, const QString &mcVersion,
               const QString &destDir, const QString &javaPath);

    // 使用者中途按下取消：終止 BuildTools 行程。編譯到一半的暫存檔
    // 刻意不清除——BuildTools 本身有斷點續傳/快取機制，下次重新編譯
    // 同版本會利用這些殘留檔案加速，比每次都砍掉重練划算。
    void cancel();

signals:
    void progressMessage(const QString &msg);
    // BuildTools 沒有結構化進度可讀，這裡永遠回傳 -1（不確定進度），
    // 保留這個訊號純粹是為了跟 PaperPurpurDownloader 介面一致，
    // CreateServerWizard 可以共用同一段「不確定進度條」處理邏輯。
    void progressPercent(int percent);
    void buildFinished(bool success, const QString &jarFileName, const QString &errorMessage);

private slots:
    void onBuildToolsJarReady(bool ok, const QString &errorMessage);
    void onProcessOutput();
    void onProcessFinished(int exitCode, QProcess::ExitStatus status);

private:
    QString buildToolsWorkDir() const;
    void downloadBuildToolsJar();
    void startBuildToolsProcess();
    void hideProcessWindow(QProcess *p); // 跟 InstallerWorker::hideProcessWindow 相同做法

    QNetworkAccessManager *m_nam;
    QProcess              *m_process = nullptr;

    ModloaderType m_loader = ModloaderType::Spigot;
    QString m_mcVersion;
    QString m_destDir;
    QString m_javaPath;
};
