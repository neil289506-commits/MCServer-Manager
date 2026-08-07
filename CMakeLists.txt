cmake_minimum_required(VERSION 3.20)
project(MCServerManager VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

if(MSVC)
    add_compile_options(/utf-8)  # 確保中文字串在 MSVC 下正確編譯
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Widgets Network Concurrent)
find_package(QuaZip-Qt6 REQUIRED)   # vcpkg install quazip[qt6]:x64-windows

# ---------------------------------------------------------------------------
# Core (無 UI 依賴的邏輯層：路徑管理、Jar 偵測、行程管理、設定檔解析)
# ---------------------------------------------------------------------------
set(CORE_SOURCES
    src/core/ServerInstance.h
    src/core/ServerDirectoryManager.h
    src/core/ServerDirectoryManager.cpp
    src/core/JarDetector.h
    src/core/JarDetector.cpp
    src/core/ServerProcessManager.h
    src/core/ServerProcessManager.cpp
    src/core/PropertiesFile.h
    src/core/PropertiesFile.cpp
    src/core/BackupManager.h
    src/core/BackupManager.cpp
    src/core/PerformanceMonitor.h
    src/core/PerformanceMonitor.cpp
)

# ---------------------------------------------------------------------------
# Installer（沿用自 MCModloaderInstaller 的 VersionFetcher/InstallerWorker，
# 新增 PaperPurpurDownloader 補上 Paper/Purpur）
# ---------------------------------------------------------------------------
set(INSTALLER_SOURCES
    src/installer/VersionFetcher.h
    src/installer/VersionFetcher.cpp
    src/installer/InstallerWorker.h
    src/installer/InstallerWorker.cpp
    src/installer/PaperPurpurDownloader.h
    src/installer/PaperPurpurDownloader.cpp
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
)

set(APP_SOURCES
    src/main.cpp
    src/MainWindow.h
    src/MainWindow.cpp
    src/ModloaderInfo.h
)

if(WIN32)
    list(APPEND APP_SOURCES resources/app.rc)
endif()

add_executable(MCServerManager WIN32
    ${APP_SOURCES}
    ${CORE_SOURCES}
    ${INSTALLER_SOURCES}
    ${NETWORK_SOURCES}
    ${UI_SOURCES}
    resources/resources.qrc
    resources/resources.rc
)

target_include_directories(MCServerManager PRIVATE src)

target_link_libraries(MCServerManager PRIVATE
    Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Network Qt6::Concurrent
    QuaZip::QuaZip
)

set_target_properties(MCServerManager PROPERTIES WIN32_EXECUTABLE TRUE)

install(TARGETS MCServerManager RUNTIME DESTINATION bin)

message(STATUS "==============================================")
message(STATUS "  MCServerManager ${PROJECT_VERSION}")
message(STATUS "  Qt: ${Qt6_VERSION}")
message(STATUS "==============================================")
