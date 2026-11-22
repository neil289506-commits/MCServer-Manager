# MC Server Manager CMake 組態檔（含嵌套 ZIP 解壓功能）
# 編譯前確認已更新以下項目：
#   - src/utils/NestedZipExtractor.h/cpp (新增)
#   - src/ui/ContentBrowserPage.cpp (已更新 onBulkImport)
#   - src/core/WorldManager.cpp (已更新 findWorldFolderInZip)

cmake_minimum_required(VERSION 3.16)
project(MCServerManager)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# 使用 MSVC 相對路徑
if(MSVC)
    add_definitions(-D_CRT_SECURE_NO_WARNINGS)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent)

# ---------------------------------------------------------------------------
# Third-party libraries
# ---------------------------------------------------------------------------

# QuaZip (含 Zlib)
find_package(QuaZip NAMES QuaZip-Qt6 REQUIRED)

# OpenSSL
set(OPENSSL_ROOT_DIR "${CMAKE_SOURCE_DIR}/third_party/openssl")
find_package(OpenSSL REQUIRED)

# ---------------------------------------------------------------------------
# Core Logic（伺服器管理核心邏輯）
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/ModloaderInfo.h
    src/core/ServerDirectoryManager.h
    src/core/ServerDirectoryManager.cpp
    src/core/ServerInstance.h
    src/core/ServerProcessManager.h
    src/core/ServerProcessManager.cpp
    src/core/PropertiesFile.h
    src/core/PropertiesFile.cpp
    src/core/JarDetector.h
    src/core/JarDetector.cpp
    src/core/WorldManager.h
    src/core/WorldManager.cpp
    src/core/BackupManager.h
    src/core/BackupManager.cpp
    src/core/PerformanceMonitor.h
    src/core/PerformanceMonitor.cpp
    src/core/ResourceGuard.h
    src/core/ResourceGuard.cpp
)

# ---------------------------------------------------------------------------
# Security（安全性－加密、金鑰管理）
# ---------------------------------------------------------------------------
set(SECURITY_SOURCES
    src/security/RsaCrypto.h
    src/security/RsaCrypto.cpp
    src/security/DpapiProtector.h
    src/security/DpapiProtector.cpp
    src/security/RegistryKeyStore.h
    src/security/RegistryKeyStore.cpp
    src/security/KeyPathGenerator.h
    src/security/KeyPathGenerator.cpp
    src/security/CurseForgeSecureStorage.h
    src/security/CurseForgeSecureStorage.cpp
)

# ---------------------------------------------------------------------------
# Installer（安裝器工作流程）
# ---------------------------------------------------------------------------
set(INSTALLER_SOURCES
    src/installer/VersionFetcher.h
    src/installer/VersionFetcher.cpp
    src/installer/InstallerWorker.h
    src/installer/InstallerWorker.cpp
    src/installer/PaperPurpurDownloader.h
    src/installer/PaperPurpurDownloader.cpp
    src/installer/SpigotBuildToolsRunner.h
    src/installer/SpigotBuildToolsRunner.cpp
)

# ---------------------------------------------------------------------------
# Network (Modrinth / CurseForge / 整合包匯入)
# ---------------------------------------------------------------------------
set(NETWORK_SOURCES
    src/network/ModrinthApi.h
    src/network/ModrinthApi.cpp
    src/network/CurseForgeApi.h
    src/network/CurseForgeApi.cpp
    src/network/ModpackImporter.h
    src/network/ModpackImporter.cpp
    src/network/TailscaleHelper.h
    src/network/TailscaleHelper.cpp
)

# ---------------------------------------------------------------------------
# Internationalization (i18n) - 多語言支援
# ---------------------------------------------------------------------------
set(I18N_SOURCES
    src/i18n/LanguageManager.h
    src/i18n/LanguageManager.cpp
)

# ---------------------------------------------------------------------------
# Utilities（工具函式庫） — 新增：嵌套 ZIP 解壓

