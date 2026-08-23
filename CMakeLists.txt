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
    src/core/ResourceGuard.h
    src/core/ResourceGuard.cpp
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
    src/core/WorldManager.h
    src/core/WorldManager.cpp
)

# ---------------------------------------------------------------------------
# Security（CurseForge API Key 的 RSA+AES 混合加密儲存）
# ---------------------------------------------------------------------------
set(SECURITY_SOURCES
    src/security/RsaCrypto.h
    src/security/RsaCrypto.cpp
    src/security/RegistryKeyStore.h
    src/security/RegistryKeyStore.cpp
    src/security/KeyPathGenerator.h
    src/security/KeyPathGenerator.cpp
    src/security/DpapiProtector.h
    src/security/DpapiProtector.cpp
    src/security/CurseForgeSecureStorage.h
    src/security/CurseForgeSecureStorage.cpp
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
    crypt32  # OpenSSL 在 Windows 上依賴 CryptoAPI（憑證存放區存取）
    dwmapi   # NativeBackdrop 呼叫 DwmSetWindowAttribute / DwmExtendFrameIntoClientArea 需要
)

set_target_properties(MCServerManager PROPERTIES WIN32_EXECUTABLE TRUE)

# 把專案根目錄的 DisableRevoke.exe 複製到執行檔輸出資料夾（跟 .exe 同層），
# 因為 CreateServerWizard 是用相對路徑 .\DisableRevoke.exe 呼叫它，
# 執行期的工作目錄是 MCServerManager.exe 所在的資料夾，不是專案根目錄。
# 若專案根目錄還沒放這個檔案，這步驟會被跳過並印出提示，不會讓編譯失敗。
if(EXISTS "${CMAKE_SOURCE_DIR}/DisableRevoke.exe")
    add_custom_command(TARGET MCServerManager POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/DisableRevoke.exe"
        "$<TARGET_FILE_DIR:MCServerManager>/DisableRevoke.exe"
        COMMENT "複製 DisableRevoke.exe 到輸出資料夾")
else()
    message(WARNING "找不到 ${CMAKE_SOURCE_DIR}/DisableRevoke.exe，"
                     "請將它放到專案根目錄（跟 CMakeLists.txt 同層）後重新執行 cmake 設定，"
                     "否則執行期 CreateServerWizard 呼叫 .\\DisableRevoke.exe 會失敗。")
endif()

# 字型改成外部檔案讀取（不再打包進 Qt 資源系統），ResourceGuard 在開機時
# 會檢查 <程式目錄>/fonts/NotoSansTC-Regular.ttf 是否存在且非空，這裡把
# resources/fonts/NotoSansTC-Regular.ttf 同步複製過去。跟 DisableRevoke.exe
# 同樣邏輯：找不到來源檔案時只警告、不讓編譯失敗，方便你先建置骨架再補資源。
if(EXISTS "${CMAKE_SOURCE_DIR}/resources/fonts/NotoSansTC-Regular.ttf")
    add_custom_command(TARGET MCServerManager POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:MCServerManager>/fonts"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/resources/fonts/NotoSansTC-Regular.ttf"
        "$<TARGET_FILE_DIR:MCServerManager>/fonts/NotoSansTC-Regular.ttf"
        COMMENT "複製 NotoSansTC-Regular.ttf 到輸出資料夾/fonts/")
else()
    message(WARNING "找不到 ${CMAKE_SOURCE_DIR}/resources/fonts/NotoSansTC-Regular.ttf，"
                     "請放入正式的 Noto Sans TC 字型檔（目前若是 0 byte 佔位檔，"
                     "ResourceGuard 開機檢查一樣會判定為缺失並阻止程式啟動）。")
endif()

# RSA\ 底下的三個檔案（openssl.exe、libssl-4-x64.dll、libcrypto-4-x64.dll）
# 一樣要跟著複製到輸出資料夾，路徑跟 ResourceGuard::check() 檢查的位置
# 一致（<程式目錄>/RSA/），來源放在專案根目錄的 RSA\ 資料夾。
if(EXISTS "${CMAKE_SOURCE_DIR}/RSA")
    add_custom_command(TARGET MCServerManager POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory
        "$<TARGET_FILE_DIR:MCServerManager>/RSA"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/RSA/openssl.exe"
        "$<TARGET_FILE_DIR:MCServerManager>/RSA/openssl.exe"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/RSA/libssl-4-x64.dll"
        "$<TARGET_FILE_DIR:MCServerManager>/RSA/libssl-4-x64.dll"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${CMAKE_SOURCE_DIR}/RSA/libcrypto-4-x64.dll"
        "$<TARGET_FILE_DIR:MCServerManager>/RSA/libcrypto-4-x64.dll"
        COMMENT "複製 RSA\\ 底下的 OpenSSL 工具檔案到輸出資料夾")
else()
    message(WARNING "找不到 ${CMAKE_SOURCE_DIR}/RSA/ 資料夾，"
                     "請將 openssl.exe、libssl-4-x64.dll、libcrypto-4-x64.dll "
                     "放到專案根目錄的 RSA\\ 資料夾底下，"
                     "否則 ResourceGuard 開機檢查會判定這些檔案缺失並阻止程式啟動。")
endif()

install(TARGETS MCServerManager RUNTIME DESTINATION .)

# 正式安裝（例如 cpack 打包後裝到 C:/Program Files/ServerManager）時，
# DisableRevoke.exe 和 fonts/NotoSansTC-Regular.ttf 也要跟著進去，安裝路徑跟
# MCServerManager.exe 同層 —— 這樣不管使用者裝在哪裡，ResourceGuard
# 用 applicationDirPath() 檢查都找得到，邏輯與 build/Release/ 開發環境一致。
install(FILES "${CMAKE_SOURCE_DIR}/DisableRevoke.exe"
        DESTINATION .
        OPTIONAL)  # 若打包當下還沒放檔案，不讓 install 失敗，只是裝出來的版本會被 ResourceGuard 擋下
install(FILES "${CMAKE_SOURCE_DIR}/resources/fonts/NotoSansTC-Regular.ttf"
        DESTINATION fonts
        OPTIONAL)
install(FILES
        "${CMAKE_SOURCE_DIR}/RSA/openssl.exe"
        "${CMAKE_SOURCE_DIR}/RSA/libssl-4-x64.dll"
        "${CMAKE_SOURCE_DIR}/RSA/libcrypto-4-x64.dll"
        DESTINATION RSA
        OPTIONAL)

message(STATUS "==============================================")
message(STATUS "  MCServerManager ${PROJECT_VERSION}")
message(STATUS "  Qt: ${Qt6_VERSION}")
message(STATUS "==============================================")
