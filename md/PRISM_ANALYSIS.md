# Prism Launcher 安裝系統分析

## 核心架構

### 1. 資源模型層（Resource Model Layer）

```
Resource (基類)
  ├─ Mod
  ├─ ResourcePack
  ├─ DataPack
  ├─ ShaderPack
  └─ TexturePack

ResourceType 列舉
  ├─ ZIPFILE       - ZIP 檔案
  ├─ SINGLEFILE    - 單個檔案
  ├─ FOLDER        - 資料夾
  ├─ LITEMOD       - LiteMod
  └─ UNKNOWN
```

### 2. 元數據管理（Metadata）

```
ModDetails (模組詳細資訊)
  ├─ name
  ├─ version
  ├─ description
  ├─ authors
  ├─ licenses
  ├─ homepage
  ├─ loaders (Fabric, Quilt, Forge, etc.)
  ├─ mcVersions (支援的 MC 版本)
  ├─ dependencies (依賴列表)
  └─ releaseType (Release, Beta, Alpha)

MetadataHandler
  ├─ 讀取 JSON/TOML 格式的元數據
  ├─ 解析不同 Loader 的格式
  └─ 快取機制
```

### 3. 解析任務層（Parse Task Layer）

```
LocalModParseTask
  ├─ ReadFabricModInfo()     解析 fabric.mod.json
  ├─ ReadQuiltModInfo()      解析 quilt.mod.json
  ├─ ReadForgeInfo()         解析 META-INF/MANIFEST.MF
  ├─ ReadLiteModInfo()       解析 litemod.json
  ├─ processZIP()            解壓並檢查內容
  └─ processIconPNG()        提取模組圖示

LocalDataPackParseTask    資料包解析（pack.mcmeta）
LocalResourcePackParseTask 資源包解析（pack.mcmeta）
LocalShaderPackParseTask   著色器包解析
```

### 4. 依賴解析層（Dependency Resolution）

```
GetModDependenciesTask
  ├─ getDependenciesForVersion()
  │  └─ 從元數據提取依賴列表
  ├─ prepareDependencyTask()
  │  └─ 為每個依賴建立下載任務
  ├─ getProjectInfoTask()
  │  └─ 從 API 取得模組完整資訊
  ├─ isLocalyInstalled()
  │  └─ 檢查是否已安裝
  └─ maybeInstalled()
     └─ 版本檢查

ModIndex
  ├─ 統一的依賴資訊結構
  └─ 支援多個來源（Modrinth, Curseforge, ATLauncher, FTB）
```

### 5. 資源文件夾模型（Folder Model）

```
ResourceFolderModel
  ├─ scan()              掃描文件夾
  ├─ update()            更新資源狀態
  ├─ disable()           禁用資源（.disabled 後綴）
  ├─ enable()            啟用資源
  ├─ deleteMod()         刪除資源
  └─ statusChanged()     signal - 狀態變化通知

ModFolderModel (extends ResourceFolderModel)
  └─ 特化於 Mod 管理
```

## 關鍵設計模式

### 1. 異步任務系統

```cpp
// 基於 Qt 的任務隊列
class Task : public QObject
{
    virtual void executeTask() = 0;
    signals:
        void succeeded();
        void failed(const QString& reason);
        void progress(qint64 current, qint64 total);
};

// 串聯任務
class SequentialTask : public Task
{
    QQueue<Task::Ptr> m_tasks;
};
```

### 2. 元數據快取機制

```cpp
// 讀取流程
1. 檢查快取
2. 如果無快取，讀取檔案
   a. 解壓 ZIP
   b. 尋找 metadata 檔案
   c. 解析 JSON/TOML
   d. 提取圖示
3. 儲存到快取
4. 返回結果
```

### 3. 依賴圖構建

```
mod A
  ├─ depends on: B (Fabric Loader)
  ├─ depends on: C (optional)
  └─ conflicts with: D

mod B
  └─ depends on: fabric-api

mod C
  └─ depends on: B
```

## 實裝要點

### 1. 資源掃描（Scanning）

```
掃描流程：
1. 遍歷文件夾中所有檔案
2. 根據副檔名判斷類型 (.jar, .zip, etc.)
3. 對每個資源執行 ParseTask
4. 建立內存模型
5. 通知 UI 更新
```

