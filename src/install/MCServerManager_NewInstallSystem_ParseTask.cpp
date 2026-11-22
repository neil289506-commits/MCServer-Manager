#include "MCServerManager_NewInstallSystem_ParseTask.h"
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QDebug>
#include <stdexcept>
#include <quazip.h>
#include <quazipfile.h>

// ============================================================================
// 內部輔助函式 - 列舉 ZIP 內的檔案名稱
// ============================================================================

namespace {

/// 列出 ZIP 內所有檔案名稱（QuaZip 沒有 getFileList()/getFileNameList()，
/// 需自行以 goToFirstFile()/goToNextFile() 迭代）
QStringList listZipFileNames(QuaZip& zip)
{
    QStringList names;

    if (!zip.goToFirstFile()) {
        return names;
    }

    do {
        names.append(zip.getCurrentFileName());
    } while (zip.goToNextFile());

    return names;
}

/// 讀取 ZIP 內指定檔案的內容
bool readZipEntry(QuaZip& zip, const QString& entryName, QByteArray* outContent)
{
    if (!zip.setCurrentFile(entryName)) {
        return false;
    }

    QuaZipFile file(&zip);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    *outContent = file.readAll();
    file.close();
    return true;
}

}  // namespace

// ============================================================================
// ModUtils 命名空間實裝
// ============================================================================

