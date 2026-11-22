#include "MCServerManager_NewInstallSystem_Resource.h"
#include <QDir>
#include <QRegularExpression>
#include <quazip.h>
#include <quazipfile.h>

// ============================================================================
// Resource 基類實裝
// ============================================================================

Resource::Resource(const QFileInfo& fileInfo) : m_fileInfo(fileInfo) {
    // .disabled 後綴代表目前為禁用狀態
    m_enabled = !m_fileInfo.fileName().endsWith(".disabled");
    detectType();
    updateStatus();
}

QString Resource::name() const {
    return m_fileInfo.completeBaseName();
}

QString Resource::filePath() const {
    return m_fileInfo.filePath();
}

QString Resource::fileName() const {
    return m_fileInfo.fileName();
}

qint64 Resource::fileSize() const {
    return m_fileInfo.size();
}

QDateTime Resource::dateTime() const {
    return m_fileInfo.lastModified();
}

QString Resource::dateTimeString() const {
    return m_fileInfo.lastModified().toString("yyyy-MM-dd hh:mm:ss");
}

bool Resource::enabled() const {
    return m_enabled;
}

bool Resource::setEnabled(bool enabled) {
    if (m_enabled == enabled) {
        return true;  // 已經是目標狀態
    }

    QString currentPath = m_fileInfo.filePath();
    QString newPath;

    if (enabled) {
        // 啟用：移除 .disabled 後綴
        if (currentPath.endsWith(".disabled")) {
            newPath = currentPath.left(currentPath.length() - 9);  // 9 = ".disabled".length()
        } else {
            return false;  // 不是禁用狀態
        }
    } else {
        // 禁用：添加 .disabled 後綴
        newPath = currentPath + ".disabled";
    }

    // 重命名檔案
    if (!QFile::rename(currentPath, newPath)) {
        return false;
    }

    m_enabled = enabled;
    m_fileInfo = QFileInfo(newPath);
    return true;
}

bool Resource::valid() const {
    return m_fileInfo.exists() && m_fileInfo.isReadable();
}

bool Resource::isValidZip() const {
    if (m_type != ResourceType::ZIPFILE) {
        return false;
    }

    QuaZip zip(m_fileInfo.filePath());
    if (!zip.open(QuaZip::mdUnzip)) {
        return false;
    }

    bool result = zip.getEntriesCount() > 0;
    zip.close();
    return result;
}

bool Resource::destroy() {
    // 刪除元數據檔案（如果存在）
    destroyMetadata();

    // 刪除檔案本身
    return QFile::remove(m_fileInfo.filePath());
}

bool Resource::destroyMetadata() {
    QString metadataFile = findMetadataFile();
    if (!metadataFile.isEmpty() && QFile::exists(metadataFile)) {
        return QFile::remove(metadataFile);
    }
    return true;
}

int Resource::compare(const Resource& other, SortType type) const {
    switch (type) {
    case SortType::Name:
        return name().compare(other.name());

    case SortType::Date: {
        qint64 diff = m_fileInfo.lastModified().msecsTo(other.m_fileInfo.lastModified());
        return diff < 0 ? -1 : (diff > 0 ? 1 : 0);
    }

    case SortType::Size: {
        qint64 diff = fileSize() - other.fileSize();
        return diff < 0 ? -1 : (diff > 0 ? 1 : 0);
    }

    case SortType::Enabled:
        return static_cast<int>(enabled()) - static_cast<int>(other.enabled());

    default:
        return 0;
    }
}

bool Resource::applyFilter(const QString& filter) const {
    if (filter.isEmpty()) {
        return true;
    }

    QRegularExpression regex(filter, QRegularExpression::CaseInsensitiveOption);
    return regex.match(name()).hasMatch() ||
           regex.match(description()).hasMatch();
}

void Resource::detectType() {
    if (!m_fileInfo.exists()) {
        m_type = ResourceType::UNKNOWN;
        return;
    }

    if (m_fileInfo.isDir()) {
        m_type = ResourceType::FOLDER;
    } else if (m_fileInfo.isFile()) {
        // 需先剝除可能存在的 .disabled 後綴才能判斷真正副檔名
        QString baseName = m_fileInfo.fileName();
        if (baseName.endsWith(".disabled")) {
            baseName.chop(9);
        }

        QString suffix = QFileInfo(baseName).suffix().toLower();

        if (suffix == "jar" || suffix == "zip" || suffix == "litemod") {
            m_type = ResourceType::ZIPFILE;
        } else {
            m_type = ResourceType::SINGLEFILE;
        }
    } else {
        m_type = ResourceType::UNKNOWN;
    }
}