### 2. 依賴解析（Dependency Resolution）

```
流程：
1. 使用者選擇模組
2. 讀取模組的 metadata
3. 提取 dependencies 欄位
4. 查詢本地是否已安裝
5. 向 API 查詢缺失的依賴
6. 遞歸解析依賴的依賴（深度優先）
7. 檢測循環依賴和衝突
8. 生成安裝清單
```

### 3. 衝突檢測（Conflict Detection）

```
檢測條件：
1. 兩個模組的 loader 不相容
2. Mod A conflicts with Mod B
3. 同時依賴相同模組的不相容版本
```

### 4. 版本管理（Version Management）

```
比較邏輯：
1. Semantic Versioning (1.2.3)
2. 版本範圍 (>=1.0, <2.0)
3. 特定版本

支援來源：
- Modrinth API
- Curseforge API
- ATLauncher
- FTB Modpacks
```

## 跨平台 API 整合

```
ResourceAPI (抽象層)
  ├─ FlameAPI (Curseforge)
  ├─ ModrinthAPI
  ├─ ATLauncherAPI
  └─ FTBApi

每個 API 提供：
1. searchMods()
2. getMod()
3. getModVersions()
4. getLatestVersion()
5. getModInfo()
```

## 檔案格式支援

### Mod 元數據

```
Fabric:
  - fabric.mod.json (JSON)
  - 位置: JAR/fabric.mod.json

Quilt:
  - quilt.mod.json (JSON)
  - 位置: JAR/quilt.mod.json

Forge:
  - META-INF/MANIFEST.MF (properties)
  - 或 META-INF/mods.toml (TOML)

LiteMod:
  - litemod.json (JSON)
  - 位置: JAR 根目錄
```

### 資源包元數據

```
pack.mcmeta (JSON)
  ├─ pack
  │  ├─ pack_format (整數)
  │  └─ description (字符串)
  └─ (可選) 其他欄位

結構：
{
  "pack": {
    "pack_format": 12,
    "description": "My Resource Pack"
  }
}
```

## 移植要點

### 適合 MCServerManager 的部分：

1. ✅ **Resource 基類 + 子類**
   - Mod, ResourcePack, DataPack
   - 統一的界面和狀態管理

2. ✅ **元數據解析邏輯**
   - 各種 loader 格式的解析
   - 圖示提取
   - 快取機制

3. ✅ **資源文件夾掃描**
   - 增量更新
   - 狀態跟蹤

4. ✅ **依賴解析**
   - 遞歸解析
   - 衝突檢測

### 可能不需要的部分：

1. ❌ UI 相關（ModBrowserPage, ModModel 等）
   - MCServerManager 已有自己的 UI
2. ❌ Launcher 集成
   - MCServerManager 只管理伺服器端
3. ❌ 實例管理
   - 用伺服器目錄替代

## 核心文件清單

```
需要提取的核心文件：

launcher/minecraft/mod/
├─ Resource.h/cpp              資源基類
├─ Mod.h/cpp                   Mod 實現
├─ ModDetails.h                模組詳細資訊
├─ ResourcePack.h/cpp          資源包
├─ DataPack.h/cpp              資料包
├─ ResourceFolderModel.h/cpp    文件夾掃描模型
├─ MetadataHandler.h            元數據處理
└─ tasks/
   ├─ LocalModParseTask.h/cpp          模組解析
   ├─ LocalModParseTask.cpp (details)  (各 loader 格式)
   ├─ GetModDependenciesTask.h/cpp     依賴解析
   └─ ResourceFolderLoadTask.h/cpp     文件夾載入

launcher/modplatform/
├─ ModIndex.h                   依賴資訊結構
├─ ResourceAPI.h                API 抽象層
└─ (可選) flame, modrinth       具體 API 實現
```

## 性能考慮

1. **快取策略**：元數據用檔案快取避免重複解析
2. **異步操作**：掃描、下載、解析全部異步
3. **增量更新**：只更新變化的資源
4. **並行下載**：多個依賴並行下載

---

**建議移植策略**：
1. 先實裝基礎的 Resource + Mod/Pack 模型
2. 再加元數據解析 (各 loader 格式)
3. 最後實現依賴解析邏輯
4. 保留 Prism 的 API 抽象層設計，便於後續擴展

