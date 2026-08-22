# MC Server Manager

免費開源的 Minecraft Java 伺服器一站式管理系統（本地版 Aternos）。
Qt 6.11.0 + MSVC2022 + CMake，架構詳見下方「模組總覽」。

## 建置需求

- Qt 6.11.0（MSVC2022 64-bit kit）
- CMake ≥ 3.20
- vcpkg（用來裝 QuaZip）

```powershell
vcpkg install quazip[qt6]:x64-windows
cmake -B build -S . -G "Visual Studio 18 2026" -A x64 `
    -DCMAKE_TOOLCHAIN_FILE=<vcpkg根目錄>/scripts/buildsystems/vcpkg.cmake `
    -DCMAKE_PREFIX_PATH=<Qt安裝路徑>/6.11.0/msvc2022_64
cmake --build build --config Release
```

## 需要你補上的資源檔（目前是佔位檔，不影響編譯）

- `resources/fonts/msjh.ttf` — 目前是 0 byte 佔位檔，請替換成正式的微軟正黑體檔案
  （你先前的 Rust driver 工具已經內嵌過同一顆字型，可直接複製過來）。
- `resources/icons/*.png` — 目前是程式產生的純色圓點佔位圖示，之後可換成正式的
  Vanilla/Fabric/Forge/... 官方圖示（注意各專案的圖示授權條款）。
- `resources/app.rc` 底部的 `app.ico` — 目前註解掉，補上圖示後取消註解即可。

## 模組總覽

```
src/
├── main.cpp / MainWindow.*          # 進入點、整體排版（Sidebar + Dashboard/Console/Properties）
├── ModloaderInfo.h                  # 從既有 MCModloaderInstaller 擴充：新增 Paper/Purpur/Spigot/Bukkit
├── core/                            # 無 UI 依賴的邏輯層
│   ├── ServerInstance.h             # 單一伺服器的資料結構 + 強制路徑規則
│   ├── ServerDirectoryManager.*     # 建立/掃描伺服器資料夾，強制規範路徑
│   ├── JarDetector.*                # ★ 從 mc_jar_inspector (Rust) 完整移植的自動偵測邏輯
│   ├── ServerProcessManager.*       # QProcess 管理多伺服器背景行程 + 即時 log
│   └── PropertiesFile.*             # server.properties 讀寫（保留註解與順序）
├── network/
│   ├── ModrinthApi.*                # 完整可用：搜尋 mod、取得下載連結
│   ├── CurseForgeApi.*              # 骨架，待你申請 API Key 後填入 setApiKey()
│   └── ModpackImporter.*            # .mrpack 解析 + overrides 解壓 + 逐檔下載
└── ui/
    ├── SidebarWidget.*              # 左側導航（伺服器清單 + 新增按鈕）
    ├── DashboardPage.*              # 伺服器狀態卡片、啟停、複製 IP
    ├── ConsolePanel.*               # 即時 Console 面板 + 命令輸入
    ├── PropertiesEditorPage.*       # server.properties 表單編輯
    └── CreateServerWizard.*         # 建立新伺服器精靈
```

## 目錄規範（強制）

```
<安裝根目錄>\server\<載入器類型>\<載入器版本>\<遊戲版本>\<伺服器名稱>\
例：C:\Users\Neil\Documents\MCServerManager\server\Fabric\0.15.11\1.20.4\我的生存伺服器\
```

`ServerDirectoryManager::scanServers()` 會依此路徑結構反推 loader/版本/名稱；
若路徑資訊不完整（例如手動搬進來的資料夾），會用 `JarDetector` 讀取 jar 內容補齊