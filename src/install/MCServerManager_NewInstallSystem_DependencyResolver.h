#pragma once

#include <QString>
#include <QStringList>
#include <QList>
#include <QMap>
#include <QSet>
#include <QObject>
#include <memory>

#include "MCServerManager_NewInstallSystem_Resource.h"

/**
 * 依賴信息結構
 * 表示一個模組對另一個模組的依賴
 */
struct Dependency {
    // 依賴標識符（模組 ID）
    QString modId;

    // 版本約束
    QString versionRange;  // 例：">=1.0.0,<2.0.0"

    // 依賴類型
    enum class Type {
        Required,      // 必需
        Optional,      // 可選
        Incompatible,  // 衝突
    } type = Type::Required;

    // 依賴來源
    enum class Source {
        Modrinth,
        Curseforge,
        Unknown,
    } source = Source::Unknown;

    // 方便構造
    Dependency() = default;
    Dependency(const QString& id, Type t = Type::Required)
        : modId(id), type(t) {}
};

/**
 * 解析結果結構
 * 表示一個完整的模組，包括其詳細信息和元數據
 */
struct ResolvedPackage {
    using Ptr = std::shared_ptr<ResolvedPackage>;

    // 模組信息
    QString modId;
    QString name;
    QString version;
    QString description;

    // 依賴信息
    QList<Dependency> dependencies;
    QList<Dependency> incompatibilities;

    // 安裝信息
    QString downloadUrl;
    qint64 fileSize = 0;
    QString fileName;
    QString hash;  // SHA1 或 SHA256

    // 版本兼容性
    QStringList supportedMcVersions;
    QStringList supportedLoaders;

    // 狀態
    bool alreadyInstalled = false;
    QString installedVersion;
};

/**
 * 依賴圖結構
 * 表示所有依賴關係
 */
struct DependencyGraph {
    // 核心模組
    ResolvedPackage::Ptr root;

    // 所有依賴的模組（遞歸）
    QList<ResolvedPackage::Ptr> allDependencies;

    // 衝突檢測結果
    struct Conflict {
        QString mod1;
        QString mod2;
        QString reason;
    };
    QList<Conflict> conflicts;

    // 循環依賴檢測
    QList<QStringList> cycles;

    // 統計信息
    int totalMods() const { return 1 + allDependencies.size(); }
    int conflictCount() const { return conflicts.size(); }
    bool hasConflicts() const { return !conflicts.isEmpty(); }
    bool hasCycles() const { return !cycles.isEmpty(); }
};

/**
 * 模組索引
 * 管理已安裝的模組和快速查詢
 */
class ModIndex {
public:
    ModIndex();

    // ========== 添加模組 ==========

    /** 註冊本地已安裝的模組 */
    void addInstalledMod(const Mod::Ptr& mod);

    /** 從網絡 API 添加模組信息 */
    void addRemoteMod(const ResolvedPackage::Ptr& package);

    // ========== 查詢 ==========

    /** 根據 ID 查詢模組 */
    Mod::Ptr findLocalMod(const QString& modId) const;

    /** 根據 ID 查詢遠程模組信息 */
    ResolvedPackage::Ptr findRemoteMod(const QString& modId) const;

    /** 根據名稱模糊查詢 */
    QList<Mod::Ptr> searchLocalMods(const QString& query) const;

    /** 檢查模組是否已安裝 */
    bool isInstalled(const QString& modId) const;

    /** 取得安裝的版本 */
    QString getInstalledVersion(const QString& modId) const;

    // ========== 統計 ==========

    /** 已安裝的模組數量 */
    int installedModCount() const { return m_localMods.size(); }

    /** 所有已知模組數量 */
    int totalModCount() const { return installedModCount() + m_remoteMods.size(); }

private:
    // 本地已安裝的模組
    QMap<QString, Mod::Ptr> m_localMods;    // modId -> Mod

    // 遠程模組信息
    QMap<QString, ResolvedPackage::Ptr> m_remoteMods;  // modId -> ResolvedPackage
};

/**
 * 依賴解析器
 * 負責解析模組依賴關係，檢測衝突和循環依賴
 *
 * 使用流程：
 * 1. 建立解析器實例
 * 2. 添加本地已安裝的模組到索引
 * 3. 調用 resolveDependencies() 解析依賴圖
 * 4. 檢查衝突和循環依賴
 * 5. 生成安裝順序
 */
class DependencyResolver : public QObject {
    Q_OBJECT

public:
    explicit DependencyResolver(QObject* parent = nullptr);

    // ========== 配置 ==========

    /** 設定模組索引 */
    void setModIndex(const std::shared_ptr<ModIndex>& index);

