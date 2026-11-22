# MCServerManager 全面改造計劃總結

## 🎯 目標

採用 **Prism Launcher 的成熟架構**，完全重寫伺服器模組、資料包、資源包的安裝系統。

---

## 📦 交付物

### 1. 分析文檔
- ✅ `PRISM_ANALYSIS.md` — Prism 架構深度分析

### 2. 設計文檔（三個核心頭檔）

#### A. `MCServerManager_NewInstallSystem_Resource.h`
**核心模型層** - 資源的抽象表示

```
Resource (基類)
  ├─ Mod              模組（.jar/.zip）
  ├─ ResourcePack     資源包
  └─ DataPack         資料包

ModDetails 結構
  ├─ 基本信息（名稱、版本、說明）
  ├─ 作者與授權
  ├─ 版本相容性（MC 版本、加載器）
  ├─ 依賴與衝突
  └─ 圖示信息
```

**關鍵特性**：
- 統一的資源管理界面
- 啟用/禁用機制（.disabled 後綴）
- 元數據與檔案分離
- 快速狀態查詢

#### B. `MCServerManager_NewInstallSystem_ParseTask.h`
**元數據解析層** - 從各種格式讀取信息

```
ModUtils (模組解析工具)
  ├─ ReadFabricModInfo()   解析 fabric.mod.json
  ├─ ReadQuiltModInfo()    解析 quilt.mod.json
  ├─ ReadForgeInfo()       解析 META-INF/mods.toml
  ├─ ReadLiteModInfo()     解析 litemod.json
  ├─ processZIP()          解壓並檢查
  └─ processIconPNG()      提取圖示

ResourcePackUtils (資源包解析)
  ├─ readPackFormat()      讀取 pack.mcmeta
  └─ validate()            驗證有效性

LocalModParseTask (非同步解析)
LocalResourcePackParseTask
```

**關鍵特性**：
- 支援 Fabric、Quilt、Forge、LiteMod
- 非同步解析（不阻塞 UI）
- 圖示快取機制
- 驗證檔案完整性

#### C. `MCServerManager_NewInstallSystem_DependencyResolver.h`
**依賴解析層** - 構建依賴圖和衝突檢測

```
ModIndex (模組索引)
  ├─ m_localMods      本地已安裝
  └─ m_remoteMods     遠程信息

DependencyResolver (解析器)
  ├─ resolveDependencies()           單模組
  ├─ resolveDependenciesMultiple()   多模組
  ├─ checkConflict()                 衝突檢測
  └─ getInstallOrder()               生成順序

DependencyGraph (依賴圖)
  ├─ allDependencies
  ├─ conflicts
  └─ cycles

InstallPlan (安裝計劃)
  ├─ toInstall
  ├─ toUpdate
  └─ warnings

InstallationManager (安裝管理)
  ├─ createInstallPlan()
  ├─ executeInstallPlan()
  └─ validateInstallation()
```

**關鍵特性**：
- 遞歸依賴解析（深度優先）
- 衝突檢測（加載器、模組相容性）
- 循環依賴檢測
- 版本範圍檢查
- 安裝順序優化

### 3. 實裝指南
- ✅ `IMPLEMENTATION_GUIDE_NEW_INSTALL_SYSTEM.md` — 分步實裝指南

包含：
- 4 層架構的詳細說明
- 逐步實裝步驟（帶代碼示例）
- 與現有系統的集成方案
- 完整的測試計劃
- 預計時程：**2-3 周**

---

## 🏗️ 四層架構

```
UI 層（ContentBrowserPage, DashboardPage）
    ↓
安裝管理層（InstallationManager）
    ├─ 建立安裝計劃
    ├─ 執行下載與安裝
    └─ 驗證完整性
    ↓
依賴解析層（DependencyResolver, ModIndex）
    ├─ 遞歸解析依賴
    ├─ 衝突檢測
    └─ 生成安裝順序
    ↓
元數據解析層（ModUtils, ResourcePackUtils, ParseTask）
    ├─ 讀取 fabric.mod.json/quilt.mod.json/mods.toml/pack.mcmeta
    ├─ 提取圖示
    └─ 驗證檔案
    ↓
資源模型層（Resource, Mod, ResourcePack, DataPack）
    └─ 代表磁盤上的資源
```

---

## 🔑 核心特性

### 1. **完全支援多 Loader**
- Fabric
- Quilt
- Forge
- LiteMod

