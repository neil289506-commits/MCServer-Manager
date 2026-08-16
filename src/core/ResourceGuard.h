#pragma once
#include <QString>
#include <QStringList>

// 開機時檢查程式運作所需的外部資源檔案是否齊全且未被竄改：
//   - <程式目錄>/DisableRevoke.exe               （只檢查存在性）
//   - <程式目錄>/fonts/msjh.ttf                   （只檢查存在性且非空）
//   - <程式目錄>/RSA/openssl.exe                  （檢查存在性 + SHA-256）
//   - <程式目錄>/RSA/libssl-4-x64.dll             （檢查存在性 + SHA-256）
//   - <程式目錄>/RSA/libcrypto-4-x64.dll          （檢查存在性 + SHA-256）
// RSA\ 底下這三個檔案額外做雜湊比對，是因為它們負責 CurseForge API Key
// 的加解密，如果被替換成惡意版本，後果比字型/工具缺失嚴重得多。
//
// 「程式目錄」指 MCServerManager.exe 所在資料夾，用
// QCoreApplication::applicationDirPath() 取得，不依賴當前工作目錄。
class ResourceGuard
{
public:
    struct CheckResult {
        bool ok = true;
        QStringList missingFiles;    // 完全找不到的檔案
        QStringList tamperedFiles;   // 存在但雜湊不符（可能被竄改）的檔案
    };

    static CheckResult check();
    static void showCorruptedErrorAndExit(const CheckResult &result);

private:
    static QString sha256OfFile(const QString &path);
};
