#pragma once
#include <QString>
#include <QStringList>
#include <QMap>

// 從 mc_jar_inspector (Rust) 的 detect.rs 完整移植而來。
// 偵測策略維持原邏輯的優先順序（以內容為主、檔名為輔）：
//   1. install.properties          -> Fabric/Quilt 備援訊號（實務上真正的
//                                      fabric-server-launch.jar 不含此檔，
//                                      保留給第三方打包工具的情況）
//   2. version.json                -> Vanilla / 多數現代伺服器 jar 的 id 欄位
//   3. patch.properties（僅存在性）-> Paperclip (Paper/Purpur) 的訊號
//   4. install_profile.json        -> Forge/NeoForge 安裝器 jar
//   5. META-INF/MANIFEST.MF        -> Main-Class + Class-Path（Fabric/Quilt/
//                                      Forge/NeoForge 的正確版本來源）
//   6. 內含 class 路徑前綴         -> 最後手段（Spigot/Bukkit/Paper/Vanilla）
//   7. 檔名樣式                    -> 補齊路徑/內容都拿不到的欄位
//
// 重要限制（沿用原始 README 的說明）：
// 1.17+ 的 Forge/NeoForge 安裝完成後不會產生單一 fat server jar
// （而是 run.bat/run.sh + libraries/ 資料夾），此時應指向「安裝器 jar」
// （forge-<mc>-<ver>-installer.jar），該檔仍含 install_profile.json。
struct DetectionResult {
    QString loaderType;      // "Vanilla" / "Fabric" / "Forge" / ... 空字串代表無法判斷
    QString loaderVersion;
    QString gameVersion;
    QStringList notes;       // 每個欄位的判斷依據（來源檔案/欄位），供 UI 顯示除錯用

    bool isValid() const { return !loaderType.isEmpty(); }
};

class JarDetector
{
public:
    // 對指定 jar/zip 檔案執行完整偵測（內容優先，檔名補齊）。
    // 若檔案無法以 zip 格式開啟，回傳的 DetectionResult 為空且 notes 會說明原因。
    static DetectionResult analyze(const QString &jarFilePath);

    // 僅用檔名樣式補齊欄位（可單獨呼叫，供已經有內容分析結果但想再補檔名線索的情境）
    static void analyzeFromFilename(const QString &fileName, DetectionResult &result);

private:
    enum class Field { LoaderType, LoaderVersion, GameVersion };
    static void setIfEmpty(DetectionResult &r, Field f, const QString &value, const QString &source);

    static QMap<QString, QString> parseProperties(const QString &text);
    static QMap<QString, QString> parseManifest(const QString &text);
    static QString findLibVersion(const QString &classPath, const QString &marker);
    static QString regexField(const QString &text, const QString &key);
    static QString readZipEntry(const QString &jarPath, const QString &entryName, bool *found);
    static QStringList listZipEntries(const QString &jarPath);
};