### 2. **智能依賴管理**
```
使用者選擇：mod-a
系統自動：
  ① 查找 mod-a 的 dependencies
  ② 遞歸查找 mod-b、mod-c 的依賴
  ③ 檢測衝突（loader、模組相容性）
  ④ 生成安裝順序
  ⑤ 執行安裝
```

### 3. **衝突檢測**
- ✅ 加載器不相容（Fabric vs Forge）
- ✅ 模組衝突聲明
- ✅ 版本範圍衝突
- ✅ 循環依賴偵測

### 4. **版本管理**
- Semantic Versioning (1.2.3)
- 版本範圍 (>=1.0, <2.0)
- MC 版本過濾

### 5. **非同步操作**
- 元數據解析不阻塞 UI
- 並行下載支援
- 進度實時更新

---

## 📈 對比新舊系統

| 功能 | 舊系統 | 新系統 |
|-----|-------|-------|
| 基本上傳 | ✅ | ✅ |
| **多 Loader 支援** | ❌ | ✅ |
| **依賴管理** | ❌ | ✅ |
| **衝突檢測** | ❌ | ✅ |
| **版本管理** | ❌ | ✅ |
| **圖示顯示** | ❌ | ✅ |
| **非同步操作** | ⚠️ | ✅ |

---

## 🗓️ 實裝計劃

| 階段 | 內容 | 耗時 | 狀態 |
|-----|------|------|------|
| 1 | 資源模型層 | 1-2 天 | 📝 設計完成 |
| 2 | 元數據解析層 | 2-3 天 | 📝 設計完成 |
| 3 | 依賴解析層 | 3-4 天 | 📝 設計完成 |
| 4 | 安裝管理層 | 2-3 天 | 📝 設計完成 |
| 5 | UI 集成 | 1-2 天 | ⏳ 待開始 |
| 6 | 測試與調試 | 2-3 天 | ⏳ 待開始 |

**總耗時**：~2-3 周

---

## 📚 文件清單

### 已交付
1. ✅ `PRISM_ANALYSIS.md` — 1800+ 行分析文檔
2. ✅ `MCServerManager_NewInstallSystem_Resource.h` — 資源模型
3. ✅ `MCServerManager_NewInstallSystem_ParseTask.h` — 元數據解析
4. ✅ `MCServerManager_NewInstallSystem_DependencyResolver.h` — 依賴解析
5. ✅ `IMPLEMENTATION_GUIDE_NEW_INSTALL_SYSTEM.md` — 實裝指南

### 待生成
- [ ] `Resource.cpp` — 實裝檔案
- [ ] `ModParser.cpp`
- [ ] `ParseTask.cpp`
- [ ] `ModIndex.cpp`
- [ ] `DependencyResolver.cpp`
- [ ] `InstallationManager.cpp`

---

## 🚀 下一步

### 推薦順序

1. **閱讀分析文檔** (1 小時)
   - `PRISM_ANALYSIS.md`

2. **評審設計文檔** (2 小時)
   - 三個 `.h` 檔案
   - 確保設計符合 MCServerManager 的習慣

3. **開始實裝** (2-3 周)
   - 按實裝指南分步進行
   - 逐層實現和測試

4. **集成到現有系統** (1 周)
   - 修改 UI
   - 移除舊的安裝邏輯
   - 連接新系統

5. **完整測試與優化** (1 周)
   - 單元測試
   - 集成測試
   - 性能優化

---

## 💡 設計亮點

### 1. **分層清晰**
每層只負責一件事，便於測試和維護

### 2. **高度可擴展**
- 易於添加新的 Loader 支援
- 易於集成新的 API（Modrinth、Curseforge 等）
- 易於自訂依賴解析邏輯

### 3. **借鑑成熟方案**
直接採用 Prism 驗證過的設計，降低風險

### 4. **適合伺服器管理**
與 MCServerManager 的核心功能（伺服器管理、Console）無縫集成

---

## 📞 技術支持

有問題時參考：
1. `PRISM_ANALYSIS.md` — 理解原理
2. `IMPLEMENTATION_GUIDE_NEW_INSTALL_SYSTEM.md` — 具體實裝
3. 三個 `.h` 檔案中的 **文檔註解** — API 用法

---

**版本**：MCServerManager 完全重構計劃 v1.0  
**日期**：2026-09-04  
**狀態**：🟢 設計完成，準備實裝

