# MCServerManager 新安裝系統實裝指南

## 📋 概述

本指南說明如何將 Prism Launcher 的成熟安裝邏輯集成到 MCServerManager。

### 改造架構

```
舊系統：
  ConsolePanel → AppendLine → 直接下載和複製

新系統：
  UI 選擇 → DependencyResolver → InstallPlan → InstallationManager → 執行安裝
                     ↓
              ModIndex + DependencyGraph
                     ↓
              ModUtils::process() 解析元數據
```

---

## 🏗️ 核心模組結構

### 層級 1：資源模型層（Resource Model Layer）

```
Resource (基類)
  ├─ Mod                    模組（.jar, .zip）
  ├─ ResourcePack           資源包（.zip）
  └─ DataPack               資料包（.zip）

檔案：MCServerManager_NewInstallSystem_Resource.h/cpp
```

**職責**：
- 代表磁盤上的資源檔案
- 管理啟用/禁用狀態
- 快速狀態查詢

### 層級 2：元數據解析層（Metadata Parsing Layer）

```
ModUtils              模組解析工具
  ├─ ReadFabricModInfo()
  ├─ ReadQuiltModInfo()
  ├─ ReadForgeInfo()
  ├─ ReadLiteModInfo()
  ├─ processZIP()
  └─ processIconPNG()

ResourcePackUtils     資源包解析工具
  ├─ readPackFormat()
  ├─ readPackDescription()
  └─ validate()

LocalModParseTask     非同步解析任務
LocalResourcePackParseTask

檔案：MCServerManager_NewInstallSystem_ParseTask.h/cpp
```

**職責**：
- 從各種 metadata 格式解析信息
- 提取圖示
- 驗證檔案完整性

### 層級 3：依賴解析層（Dependency Resolution Layer）

```
ModIndex              模組索引
  ├─ m_localMods      已安裝的模組
  └─ m_remoteMods     遠程模組信息

DependencyResolver    依賴解析器
  ├─ resolveDependencies()        單模組解析
  ├─ resolveDependenciesMultiple()多模組解析
  ├─ checkConflict()              衝突檢測
  └─ getInstallOrder()            生成安裝順序

DependencyGraph       依賴圖
  ├─ allDependencies  所有依賴
  ├─ conflicts        衝突列表
  └─ cycles           循環依賴

InstallPlan           安裝計劃
  ├─ toInstall        要安裝的模組
  ├─ toUpdate         要更新的模組
  └─ warnings         衝突警告

檔案：MCServerManager_NewInstallSystem_DependencyResolver.h/cpp
```

**職責**：
- 構建模組索引
- 遞歸解析依賴
- 檢測衝突和循環依賴
- 生成安裝順序

### 層級 4：安裝管理層（Installation Management Layer）

```
InstallationManager
  ├─ createInstallPlan()     建立計劃
  ├─ executeInstallPlan()    執行計劃
  └─ validateInstallation()  驗證完整性

檔案：MCServerManager_NewInstallSystem_DependencyResolver.h（或分離檔案）
```

**職責**：
- 協調下載
- 管理安裝流程
- 驗證完整性

---

## 📝 實裝步驟

### 第 1 步：建立資源模型層（1-2 天）

**檔案創建**：
- `src/install/Resource.h/cpp`
- `src/install/Mod.h/cpp`
- `src/install/ResourcePack.h/cpp`

**實裝要點**：
1. `Resource` 基類
   - 檔案信息封裝（路徑、大小、修改時間）
   - 啟用/禁用邏輯（通過 .disabled 後綴）
   - 資源類型偵測

2. `Mod` 子類
   - 模組詳細信息結構 (`ModDetails`)
   - 圖示快取機制
   - 版本/加載器信息

3. `ResourcePack` / `DataPack` 子類
   - Pack Format 版本管理
   - 驗證邏輯

**測試**：
```cpp
// 檢查檔案讀取
Mod mod(QFileInfo("path/to/mod.jar"));
ASSERT_EQ(mod.fileName(), "mod.jar");
ASSERT_TRUE(mod.enabled());

// 測試啟用/禁用
mod.setEnabled(false);
ASSERT_EQ(mod.fileName(), "mod.jar.disabled");
```

