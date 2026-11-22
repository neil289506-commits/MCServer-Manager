#pragma once

#include <QString>
#include <QStringList>
#include <QList>
#include <QFileInfo>
#include <QFile>
#include <QDateTime>
#include <QPixmap>
#include <QSize>
#include <memory>

/**
 * @file MCServerManager_NewInstallSystem_Resource.h
 * @brief 資源模型層 (Layer 1)
 *
 * 定義統一的資源表示 (Mod、ResourcePack、DataPack)
 * 每個資源都可以啟用/禁用，通過 .disabled 後綴管理
 */

// ============================================================================
// ModLicense / ModDetails 結構
// ============================================================================

/// 模組許可證信息
struct ModLicense
{
    QString id;                            ///< 許可證 ID
    QString name;                          ///< 許可證名稱
    QString url;                           ///< 許可證 URL
};

/**
 * 模組詳細信息結構
 *
 * 存儲從元數據檔案（fabric.mod.json、quilt.mod.json 等）解析出的信息
 */
struct ModDetails
{
    QString name;                          ///< 模組顯示名稱
    QString version;                       ///< 模組版本
    QString description;                   ///< 模組描述
    QString modId;                         ///< 模組唯一 ID
    QString source;                        ///< 元數據來源（Fabric、Quilt、Forge）
    QString homepage;                      ///< 主頁 URL
    QString issueTracker;                  ///< 問題追蹤 URL
    QString sources;                       ///< 原始碼 URL
    QString loaders;                       ///< 支援的加載器（以 ", " 分隔，如 "Fabric, Quilt"）
    QString releaseType;                   ///< 發佈類型（release、beta、alpha）
    QString side;                          ///< 模組側面（client、server、both）
    QString icon_file;                     ///< 圖示檔案名稱（存放於 ZIP 內的相對路徑）

    QStringList authors;                   ///< 作者列表
    QStringList mcVersions;                ///< 支援的 MC 版本
    QStringList dependencies;              ///< 依賴的模組 ID 列表
    QStringList conflicts;                 ///< 衝突聲明（模組 ID 列表）
    QList<ModLicense> licenses;            ///< 許可證列表

    ModDetails() = default;
};

// ============================================================================
// Resource 基類
// ============================================================================

/**
 * @brief 資源基類 - 所有資源的抽象
 *
 * 定義所有資源的通用操作：
 * - 狀態管理（啟用/禁用）
 * - 檔案操作
 * - 元數據查詢
 *
 * 子類（Mod、ResourcePack）覆寫 name()、description()、valid()、compare()
 * 等虛函數以提供各自的行為。
 */
class Resource
{
public:
    enum class ResourceType
    {
        UNKNOWN,      ///< 未知類型
        ZIPFILE,      ///< ZIP 檔案（.jar / .zip）
        SINGLEFILE,   ///< 單個檔案
        FOLDER        ///< 資料夾
    };

    enum class ResourceStatus
    {
        Installed,    ///< 已安裝（檔案與元數據皆存在）
        NotInstalled, ///< 未安裝（僅有元數據紀錄）
        NoMetadata,   ///< 無元數據（僅有檔案）
        Unknown       ///< 未知狀態
    };

    /// 排序依據（子類可擴充自己的排序類型，見 Mod::SortType）
    enum class SortType
    {
        Name,
        Date,
        Size,
        Enabled
    };

    explicit Resource(const QFileInfo& fileInfo);
    virtual ~Resource() = default;

    // === 基本屬性 ===

    /// 返回資源顯示名稱（預設為檔案基底名稱，子類可覆寫）
    virtual QString name() const;

    /// 返回資源描述（預設為空，子類可覆寫）
    virtual QString description() const { return QString(); }

    /// 返回資源檔案完整路徑
    QString filePath() const;

    /// 返回資源檔案名稱（含副檔名）
    QString fileName() const;

    /// 返回資源檔案大小（字節）
    qint64 fileSize() const;

    /// 返回最後修改時間
    QDateTime dateTime() const;

    /// 返回格式化的最後修改時間字串
    QString dateTimeString() const;

    /// 返回資源類型
    ResourceType resourceType() const { return m_type; }

    /// 返回資源狀態
    ResourceStatus status() const { return m_status; }

    // === 啟用/禁用管理 ===

    /// 返回資源是否啟用
    bool enabled() const;

    /// 設置資源啟用狀態（透過 .disabled 後綴重命名檔案）
    bool setEnabled(bool enabled);

    // === 有效性與比較 ===

    /// 檔案是否存在且可讀
    virtual bool valid() const;

    /// 依 filter（正則表達式）過濾，用於搜尋 UI
    virtual bool applyFilter(const QString& filter) const;

    /// 比較資源（用於排序），子類可覆寫以支援自己的 SortType 擴充值
    virtual int compare(const Resource& other, SortType type) const;

