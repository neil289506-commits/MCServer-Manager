#pragma once
#include <QString>
#include <QStringList>

// 開機時檢查程式運作所需的外部資源檔案是否齊全：
//   - <程式目錄>/DisableRevoke.exe
//   - <程式目錄>/fonts/msjh.ttf
// 「程式目錄」指 MCServerManager.exe 所在資料夾（執行期實際工作目錄），
// 用 QCoreApplication::applicationDirPath() 取得，不依賴當前工作目錄
// （工作目錄可能被使用者從別的地方啟動而改變，applicationDirPath 才是
// exe 實際所在位置，兩者不一定相同）。
class ResourceGuard
{
public:
    struct CheckResult {
        bool ok = true;
        QStringList missingFiles; // 缺少的檔案，顯示完整路徑
    };

    // 執行檢查，回傳結果
    static CheckResult check();

    // 顯示「程式損毀」錯誤對話框並直接結束程式（exit code 1）。
    // 呼叫這個之前必須已經有 QApplication 實例存在。
    static void showCorruptedErrorAndExit(const CheckResult &result);
};
