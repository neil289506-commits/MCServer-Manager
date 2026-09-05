#pragma once
#include <QString>

// 處理「zip 套 zip」這種情況的解壓器——
// 使用者有時會上傳 zip 結構有額外層級的檔案，例如：
//   1. 下載來的 modpack.zip
//   2. 使用者把它複製進另一個 zip，形成 outer.zip > modpack.zip > mods/ > ...
//   3. 甚至三層：outer.zip > middle.zip > modpack.zip > mods/ > ...
//
// 這類「嵌套」壓縮檔有時候很難自動判斷真正的內容在哪一層。
// 本類的做法是：自動遞迴解壓，同時尋找「目標標記檔案」
// （pack.mcmeta for 資源包/資料包，level.dat for 世界），
// 一旦找到就停止，不再解壓。超過 3 層（預防無窮迴圈） 就放棄並回報「損毀」。
class NestedZipExtractor
{
public:
    enum class TargetType {
        ResourcePack,  // 尋找 pack.mcmeta
        Datapack,      // 尋找 pack.mcmeta（同資源包）
        World,         // 尋找 level.dat
    };

    // 從 zipPath 開始，逐層解壓到暫存資料夾，直到找到目標標記檔案。
    // 成功時回傳最終內容資料夾的路徑；失敗時回傳空字串並透過 errorOut 說明原因。
    // 暫存檔案會留在系統 temp 資料夾，使用者可以手動清理。
    static QString extractUntilFound(const QString &zipPath, TargetType target,
                                      QString *errorOut = nullptr);

    // 檢查某個資料夾是否包含目標檔案
    static bool hasTargetFile(const QString &folderPath, TargetType target);

private:
    static QString targetFileName(TargetType target);
    static QString tryExtractZip(const QString &zipPath, const QString &tempDir,
                                  QString *errorOut);
};