---

### 第 2 步：實裝元數據解析層（2-3 天）

**檔案創建**：
- `src/install/ModParser.h/cpp`
- `src/install/ResourcePackParser.h/cpp`
- `src/install/ParseTask.h/cpp`

**實裝順序**：

#### 2.1 Metadata 讀取工具

```cpp
// ModUtils::ReadFabricModInfo()
// 解析 fabric.mod.json
ModDetails details;
QJsonObject json = QJsonDocument::fromJson(contents).object();

details.name = json["name"].toString();
details.version = json["version"].toString();
details.description = json["description"].toString();
// ... 其他字段

return details;
```

#### 2.2 ZIP 檔案處理

```cpp
// ModUtils::processZIP()
// 解壓並查找 metadata

QuaZip zip(modPath);
zip.open(QuaZip::mdUnzip);

// 遍歷檔案，尋找 metadata
for (const QString& filename : zip.getFileNameList()) {
    if (filename == "fabric.mod.json") {
        // 讀取並解析
        QuaZipFile file(&zip);
        // ... 解析
    }
}
```

#### 2.3 非同步解析任務

```cpp
// LocalModParseTask::executeTask()
void LocalModParseTask::doParseTask() {
    try {
        ModDetails details;
        
        if (m_type == ResourceType::ZIPFILE) {
            details = ModUtils::processZIP(...);
        } else if (m_type == ResourceType::LITEMOD) {
            details = ModUtils::processLitemod(...);
        }
        
        m_result->details = details;
        m_successful = true;
        emit succeeded();
    } catch (const std::exception& e) {
        m_errorString = e.what();
        emit failed(m_errorString);
    }
    
    emit finished();
}
```

**測試**：
```cpp
// 測試 Fabric 模組解析
QByteArray fabricJson = R"({
    "schemaVersion": 1,
    "id": "test-mod",
    "version": "1.0.0",
    "name": "Test Mod",
    "description": "A test mod"
})";

ModDetails details = ModUtils::ReadFabricModInfo(fabricJson);
ASSERT_EQ(details.name, "Test Mod");
ASSERT_EQ(details.modId, "test-mod");
```

---

### 第 3 步：實裝依賴解析層（3-4 天）

**檔案創建**：
- `src/install/ModIndex.h/cpp`
- `src/install/DependencyResolver.h/cpp`

**實裝順序**：

#### 3.1 模組索引

```cpp
// ModIndex::addInstalledMod()
void ModIndex::addInstalledMod(const Mod::Ptr& mod) {
    QString modId = mod->modId();
    if (!modId.isEmpty()) {
        m_localMods[modId] = mod;
    }
}

// ModIndex::isInstalled()
bool ModIndex::isInstalled(const QString& modId) const {
    return m_localMods.contains(modId);
}
```

#### 3.2 版本比較邏輯

```cpp
// Semantic Versioning 比較
int compareVersions(const QString& v1, const QString& v2) {
    QStringList parts1 = v1.split('.');
    QStringList parts2 = v2.split('.');
    
    int size = qMax(parts1.size(), parts2.size());
    
    for (int i = 0; i < size; ++i) {
        int p1 = (i < parts1.size()) ? parts1[i].toInt() : 0;
        int p2 = (i < parts2.size()) ? parts2[i].toInt() : 0;
        
        if (p1 != p2) return p1 - p2;
    }
    
    return 0;
}
```

#### 3.3 衝突檢測

```cpp
// DependencyResolver::checkConflict()
bool DependencyResolver::checkConflict(
    const Mod::Ptr& mod1,
    const Mod::Ptr& mod2) const
{
    // 檢查 mod1 是否聲稱與 mod2 衝突
    if (mod1->details().conflicts.contains(mod2->modId())) {
        return true;
    }
    
    // 檢查加載器相容性
    if (!mod1->loaders().isEmpty() && !mod2->loaders().isEmpty()) {
        QStringList loaders1 = mod1->loaders().split(", ");
        QStringList loaders2 = mod2->loaders().split(", ");
        
        // 檢查是否有共同的加載器
        bool hasCommon = false;
        for (const auto& l1 : loaders1) {
            if (loaders2.contains(l1)) {
                hasCommon = true;
                break;
            }
        }
        
        if (!hasCommon) return true;  // 沒有共同加載器 = 衝突
    }
    
    return false;
}
```

