#pragma once

#include "MCServerManager_NewInstallSystem_Resource.h"
#include <QObject>
#include <QString>
#include <QByteArray>
#include <QFileInfo>
#include <memory>

/**
 * @file MCServerManager_NewInstallSystem_ParseTask.h
 * @brief 元數據解析層 (Layer 2)
 *
 * 支援多種模組格式的元數據解析：
 * - Fabric (fabric.mod.json)
 * - Quilt (quilt.mod.json)
 * - Forge (META-INF/mods.toml or MANIFEST.MF)
 * - LiteMod (litemod.json)
 * - ResourcePack (pack.mcmeta)
 */

// ============================================================================
// ModUtils 命名空間 - 模組解析工具
// ============================================================================

namespace ModUtils
{
    /**
     * @brief 解析 Fabric 模組元數據
     *
     * @param jsonData 從 fabric.mod.json 讀取的 JSON 資料
     * @return 解析後的 ModDetails 結構
     * @throw std::runtime_error 解析失敗時拋出異常
     */
    ModDetails ReadFabricModInfo(const QByteArray& jsonData);

    /**
     * @brief 解析 Quilt 模組元數據
     *
     * @param jsonData 從 quilt.mod.json 讀取的 JSON 資料
     * @return 解析後的 ModDetails 結構
     * @throw std::runtime_error 解析失敗時拋出異常
     */
    ModDetails ReadQuiltModInfo(const QByteArray& jsonData);

    /**
     * @brief 解析 Forge 模組元數據
     *
     * 簡化版本：從 MANIFEST.MF 讀取基本信息。
     * 完整的 mods.toml 解析需要 TOML 解析器，此處暫不支援。
     *
     * @param metaContent 元數據內容
     * @return 解析後的 ModDetails 結構
     */
    ModDetails ReadForgeInfo(const QByteArray& metaContent);

    /**
     * @brief 解析 LiteMod 模組元數據
     *
     * @param jsonData 從 litemod.json 讀取的 JSON 資料
     * @return 解析後的 ModDetails 結構
     * @throw std::runtime_error 解析失敗時拋出異常
     */
    ModDetails ReadLiteModInfo(const QByteArray& jsonData);

    /**
     * @brief 處理模組檔案（自動檢測 ZIP 內含的元數據格式並填入 mod）
     *
     * 依序尋找 fabric.mod.json、quilt.mod.json、
     * META-INF/mods.toml、META-INF/MANIFEST.MF、litemod.json
     *
     * @param mod 要處理的模組物件（成功時會呼叫 mod.setDetails()）
     * @return 成功解析返回 true
     */
    bool process(Mod& mod);

    /**
     * @brief 驗證檔案是否為有效的模組
     *
     * @param fileInfo 要驗證的檔案信息
     * @return 如果是有效模組（副檔名正確且內含已知元數據檔）返回 true
     */
    bool validate(const QFileInfo& fileInfo);
}

// ============================================================================
// ResourcePackUtils 命名空間 - 資源包解析工具
// ============================================================================

namespace ResourcePackUtils
{
    /**
     * @brief 讀取資源包格式版本
     *
     * 從 pack.mcmeta 解析 pack.pack_format 欄位
     *
     * @param metaJson 從 pack.mcmeta 讀取的 JSON 內容
     * @return pack_format 版本號（解析失敗時回傳 0）
     */
    int readPackFormat(const QByteArray& metaJson);

    /**
     * @brief 讀取資源包描述
     *
     * 從 pack.mcmeta 解析 pack.description 欄位
     *
     * @param metaJson 從 pack.mcmeta 讀取的 JSON 內容
     * @return 資源包描述文本
     */
    QString readPackDescription(const QByteArray& metaJson);

    /**
     * @brief 驗證資源包有效性
     *
     * 檢查資源包檔案（ZIP）或資料夾是否包含 pack.mcmeta
     *
     * @param path 資源包檔案或資料夾路徑
     * @return 如果是有效資源包返回 true
     */
    bool validate(const QString& path);

    /**
     * @brief 處理資源包（讀取 pack.mcmeta 並填入 pack）
     *
     * @param resourcePack 要處理的資源包對象（成功時會呼叫 setPackFormat()）
     * @return 成功解析且 pack_format > 0 時返回 true
     */
    bool process(ResourcePack& resourcePack);
}

// ============================================================================
// 非同步解析任務
// ============================================================================

/**
 * @brief LocalModParseTask - 非同步解析本地模組
 *
 * 在後台線程中解析模組元數據，不阻塞 UI。
 * 使用方式：建立後呼叫 start()，透過 succeeded()/failed()/finished()
 * 信號取得結果，再用 getResult() 取得解析出的 Mod。
 */
class LocalModParseTask : public QObject
{
    Q_OBJECT

public:
    explicit LocalModParseTask(const QFileInfo& modFile, QObject* parent = nullptr);

    /// 開始執行解析任務
    void start();

    /// 請求中止任務（下一次檢查點會停止）
    void abort();

    /// 返回解析結果（僅在 succeeded() 之後有效）
    Mod::Ptr getResult() const { return m_result; }

    /// 返回最後的錯誤訊息
    QString errorString() const { return m_errorString; }

signals:
    /// 解析成功信號
    void succeeded();

    /// 解析失敗信號
    void failed(const QString& reason);

    /// 完成信號（無論成功或失敗）
    void finished();

private:
    void doParseTask();

    QFileInfo m_modFile;
    Mod::Ptr m_result;
    QString m_errorString;
    bool m_aborted = false;
};

/**
 * @brief LocalResourcePackParseTask - 非同步解析本地資源包
 */
class LocalResourcePackParseTask : public QObject
{
    Q_OBJECT

public:
    explicit LocalResourcePackParseTask(const QFileInfo& packFile, QObject* parent = nullptr);

    /// 開始執行解析任務
    void start();

    /// 請求中止任務
    void abort();

    /// 返回解析結果（僅在 succeeded() 之後有效）
    ResourcePack::Ptr getResult() const { return m_result; }

    /// 返回最後的錯誤訊息
    QString errorString() const { return m_errorString; }

signals:
    /// 解析成功信號
    void succeeded();

    /// 解析失敗信號
    void failed(const QString& reason);

    /// 完成信號
    void finished();

private:
    void doParseTask();

    QFileInfo m_packFile;
    ResourcePack::Ptr m_result;
    QString m_errorString;
    bool m_aborted = false;
};