namespace ModUtils {

/**
 * 讀取 Fabric 模組元數據
 * 格式：fabric.mod.json
 */
ModDetails ReadFabricModInfo(const QByteArray& contents) {
    ModDetails details;
    details.source = "Fabric";
    details.loaders = "Fabric";

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(contents, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        throw std::runtime_error("無效的 fabric.mod.json 格式");
    }

    QJsonObject obj = doc.object();

    // 基本信息
    details.modId = obj.value("id").toString();
    details.name = obj.value("name").toString();
    details.version = obj.value("version").toString();
    details.description = obj.value("description").toString();
    details.icon_file = obj.value("icon").toString();

    // 作者列表
    for (const auto& author : obj.value("authors").toArray()) {
        if (author.isObject()) {
            details.authors.append(author.toObject().value("name").toString());
        } else {
            details.authors.append(author.toString());
        }
    }

    // 連結
    QJsonObject contact = obj.value("contact").toObject();
    details.homepage = contact.value("homepage").toString();
    details.issueTracker = contact.value("issues").toString();
    details.sources = contact.value("sources").toString();

    // 環境（side）：Fabric 用 "environment": "*"/"client"/"server"
    QString env = obj.value("environment").toString();
    details.side = env.isEmpty() ? "both" : env;

    // 依賴（"depends" 物件：{ "modid": "版本約束" }）
    QJsonObject dependsObj = obj.value("depends").toObject();
    for (auto it = dependsObj.begin(); it != dependsObj.end(); ++it) {
        // 排除對載入器本身或 minecraft 的依賴聲明，僅保留其他模組 ID
        if (it.key() == "fabricloader" || it.key() == "minecraft" || it.key() == "java") {
            continue;
        }
        details.dependencies.append(it.key());
    }

    // 授權
    for (const auto& lic : obj.value("license").toArray()) {
        ModLicense license;
        license.id = lic.toString();
        license.name = lic.toString();
        details.licenses.append(license);
    }
    if (obj.value("license").isString()) {
        ModLicense license;
        license.id = obj.value("license").toString();
        license.name = license.id;
        details.licenses.append(license);
    }

    return details;
}

/**
 * 讀取 Quilt 模組元數據
 * 格式：quilt.mod.json
 */
ModDetails ReadQuiltModInfo(const QByteArray& contents) {
    ModDetails details;
    details.source = "Quilt";
    details.loaders = "Quilt";

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(contents, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        throw std::runtime_error("無效的 quilt.mod.json 格式");
    }

    QJsonObject obj = doc.object();
    QJsonObject quiltObj = obj.value("quilt_loader").toObject();

    // 基本信息
    details.modId = quiltObj.value("id").toString();
    details.version = quiltObj.value("version").toString();

    QJsonObject metadata = quiltObj.value("metadata").toObject();
    details.name = metadata.value("name").toString();
    details.description = metadata.value("description").toString();
    details.icon_file = metadata.value("icon").toString();

    // 作者/貢獻者列表
    QJsonObject contributorsObj = metadata.value("contributors").toObject();
    for (auto it = contributorsObj.begin(); it != contributorsObj.end(); ++it) {
        details.authors.append(it.key());
    }

    // 連結
    QJsonObject contactObj = metadata.value("contact").toObject();
    details.homepage = contactObj.value("homepage").toString();
    details.issueTracker = contactObj.value("issues").toString();
    details.sources = contactObj.value("sources").toString();

    // 依賴（"depends" 陣列：每項為 { "id": "...", "versions": "..." } 或字串）
    for (const auto& dep : quiltObj.value("depends").toArray()) {
        if (dep.isObject()) {
            QString depId = dep.toObject().value("id").toString();
            if (depId != "quilt_loader" && depId != "minecraft" && !depId.isEmpty()) {
                details.dependencies.append(depId);
            }
        } else if (dep.isString()) {
            details.dependencies.append(dep.toString());
        }
    }

    return details;
}

/**
 * 讀取 Forge 模組元數據
 * 簡化版本：從 MANIFEST.MF 讀取基本信息（不解析 mods.toml 的 TOML 語法）
 */
ModDetails ReadForgeInfo(const QByteArray& contents) {
    ModDetails details;
    details.source = "Forge";
    details.loaders = "Forge";
    details.side = "both";

    QString contentStr = QString::fromUtf8(contents);
    const QStringList lines = contentStr.split('\n');

    for (const auto& rawLine : lines) {
        QString line = rawLine.trimmed();

        if (line.startsWith("Implementation-Title:")) {
            details.name = line.mid(QString("Implementation-Title:").length()).trimmed();
        } else if (line.startsWith("Implementation-Version:")) {
            details.version = line.mid(QString("Implementation-Version:").length()).trimmed();
        } else if (line.startsWith("Specification-Title:") && details.modId.isEmpty()) {
            details.modId = line.mid(QString("Specification-Title:").length()).trimmed();
        }
    }

    if (details.modId.isEmpty() && !details.name.isEmpty()) {
        details.modId = details.name.toLower().replace(' ', '_');
    }

    return details;
}

/**
 * 讀取 LiteMod 元數據
 * 格式：litemod.json
 */
ModDetails ReadLiteModInfo(const QByteArray& contents) {
    ModDetails details;
    details.source = "LiteLoader";
    details.loaders = "LiteLoader";
    details.side = "client";

    QJsonParseError parseError;
    QJsonDocument doc = QJsonDocument::fromJson(contents, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        throw std::runtime_error("無效的 litemod.json 格式");
    }

    QJsonObject obj = doc.object();

    details.name = obj.value("name").toString();
    details.version = obj.value("version").toString();
    details.description = obj.value("description").toString();
    details.modId = obj.value("mcversion").isUndefined()
                        ? obj.value("name").toString()
                        : obj.value("name").toString();

    if (obj.contains("mcversion")) {
        details.mcVersions.append(obj.value("mcversion").toString());
    }

    return details;
}

/**
 * 處理模組檔案：自動偵測 ZIP 內含的元數據格式並填入 mod
 */
bool process(Mod& mod) {
    QString filePath = mod.filePath();
    QuaZip zip(filePath);

    if (!zip.open(QuaZip::mdUnzip)) {
        qWarning() << "無法打開模組檔案:" << filePath;
        return false;
    }

    const QStringList fileNames = listZipFileNames(zip);
    bool success = false;

    QByteArray fileContent;

    if (fileNames.contains(QStringLiteral("fabric.mod.json"))) {
        try {
            if (readZipEntry(zip, "fabric.mod.json", &fileContent)) {
                mod.setDetails(ReadFabricModInfo(fileContent));
                success = true;
            }
        } catch (const std::exception& e) {
            qWarning() << "讀取 Fabric 元數據失敗:" << e.what();
        }
    } else if (fileNames.contains(QStringLiteral("quilt.mod.json"))) {
        try {
            if (readZipEntry(zip, "quilt.mod.json", &fileContent)) {
                mod.setDetails(ReadQuiltModInfo(fileContent));
                success = true;
            }
        } catch (const std::exception& e) {
            qWarning() << "讀取 Quilt 元數據失敗:" << e.what();
        }
    } else if (fileNames.contains(QStringLiteral("META-INF/mods.toml")) ||
               fileNames.contains(QStringLiteral("META-INF/MANIFEST.MF"))) {
        try {
            QString entry = fileNames.contains(QStringLiteral("META-INF/MANIFEST.MF"))
                                 ? QStringLiteral("META-INF/MANIFEST.MF")
                                 : QStringLiteral("META-INF/mods.toml");
            if (readZipEntry(zip, entry, &fileContent)) {
                mod.setDetails(ReadForgeInfo(fileContent));
                success = true;
            }
        } catch (const std::exception& e) {
            qWarning() << "讀取 Forge 元數據失敗:" << e.what();
        }
    } else if (fileNames.contains(QStringLiteral("litemod.json"))) {
        try {
            if (readZipEntry(zip, "litemod.json", &fileContent)) {
                mod.setDetails(ReadLiteModInfo(fileContent));
                success = true;
            }
        } catch (const std::exception& e) {
            qWarning() << "讀取 LiteMod 元數據失敗:" << e.what();
        }
    }

    zip.close();
    return success;
}

/**
 * 驗證檔案是否為有效模組
 */
bool validate(const QFileInfo& file) {
    if (!file.exists() || !file.isFile()) {
        return false;
    }

    QString suffix = file.suffix().toLower();
    if (suffix != "jar" && suffix != "zip" && suffix != "litemod") {
        return false;
    }

    QuaZip zip(file.filePath());
    if (!zip.open(QuaZip::mdUnzip)) {
        return false;
    }

    const QStringList fileNames = listZipFileNames(zip);
    zip.close();

    return fileNames.contains(QStringLiteral("fabric.mod.json")) ||
           fileNames.contains(QStringLiteral("quilt.mod.json")) ||
           fileNames.contains(QStringLiteral("META-INF/mods.toml")) ||
           fileNames.contains(QStringLiteral("META-INF/MANIFEST.MF")) ||
           fileNames.contains(QStringLiteral("litemod.json"));
}

}  // namespace ModUtils