#### 3.4 遞歸依賴解析

```cpp
// DependencyResolver::resolveRecursive()
DependencyGraph DependencyResolver::resolveRecursive(
    const Mod::Ptr& mod,
    int depth,
    int maxDepth,
    QSet<QString>& visited,
    QSet<QString>& recursionStack)
{
    DependencyGraph graph;
    graph.root = std::make_shared<ResolvedPackage>();
    
    if (depth > maxDepth) {
        m_lastError = "達到最大遞歸深度";
        return graph;
    }
    
    QString modId = mod->modId();
    
    // 檢查循環依賴
    if (recursionStack.contains(modId)) {
        graph.cycles.append(QStringList() << modId);
        return graph;
    }
    
    // 標記為已訪問
    if (visited.contains(modId)) {
        return graph;  // 已解析過，跳過
    }
    
    visited.insert(modId);
    recursionStack.insert(modId);
    
    // 解析 dependencies
    for (const auto& depId : mod->dependencies()) {
        Mod::Ptr depMod = m_index->findLocalMod(depId);
        
        if (!depMod && m_index) {
            auto remotePkg = m_index->findRemoteMod(depId);
            // 需要下載遠程模組信息
        }
        
        if (depMod) {
            auto subGraph = resolveRecursive(
                depMod, depth + 1, maxDepth, visited, recursionStack);
            
            // 合併子圖
            graph.allDependencies.append(subGraph.root);
            graph.allDependencies.append(subGraph.allDependencies);
        }
    }
    
    recursionStack.remove(modId);
    return graph;
}
```

**測試**：
```cpp
// 測試衝突檢測
Mod mod1(...), mod2(...);
DependencyResolver resolver;
ASSERT_TRUE(resolver.checkConflict(&mod1, &mod2));

// 測試版本比較
ASSERT_LT(compareVersions("1.0.0", "2.0.0"), 0);
ASSERT_EQ(compareVersions("1.0.0", "1.0.0"), 0);
```

---

### 第 4 步：實裝安裝管理層（2-3 天）

**檔案創建**：
- `src/install/InstallationManager.h/cpp`

**實裝要點**：

```cpp
// InstallationManager::executeInstallPlan()
bool InstallationManager::executeInstallPlan(const InstallPlan& plan) {
    emit installProgress(0, plan.toInstall.size(), "開始安裝");
    
    for (int i = 0; i < plan.toInstall.size(); ++i) {
        const auto& pkg = plan.toInstall[i];
        
        emit installProgress(i, plan.toInstall.size(), pkg->name);
        
        // 1. 下載
        if (!downloadMod(pkg)) {
            emit installationComplete(false, "下載失敗: " + pkg->name);
            return false;
        }
        
        // 2. 驗證
        if (!verifyMod(pkg)) {
            emit installationComplete(false, "驗證失敗: " + pkg->name);
            return false;
        }
        
        // 3. 複製到安裝目錄
        if (!installMod(pkg)) {
            emit installationComplete(false, "安裝失敗: " + pkg->name);
            return false;
        }
    }
    
    emit installationComplete(true, "安裝完成");
    return true;
}
```

---

## 🔌 與現有系統集成

### UI 集成