    /** 設定是否允許可選依賴 */
    void setAllowOptionalDependencies(bool allow);

    // ========== 解析 ==========

    /**
     * 解析單個模組的依賴
     *
     * 流程：
     * 1. 讀取模組的 dependencies 欄位
     * 2. 對每個依賴遞歸解析（深度優先）
     * 3. 檢測衝突和循環依賴
     * 4. 返回完整的依賴圖
     *
     * @param mod 要解析的模組
     * @param maxDepth 最大遞歸深度（防止無窮遞歸）
     * @return 依賴圖
     */
    DependencyGraph resolveDependencies(const Mod::Ptr& mod, int maxDepth = 10);

    /**
     * 解析多個模組的依賴（並集）
     * @param mods 模組列表
     * @param maxDepth 最大遞歸深度
     * @return 依賴圖
     */
    DependencyGraph resolveDependenciesMultiple(const QList<Mod::Ptr>& mods, int maxDepth = 10);

    // ========== 衝突檢測 ==========

    /**
     * 檢測兩個模組是否衝突
     * @param mod1 模組 1
     * @param mod2 模組 2
     * @return 衝突返回 true
     */
    bool checkConflict(const Mod::Ptr& mod1, const Mod::Ptr& mod2) const;

    /**
     * 檢測版本相容性
     * @param requiredVersion 需要的版本約束
     * @param actualVersion 實際版本
     * @return 相容返回 true
     */
    bool checkVersionCompatibility(const QString& requiredVersion, const QString& actualVersion) const;

    // ========== 安裝順序 ==========

    /**
     * 根據依賴圖生成安裝順序
     * 確保依賴優先於被依賴的模組安裝
     *
     * @param graph 依賴圖
     * @return 按安裝順序排列的模組列表
     */
    QList<ResolvedPackage::Ptr> getInstallOrder(const DependencyGraph& graph);

    // ========== 錯誤處理 ==========

    /** 取得最後的錯誤信息 */
    QString lastError() const { return m_lastError; }

signals:
    /** 解析進度 */
    void progress(int current, int total, const QString& message);

    /** 發現衝突 */
    void conflictDetected(const QString& mod1, const QString& mod2);

    /** 發現循環依賴 */
    void cycleDetected(const QStringList& cycle);

private:
    // 遞歸解析實現
    DependencyGraph resolveRecursive(
        const Mod::Ptr& mod,
        int depth,
        int maxDepth,
        QSet<QString>& visited,
        QSet<QString>& recursionStack
    );

    // 版本比較
    int compareVersions(const QString& v1, const QString& v2) const;

    // 檢查版本範圍
    bool isVersionInRange(const QString& version, const QString& range) const;

    // 成員變數
    std::shared_ptr<ModIndex> m_index;
    bool m_allowOptionalDeps = false;
    QString m_lastError;
};

/**
 * 安裝計畫
 * 表示一個完整的安裝方案
 */
struct InstallPlan {
    // 要安裝的模組列表（按順序）
    QList<ResolvedPackage::Ptr> toInstall;

    // 要更新的模組列表
    QList<ResolvedPackage::Ptr> toUpdate;

    // 安裝預計大小（字節）
    qint64 totalSize = 0;

    // 衝突警告
    QStringList warnings;

    // 是否可以安全安裝
    bool isSafe() const { return warnings.isEmpty(); }
};

/**
 * 安裝管理器
 * 協調模組的下載和安裝
 */
class InstallationManager : public QObject {
    Q_OBJECT

public:
    explicit InstallationManager(QObject* parent = nullptr);

    // ========== 配置 ==========

    /** 設定安裝目錄 */
    void setInstallDirectory(const QString& path);

    /** 設定模組源（API） */
    void setModSources(const QStringList& sources);  // ["modrinth", "curseforge", ...]

    // ========== 安裝計劃 ==========

    /**
     * 建立安裝計劃
     * @param mods 使用者選擇的模組
     * @return 安裝計劃
     */
    InstallPlan createInstallPlan(const QList<Mod::Ptr>& mods);

    /**
     * 執行安裝計劃
     * @param plan 安裝計劃
     * @return 成功返回 true
     */
    bool executeInstallPlan(const InstallPlan& plan);

    // ========== 驗證 ==========

    /**
     * 驗證已安裝的模組完整性
     * @param modPath 模組目錄
     * @return 缺失的模組列表
     */
    QStringList validateInstallation(const QString& modPath);

signals:
    /** 下載進度 */
    void downloadProgress(qint64 received, qint64 total);

    /** 安裝進度 */
    void installProgress(int current, int total, const QString& modName);

    /** 安裝完成 */
    void installationComplete(bool success, const QString& message);

private:
    QString m_installDir;
    QStringList m_modSources;
};