// ============================================================================
// ResourcePackUtils 命名空間實裝
// ============================================================================

namespace ResourcePackUtils {

/**
 * 讀取 pack.mcmeta 的 pack_format
 */
int readPackFormat(const QByteArray& contents) {
    QJsonDocument doc = QJsonDocument::fromJson(contents);
    if (!doc.isObject()) {
        return 0;
    }

    QJsonObject packObj = doc.object().value("pack").toObject();
    return packObj.value("pack_format").toInt(0);
}

/**
 * 讀取資源包說明
 */
QString readPackDescription(const QByteArray& contents) {
    QJsonDocument doc = QJsonDocument::fromJson(contents);
    if (!doc.isObject()) {
        return QString();
    }

    QJsonObject packObj = doc.object().value("pack").toObject();
    return packObj.value("description").toString();
}

/**
 * 驗證資源包有效性
 */
bool validate(const QString& packPath) {
    QFileInfo fileInfo(packPath);

    if (!fileInfo.exists()) {
        return false;
    }

    if (fileInfo.isDir()) {
        return QFile::exists(fileInfo.filePath() + "/pack.mcmeta");
    }

    if (fileInfo.isFile() && fileInfo.suffix().toLower() == "zip") {
        QuaZip zip(packPath);
        if (!zip.open(QuaZip::mdUnzip)) {
            return false;
        }

        bool found = listZipFileNames(zip).contains(QStringLiteral("pack.mcmeta"));
        zip.close();
        return found;
    }

    return false;
}

/**
 * 處理資源包（讀取 pack.mcmeta 並填入 pack）
 */
bool process(ResourcePack& pack) {
    QString packPath = pack.filePath();
    QFileInfo fileInfo(packPath);

    if (fileInfo.isDir()) {
        QFile metaFile(fileInfo.filePath() + "/pack.mcmeta");
        if (!metaFile.open(QIODevice::ReadOnly)) {
            return false;
        }

        QByteArray content = metaFile.readAll();
        metaFile.close();

        int format = readPackFormat(content);
        pack.setPackFormat(format);
        return format > 0;
    }

    if (fileInfo.isFile() && fileInfo.suffix().toLower() == "zip") {
        QuaZip zip(packPath);
        if (!zip.open(QuaZip::mdUnzip)) {
            return false;
        }

        QByteArray content;
        bool ok = readZipEntry(zip, "pack.mcmeta", &content);
        zip.close();

        if (!ok) {
            return false;
        }

        int format = readPackFormat(content);
        pack.setPackFormat(format);
        return format > 0;
    }

    return false;
}

}  // namespace ResourcePackUtils

// ============================================================================
// LocalModParseTask 實裝
// ============================================================================

LocalModParseTask::LocalModParseTask(const QFileInfo& modFile, QObject* parent)
    : QObject(parent), m_modFile(modFile) {
}

void LocalModParseTask::abort() {
    m_aborted = true;
}

void LocalModParseTask::start() {
    doParseTask();
}

void LocalModParseTask::doParseTask() {
    if (m_aborted) {
        emit finished();
        return;
    }

    auto mod = std::make_shared<Mod>(m_modFile);

    try {
        if (!ModUtils::process(*mod)) {
            m_errorString = "無法解析模組元數據";
            emit failed(m_errorString);
        } else {
            m_result = mod;
            emit succeeded();
        }
    } catch (const std::exception& e) {
        m_errorString = QString::fromUtf8(e.what());
        emit failed(m_errorString);
    }

    emit finished();
}

// ============================================================================
// LocalResourcePackParseTask 實裝
// ============================================================================

LocalResourcePackParseTask::LocalResourcePackParseTask(const QFileInfo& packFile, QObject* parent)
    : QObject(parent), m_packFile(packFile) {
}

void LocalResourcePackParseTask::abort() {
    m_aborted = true;
}

void LocalResourcePackParseTask::start() {
    doParseTask();
}

void LocalResourcePackParseTask::doParseTask() {
    if (m_aborted) {
        emit finished();
        return;
    }

    auto pack = std::make_shared<ResourcePack>(m_packFile);

    if (!ResourcePackUtils::process(*pack)) {
        m_errorString = "無法解析資源包元數據";
        emit failed(m_errorString);
    } else {
        m_result = pack;
        emit succeeded();
    }

    emit finished();
}
