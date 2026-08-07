; ----------------------------------------------------
; 全域變數定義
; ----------------------------------------------------
#define MyAppName "MCServerManager"
#define MyAppVersion "1.0.0"
#define MyAppPublisher "Neil"
#define MyAppExeName "MCServerManager.exe"
#define MyAppIconName "app.ico"
#define MyBuildDir "D:\Neil\Projects\C++\MCServerManager\build\Release"

; ----------------------------------------------------
; 安裝包全域設定
; ----------------------------------------------------
[Setup]
AppId={{E6F789A1-B2C3-4D5E-A6F7-89B0C1D2E3F4}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppPublisher={#MyAppPublisher}
DefaultDirName={commonpf}\{#MyAppName}
DefaultGroupName={#MyAppName}
DisableProgramGroupPage=yes

; 關鍵修正 1：設定安裝檔（Setup.exe）本身的圖標
SetupIconFile={#MyBuildDir}\{#MyAppIconName}

; 要求管理員權限以完成檔案複製與安裝 VC++
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
ShowLanguageDialog=no

; 輸出設定
OutputDir={#MyBuildDir}\Output
OutputBaseFilename=MCServerManager_Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

; 限制為 64 位元作業系統
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64

; ----------------------------------------------------
; 語系設定（純英文）
; ----------------------------------------------------
[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

; ----------------------------------------------------
; 使用者自訂任務
; ----------------------------------------------------
[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

; ----------------------------------------------------
; 檔案與資料夾打包清單
; ----------------------------------------------------
[Files]
; 打包根目錄下所有東西（包含 app.ico 隨程式一起安裝），自動排除 .iss 腳本檔案與已輸出的 Output 資料夾
Source: "{#MyBuildDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs; Excludes: "*.iss,Output\*"

; 獨立將 VC 安裝檔丟到暫存區
Source: "{#MyBuildDir}\vc_redist.x64.exe"; DestDir: "{tmp}"; Flags: deleteafterinstall

; ----------------------------------------------------
; 捷徑建立（加上關鍵修正 2：指定捷徑圖標）
; ----------------------------------------------------
[Icons]
; IconFilename 指定圖標來源，IconIndex: 0 代表使用該 .ico 檔中的第一個圖標
Name: "{commonprograms}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; WorkingDir: "{app}"; IconFilename: "{app}\{#MyAppIconName}"; IconIndex: 0
Name: "{commondesktop}\{#MyAppName}"; Filename: "{app}\{#MyAppExeName}"; Tasks: desktopicon; WorkingDir: "{app}"; IconFilename: "{app}\{#MyAppIconName}"; IconIndex: 0

; ----------------------------------------------------
; 安裝完畢後的執行動作
; ----------------------------------------------------
[Run]
; 強制自動、背景靜默安裝 VC++ Redistributable
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/passive /norestart"; StatusMsg: "Installing Microsoft Visual C++ Redistributable..."; Flags: runhidden