void Resource::updateStatus() {
    if (!valid()) {
        m_status = ResourceStatus::Unknown;
        return;
    }

    bool hasFile = m_fileInfo.exists();
    bool hasMetadata = !findMetadataFile().isEmpty();

    if (hasFile && hasMetadata) {
        m_status = ResourceStatus::Installed;
    } else if (!hasFile && hasMetadata) {
        m_status = ResourceStatus::NotInstalled;
    } else if (hasFile && !hasMetadata) {
        m_status = ResourceStatus::NoMetadata;
    } else {
        m_status = ResourceStatus::Unknown;
    }
}

QString Resource::findMetadataFile() const {
    // 元數據檔案通常在資源檔案旁邊，以 .metadata.json 結尾
    QString metadataPath = m_fileInfo.filePath() + ".metadata.json";
    if (QFile::exists(metadataPath)) {
        return metadataPath;
    }

    // 試試同名 .json（放在同一資料夾）
    metadataPath = m_fileInfo.dir().filePath(m_fileInfo.completeBaseName() + ".json");
    if (QFile::exists(metadataPath)) {
        return metadataPath;
    }

    return QString();
}

// ============================================================================
// Mod 類實裝
// ============================================================================

Mod::Mod(const QFileInfo& fileInfo) : Resource(fileInfo) {
    // Mod 特定的初始化（目前無額外動作，元數據由 ModUtils::process 填入）
}

QString Mod::name() const {
    return m_details.name.isEmpty() ? Resource::name() : m_details.name;
}

QString Mod::version() const {
    return m_details.version;
}

QString Mod::description() const {
    return m_details.description;
}

QString Mod::homepage() const {
    return m_details.homepage;
}

QPixmap Mod::icon(QSize size) const {
    if (m_iconPath.isEmpty()) {
        return QPixmap();
    }

    QPixmap pixmap(m_iconPath);
    if (pixmap.isNull()) {
        return QPixmap();
    }

    return pixmap.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

bool Mod::valid() const {
    if (!Resource::valid()) {
        return false;
    }

    // 檢查 Mod 是否有基本信息
    return !m_details.name.isEmpty() || !m_details.modId.isEmpty();
}

int Mod::compare(const Resource& other, Resource::SortType type) const {
    // 基類定義的通用排序類型（名稱、日期、大小、啟用狀態）一律交由基類處理
    return Resource::compare(other, type);
}

int Mod::compare(const Resource& other, SortType type) const {
    const Mod* otherMod = dynamic_cast<const Mod*>(&other);
    if (!otherMod) {
        return 0;
    }

    switch (type) {
    case SortType::Version:
        return m_details.version.compare(otherMod->m_details.version);

    case SortType::McVersions:
        if (m_details.mcVersions.isEmpty()) return otherMod->m_details.mcVersions.isEmpty() ? 0 : 1;
        if (otherMod->m_details.mcVersions.isEmpty()) return -1;
        return m_details.mcVersions.first().compare(otherMod->m_details.mcVersions.first());

    case SortType::ReleaseType:
        return m_details.releaseType.compare(otherMod->m_details.releaseType);

    default:
        return 0;
    }
}

bool Mod::applyFilter(const QString& filter) const {
    if (filter.isEmpty()) {
        return true;
    }

    QRegularExpression regex(filter, QRegularExpression::CaseInsensitiveOption);

    return regex.match(name()).hasMatch() ||
           regex.match(version()).hasMatch() ||
           regex.match(m_details.description).hasMatch() ||
           regex.match(m_details.loaders).hasMatch();
}

// ============================================================================
// ResourcePack 類實裝
// ============================================================================

ResourcePack::ResourcePack(const QFileInfo& fileInfo) : Resource(fileInfo) {
}

QString ResourcePack::name() const {
    return Resource::name();
}

QString ResourcePack::description() const {
    return QString("Pack Format: %1").arg(m_packFormat);
}

bool ResourcePack::valid() const {
    if (!Resource::valid()) {
        return false;
    }

    // 資源包必須有有效的 pack.mcmeta（pack_format > 0）
    return m_packFormat > 0;
}