    // === 檔案操作 ===

    /// 刪除資源檔案本身及其元數據檔案
    virtual bool destroy();

    /// 僅刪除元數據檔案（如果存在）
    bool destroyMetadata();

    /// 尋找與此資源關聯的元數據檔案路徑（不存在時回傳空字串）
    QString findMetadataFile() const;

    /// 檢測資源類型（根據檔案擴展名或目錄結構）
    virtual void detectType();

    /// 更新資源狀態（檢查檔案與元數據是否存在）
    virtual void updateStatus();

    // === 虛函數 - 供 Mod 等子類實現，基類提供安全預設值 ===

    /// 返回模組 ID（僅 Mod 類有意義）
    virtual QString modId() const { return QString(); }

    /// 返回模組詳細信息（僅 Mod 類有意義）
    virtual const ModDetails& details() const
    {
        static const ModDetails empty;
        return empty;
    }

    /// 返回支援的加載器（僅 Mod 類有意義）
    virtual QString loaders() const { return QString(); }

protected:
    QFileInfo m_fileInfo;
    ResourceType m_type = ResourceType::UNKNOWN;
    ResourceStatus m_status = ResourceStatus::Unknown;
    bool m_enabled = true;

    /// 判斷 ZIP 是否有效（只在 ZIPFILE 類型下有意義）
    bool isValidZip() const;
};

// ============================================================================
// Mod 類 - Minecraft 模組
// ============================================================================

/**
 * @brief Mod 類 - 代表一個 Minecraft 模組
 *
 * 功能：
 * - 存儲模組元數據
 * - 支援多種 Loader（Fabric、Quilt、Forge、LiteMod）
 * - 管理模組圖示
 * - 依賴管理
 */
class Mod : public Resource
{
public:
    using Ptr = std::shared_ptr<Mod>;

    /// 模組專屬排序依據（在 Resource::SortType 之外擴充）
    enum class SortType
    {
        Version,
        McVersions,
        ReleaseType
    };

    explicit Mod(const QFileInfo& fileInfo);

    // === Resource 覆寫 ===

    QString name() const override;
    QString description() const override;
    bool valid() const override;
    bool applyFilter(const QString& filter) const override;

    /// 依 Resource::SortType 排序（覆寫基類版本，同時支援 Mod 專屬欄位比較的後備呼叫）
    int compare(const Resource& other, Resource::SortType type) const override;

    /// 依 Mod::SortType（版本、MC 版本、發佈類型）排序
    int compare(const Resource& other, SortType type) const;

    // === Resource 虛函數實作 ===

    QString modId() const override { return m_details.modId; }
    const ModDetails& details() const override { return m_details; }
    QString loaders() const override { return m_details.loaders; }

    // === Mod 專屬屬性 ===

    QString version() const;
    QString homepage() const;

    /// 返回模組依賴列表（模組 ID）
    const QStringList& dependencies() const { return m_details.dependencies; }

    /// 設置模組詳細信息（解析元數據後呼叫）
    void setDetails(const ModDetails& details) { m_details = details; }

    /// 讀取模組圖示（若圖示快取路徑已設置）
    QPixmap icon(QSize size) const;

    /// 返回模組圖示在磁盤上的快取路徑（如果存在）
    QString iconPath() const { return m_iconPath; }

    /// 設置模組圖示在磁盤上的快取路徑
    void setIconPath(const QString& path) { m_iconPath = path; }

private:
    ModDetails m_details;
    QString m_iconPath;
};

// ============================================================================
// ResourcePack 類 - 資源包
// ============================================================================

/**
 * @brief ResourcePack 類 - 代表一個資源包
 *
 * 功能：
 * - 解析 pack.mcmeta
 * - 管理資源包格式版本
 */
class ResourcePack : public Resource
{
public:
    using Ptr = std::shared_ptr<ResourcePack>;

    explicit ResourcePack(const QFileInfo& fileInfo);

    QString name() const override;
    QString description() const override;
    bool valid() const override;

    /// 返回資源包格式版本（pack_format）
    int packFormat() const { return m_packFormat; }

    /// 設置資源包格式版本（由 ResourcePackUtils::process 呼叫）
    void setPackFormat(int format) { m_packFormat = format; }

protected:
    int m_packFormat = 0;
};

// ============================================================================
// DataPack 類 - 資料包
// ============================================================================

/**
 * @brief DataPack 類 - 代表一個資料包（Minecraft 1.13+）
 *
 * 功能：
 * - 繼承自 ResourcePack（同樣需要 pack.mcmeta）
 * - 語義上與資源包分開
 */
class DataPack : public ResourcePack
{
public:
    using Ptr = std::shared_ptr<DataPack>;

    explicit DataPack(const QFileInfo& fileInfo) : ResourcePack(fileInfo) {}

    /// 資料包特定操作（如果需要）
};