# ---------------------------------------------------------------------------
# New Installation System（新安裝系統 - 基於 Prism Launcher）
# Layer 1: Resource Model | Layer 2: Metadata Parsing
# Layer 3: Dependency Resolution | Layer 4: Installation Manager
# ---------------------------------------------------------------------------
set(INSTALL_SYSTEM_SOURCES
    src/install/MCServerManager_NewInstallSystem_Resource.h
    src/install/MCServerManager_NewInstallSystem_Resource.cpp
    src/install/MCServerManager_NewInstallSystem_ParseTask.h
    src/install/MCServerManager_NewInstallSystem_ParseTask.cpp
    src/install/MCServerManager_NewInstallSystem_DependencyResolver.h
    src/install/MCServerManager_NewInstallSystem_DependencyResolver.cpp
)
# ---------------------------------------------------------------------------
set(UTILS_SOURCES
    src/utils/NestedZipExtractor.h
    src/utils/NestedZipExtractor.cpp
)

# ---------------------------------------------------------------------------
# UI
# ---------------------------------------------------------------------------
set(UI_SOURCES
    src/ui/SidebarWidget.h
    src/ui/SidebarWidget.cpp
    src/ui/DashboardPage.h
    src/ui/DashboardPage.cpp
    src/ui/ConsolePanel.h
    src/ui/ConsolePanel.cpp
    src/ui/EulaDialog.h
    src/ui/EulaDialog.cpp
    src/ui/CreateServerWizard.h
    src/ui/CreateServerWizard.cpp
    src/ui/PropertiesEditorPage.h
    src/ui/PropertiesEditorPage.cpp
    src/ui/ContentBrowserPage.h
    src/ui/ContentBrowserPage.cpp
    src/ui/PlayerManagementPage.h
    src/ui/PlayerManagementPage.cpp
    src/ui/BackupManagerPage.h
    src/ui/BackupManagerPage.cpp
    src/ui/PerformanceMonitorPage.h
    src/ui/PerformanceMonitorPage.cpp
    src/ui/WorldManagementPage.h
    src/ui/WorldManagementPage.cpp
    src/ui/BanListPage.h
    src/ui/BanListPage.cpp
    src/ui/SettingsDialog.h
    src/ui/SettingsDialog.cpp
    src/ui/ModBrowserPage.h
    src/ui/ModBrowserPage.cpp
)

set(APP_SOURCES
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/ModloaderInfo.h
    src/SplashScreen.h
    src/SplashScreen.cpp
    src/ui/ButtonAnimator.h
    src/ui/ButtonAnimator.cpp
    src/ui/NativeBackdrop.h
    src/ui/NativeBackdrop.cpp
)

if(WIN32)
    list(APPEND APP_SOURCES resources/app.rc)
endif()

add_executable(MCServerManager WIN32
    ${APP_SOURCES}
    ${CORE_SOURCES}
    ${SECURITY_SOURCES}
    ${INSTALLER_SOURCES}
    ${NETWORK_SOURCES}
    ${UI_SOURCES}
    ${I18N_SOURCES}
    ${INSTALL_SYSTEM_SOURCES}
    ${UTILS_SOURCES}
    resources/resources.qrc
)

target_include_directories(MCServerManager PRIVATE
    src
    third_party/openssl/include
)

target_link_libraries(MCServerManager PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Concurrent
    QuaZip::QuaZip
    "${CMAKE_SOURCE_DIR}/third_party/openssl/lib/libssl.lib"
    "${CMAKE_SOURCE_DIR}/third_party/openssl/lib/libcrypto.lib"
    ws2_32   # OpenSSL 在 Windows 上依賴 Winsock（BIO socket 相關符號）
    crypt32  # Windows DPAPI
    advapi32 # Registry API
    dwmapi   # Windows DWM（毛玻璃）
    shell32  # Shell 操作（開啟資料夾等）
    user32   # Window 管理
)

# ============================================================================
# 安裝設定（可選）
# ============================================================================

# 執行檔
install(TARGETS MCServerManager RUNTIME DESTINATION .)

# 資源檔與依賴
install(FILES
    "resources/fonts/NotoSansTC-Regular.ttf"
    DESTINATION .)
install(DIRECTORY
    "resources/icons"
    "resources/translations"
    DESTINATION .)

# 第三方執行檔
install(FILES
    "DisableRevoke.exe"
    DESTINATION .)
install(DIRECTORY
    "RSA"
    DESTINATION .)
