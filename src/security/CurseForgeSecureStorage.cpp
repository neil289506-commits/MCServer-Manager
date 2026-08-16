#include "CurseForgeSecureStorage.h"
#include "RsaCrypto.h"
#include "RegistryKeyStore.h"
#include "KeyPathGenerator.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QSettings>

namespace {
QString g_lastError;

// 快取的金鑰內容，避免每次加解密都重新讀檔（金鑰在程式生命週期內不會變）。
QString g_privateKeyPem;
QString g_publicKeyPem;
bool g_keysLoaded = false;
}

void CurseForgeSecureStorage::setLastError(const QString &msg) { g_lastError = msg; }
QString CurseForgeSecureStorage::lastError() { return g_lastError; }

QString CurseForgeSecureStorage::iniFilePath()
{
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(appData);
    return QDir(appData).filePath("CurseforgeAPI.inf");
}

static bool readFileText(const QString &path, QString &out)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) return false;
    QTextStream in(&f);
    in.setEncoding(QStringConverter::Utf8);
    out = in.readAll();
    return true;
}

static bool writeFileText(const QString &path, const QString &content)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    out << content;
    return true;
}

bool CurseForgeSecureStorage::ensureKeyPairExists()
{
    if (g_keysLoaded) return true; // 這次程式執行期間已經確認過，不重複做

    QString privPath, pubPath;
    if (RegistryKeyStore::tryLoadKeyPaths(privPath, pubPath)) {
        // 登錄檔裡有記錄，嘗試讀取金鑰檔內容
        if (readFileText(privPath, g_privateKeyPem) && readFileText(pubPath, g_publicKeyPem)
            && !g_privateKeyPem.isEmpty() && !g_publicKeyPem.isEmpty()) {
            g_keysLoaded = true;
            return true;
        }
        // 登錄檔有記錄但實際檔案不見了或內容空白（可能被使用者手動清過快取），
        // 視為需要重新產生一組新的。
        setLastError("登錄檔記錄的金鑰檔案遺失，將重新產生新的金鑰對"
                      "（注意：先前用舊金鑰加密存起來的 API Key 將無法解密，需要重新輸入）");
    }

    // 首次啟動或金鑰檔遺失：產生新的一組
    if (!RsaCrypto::generateKeyPair(g_privateKeyPem, g_publicKeyPem)) {
        setLastError("產生 RSA 金鑰對失敗：" + RsaCrypto::lastError());
        return false;
    }

    QString newPrivPath, newPubPath;
    KeyPathGenerator::generatePaths(newPrivPath, newPubPath);

    if (!writeFileText(newPrivPath, g_privateKeyPem) || !writeFileText(newPubPath, g_publicKeyPem)) {
        setLastError("寫入金鑰檔案失敗，路徑：" + newPrivPath);
        return false;
    }

    if (!RegistryKeyStore::saveKeyPaths(newPrivPath, newPubPath)) {
        setLastError("寫入登錄檔記錄失敗");
        return false;
    }

    g_keysLoaded = true;
    return true;
}

bool CurseForgeSecureStorage::saveApiKey(const QString &apiKey)
{
    if (!ensureKeyPairExists()) return false;

    if (apiKey.trimmed().isEmpty()) {
        // 空字串視為「清除」，直接呼叫 clearApiKey 邏輯（寫入空檔案）
        return clearApiKey();
    }

    const QString cipherText = RsaCrypto::encryptWithPublicKey(g_publicKeyPem, apiKey.trimmed());
    if (cipherText.isEmpty()) {
        setLastError("加密失敗：" + RsaCrypto::lastError());
        return false;
    }

    QSettings ini(iniFilePath(), QSettings::IniFormat);
    ini.setValue("data", cipherText);
    ini.sync();
    return ini.status() == QSettings::NoError;
}

QString CurseForgeSecureStorage::loadApiKey()
{
    if (!ensureKeyPairExists()) return {};

    QSettings ini(iniFilePath(), QSettings::IniFormat);
    const QString cipherText = ini.value("data").toString();
    if (cipherText.isEmpty()) return {}; // 尚未設定過，不算錯誤

    const QString plain = RsaCrypto::decryptWithPrivateKey(g_privateKeyPem, cipherText);
    if (plain.isEmpty()) {
        setLastError("解密失敗：" + RsaCrypto::lastError());
    }
    return plain;
}

bool CurseForgeSecureStorage::clearApiKey()
{
    QSettings ini(iniFilePath(), QSettings::IniFormat);
    ini.remove("data");
    ini.sync();
    return ini.status() == QSettings::NoError;
}