```cpp
// ContentBrowserPage 改為使用新系統

void ContentBrowserPage::onBulkImport() {
    QStringList files = QFileDialog::getOpenFileNames(
        this, "選擇模組", QDir::homePath(), "模組 (*.jar *.zip)"
    );
    
    // 建立 Mod 對象
    QList<Mod::Ptr> selectedMods;
    for (const auto& file : files) {
        auto mod = std::make_shared<Mod>(QFileInfo(file));
        
        // 解析元數據
        auto parseTask = new LocalModParseTask(
            0, ResourceType::ZIPFILE, QFileInfo(file));
        
        connect(parseTask, &LocalModParseTask::succeeded, this, [&]() {
            auto details = parseTask->result()->details;
            mod->setDetails(details);
            selectedMods.append(mod);
        });
        
        parseTask->start();
    }
    
    // 解析依賴
    DependencyResolver resolver;
    resolver.setModIndex(m_modIndex);
    
    auto graph = resolver.resolveDependenciesMultiple(selectedMods);
    
    if (graph.hasConflicts()) {
        // 顯示衝突警告
        showConflictDialog(graph.conflicts);
    }
    
    // 建立安裝計劃
    InstallationManager manager;
    manager.setInstallDirectory(m_serverDir + "/mods");
    
    auto plan = manager.createInstallPlan(selectedMods);
    
    // 執行安裝
    connect(&manager, &InstallationManager::installProgress,
            this, &ContentBrowserPage::updateProgressBar);
    
    manager.executeInstallPlan(plan);
}
```

### 伺服器啟動時驗證

```cpp
// MainWindow::onStartServer()

void MainWindow::onStartServer(const QString& serverId) {
    // 驗證模組完整性
    InstallationManager manager;
    manager.setInstallDirectory(serverPath + "/mods");
    
    auto missing = manager.validateInstallation(serverPath + "/mods");
    
    if (!missing.isEmpty()) {
        QMessageBox::warning(
            this, "缺失模組",
            "以下模組缺失或損壞，建議重新安裝：\n" +
            missing.join("\n")
        );
    }
    
    // 繼續啟動伺服器
    m_procManager->start(serverId);
}
```

---

## 📊 遷移清單

| 步驟 | 檔案 | 耗時 | 優先級 |
|-----|------|------|--------|
| 1 | Resource/Mod/Pack | 1-2 天 | ⭐⭐⭐ |
| 2 | ModParser/ParseTask | 2-3 天 | ⭐⭐⭐ |
| 3 | DependencyResolver | 3-4 天 | ⭐⭐⭐ |
| 4 | InstallationManager | 2-3 天 | ⭐⭐⭐ |
| 5 | UI 集成 | 1-2 天 | ⭐⭐ |
| 6 | 測試與調試 | 2-3 天 | ⭐⭐ |

**總耗時**：~2-3 周

---

## 🧪 測試計劃

### 單元測試

```cpp
// test/test_resource_model.cpp
TEST(ResourceModel, ModLoading) {
    Mod mod(QFileInfo("test/fixtures/test-mod.jar"));
    ASSERT_EQ(mod.name(), "Test Mod");
    ASSERT_TRUE(mod.valid());
}

// test/test_dependency_resolver.cpp
TEST(DependencyResolver, BasicResolving) {
    DependencyResolver resolver;
    
    auto mod1 = createTestMod("mod1", {"mod2"});
    auto mod2 = createTestMod("mod2", {});
    
    auto graph = resolver.resolveDependencies(mod1);
    ASSERT_EQ(graph.allDependencies.size(), 1);
}

TEST(DependencyResolver, ConflictDetection) {
    DependencyResolver resolver;
    
    auto mod1 = createTestMod("fabric-mod", "fabric");
    auto mod2 = createTestMod("forge-mod", "forge");
    
    ASSERT_TRUE(resolver.checkConflict(mod1, mod2));
}
```

### 集成測試

1. 掃描模組資料夾
2. 解析所有模組的元數據
3. 解析複雜的依賴樹
4. 執行完整的安裝流程

---

## ✅ 完成標準

- [ ] 所有核心類實裝完成
- [ ] 單元測試覆蓋 > 80%
- [ ] 集成測試通過
- [ ] UI 正確顯示依賴和衝突
- [ ] 性能測試（掃描 1000+ 模組 < 5 秒）
- [ ] 文檔完成

---

**預計時程**：8 月中旬 - 9 月初（2-3 周）

