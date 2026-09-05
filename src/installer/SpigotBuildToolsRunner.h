#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QString>
#include "../ModloaderInfo.h"

class QWidget;

// Spigot/Bukkit 沒有像 Paper/Purpur 那樣「官方直接提供編譯好的 jar」可以
// 靜靜下載——Mojang 授權條款不准 SpigotMC 把反混淆、編譯完成的產物直接
// 公開發布，只能提供 BuildTools.jar 讓使用者在自己電腦上現場編譯。
//
// 這版刻意做得很「笨」，不去猜 BuildTools 編譯到哪、也不去掃工作目錄
// 找輸出檔名——那套自動化在舊版本試過，但 BuildTools 的輸出檔名、
// 編譯所需時間、中途需不需要使用者互動，都因版本而異，自動判斷完成
// 時機容易誤判。改成「透明」的流程：
//   1. 下載建置器（Spigot 用官方 BuildTools.jar；Bukkit 直接給
//      getbukkit.org 的預編譯 jar 連結，本來就不需要自己編）
//   2. 用一個「看得見」的主控台視窗把建置器打開，使用者可以自己看著
//      它跑、輸入它可能會問的任何東西
//   3. 使用者確認建置/下載完成後，程式跳出檔案選擇視窗，讓使用者自己
//      指出「哪個 jar 是剛剛弄好的」，程式負責把它複製到正確的伺服器
//      資料夾並用正規化的檔名存好
//
// 前置需求（不在這個類別的責任範圍內，只能在 UI 端提醒使用者）：
//   - Spigot：系統要有 git，且 JDK 版本要跟目標 Minecraft 版本相容
//     （1.17+ 需要 JDK17+，1.8~1.16 用 JDK8）
//   - Bukkit：只是單純下載一個 jar，沒有額外需求
class SpigotBuildToolsRunner : public QObject
{
    Q_OBJECT
public:
    explicit SpigotBuildToolsRunner(QObject *parent = nullptr);

    // loader 只接受 ModloaderType::Spigot 或 ModloaderType::Bukkit。
    // Spigot：下載 BuildTools.jar 並用可見主控台視窗執行
    //         `java -jar BuildTools.jar --rev <mcVersion> --compile SPIGOT`。
    // Bukkit：直接用系統瀏覽器開啟 getbukkit.org 的下載頁，不需要 java/git，
    //         使用者下載完之後一樣走「手動選檔匯入」那一步。
    void start(ModloaderType loader, const QString &mcVersion, const QString &javaPath);

    // 使用者確認「建置器那邊的工作做完了」（不管是 BuildTools 編完、
    // 還是瀏覽器下載完 getbukkit.org 的 jar），呼叫這個跳出檔案選擇
    // 視窗，把使用者指定的 jar 複製到 destDir 並正規化檔名。
    void importBuiltJar(ModloaderType loader, const QString &mcVersion,
                         const QString &destDir, QWidget *dialogParent);

signals:
    void statusMessage(const QString &msg);
    void builderLaunchFailed(const QString &errorMessage);
    // 建置器視窗已經開啟（BuildTools 主控台視窗跳出來 / 瀏覽器分頁開啟），
    // UI 端收到這個訊號後應該提示使用者「弄完之後回來按『我已完成建置』」。
    void builderLaunched();
    void importFinished(const QString &jarFileName);
    void importFailed(const QString &errorMessage);

private slots:
    void onBuildToolsDownloaded(bool ok, const QString &errorMessage);

private:
    QString buildToolsWorkDir() const;
    void downloadBuildToolsJar();
    void launchBuildToolsVisibleConsole();

    QNetworkAccessManager *m_nam;

    ModloaderType m_loader = ModloaderType::Spigot;
    QString m_mcVersion;
    QString m_javaPath;
};
