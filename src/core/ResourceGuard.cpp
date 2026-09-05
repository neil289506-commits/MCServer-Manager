#include "ResourceGuard.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QCryptographicHash>

// 你提供的正式檔案指紋（openssl sha-256 算出來的），寫死在程式碼裡：
// 如果攻擊者連程式本體都能竄改，放外部設定檔一樣會被一起換掉，
// 寫死至少確保「除非重新編譯主程式」，這個檢查不會被繞過。
namespace {
    constexpr const char* kHashOpenSslExe = "90cbf36b8ffb83068793a6dc5bb93842061368837fcdb30b2686bfe13569e555";
    constexpr const char* kHashLibSsl     = "dc1badd14417f670cd841979732b51553a47c26f35132126efc146be70cd5a03";
    constexpr const char* kHashLibCrypto  = "2293979c545c2e798e141e2c13f1107687a15c590fa428976ea11a38f462c720";
}

QString ResourceGuard::sha256OfFile(const QString &path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return {};
    QCryptographicHash hash(QCryptographicHash::Sha256);
    if (!hash.addData(&f)) return {};
    return QString::fromLatin1(hash.result().toHex());
}

ResourceGuard::CheckResult ResourceGuard::check()
{
    CheckResult result;
    const QString appDir = QCoreApplication::applicationDirPath();

    struct PresenceOnlyFile { QString relativePath; bool mustBeNonEmpty; };
    const QList<PresenceOnlyFile> presenceOnly = {
        { "DisableRevoke.exe", false },
        { "fonts/NotoSansTC-Regular.ttf", true  },
    };
    for (const auto &req : presenceOnly) {
        const QString fullPath = QDir(appDir).filePath(req.relativePath);
        const QFileInfo fi(fullPath);
        const bool exists     = fi.exists() && fi.isFile();
        const bool nonEmptyOk = !req.mustBeNonEmpty || fi.size() > 0;
        if (!exists || !nonEmptyOk) {
            result.ok = false;
            result.missingFiles << fullPath;
        }
    }

    struct HashCheckedFile { QString relativePath; QString expectedSha256; };
    const QList<HashCheckedFile> hashChecked = {
        { "RSA/openssl.exe",         kHashOpenSslExe },
        { "RSA/libssl-4-x64.dll",    kHashLibSsl },
        { "RSA/libcrypto-4-x64.dll", kHashLibCrypto },
    };
    for (const auto &req : hashChecked) {
        const QString fullPath = QDir(appDir).filePath(req.relativePath);
        const QFileInfo fi(fullPath);
        if (!fi.exists() || !fi.isFile()) {
            result.ok = false;
            result.missingFiles << fullPath;
            continue;
        }
        const QString actualHash = sha256OfFile(fullPath);
        if (actualHash.compare(req.expectedSha256, Qt::CaseInsensitive) != 0) {
            result.ok = false;
            result.tamperedFiles << fullPath;
        }
    }

    return result;
}

void ResourceGuard::showCorruptedErrorAndExit(const CheckResult &result)
{
    QString detail;
    if (!result.missingFiles.isEmpty()) {
        detail += "缺少以下必要檔案：\n\n";
        for (const QString &path : result.missingFiles) detail += "• " + path + "\n";
        detail += "\n";
    }
    if (!result.tamperedFiles.isEmpty()) {
        detail += "以下檔案的內容與預期不符（可能已被竄改或損毀）：\n\n";
        for (const QString &path : result.tamperedFiles) detail += "• " + path + "\n";
        detail += "\n";
    }
    detail += "請重新下載完整安裝包，或聯繫開發者取得正確的檔案。";

    QMessageBox::critical(nullptr, "程式損毀",
        "MC Server Manager 偵測到必要檔案缺失或已被竄改，程式無法正常執行。\n\n" + detail);
    std::exit(1);
}
