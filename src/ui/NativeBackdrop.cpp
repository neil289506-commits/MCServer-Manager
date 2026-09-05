#include "NativeBackdrop.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <dwmapi.h>

// 這幾個常數在比較舊的 Windows SDK 版本的 dwmapi.h 裡還沒有定義
// （要 Windows 11 SDK 才有），所以自己補上，不強制要求開發者一定要
// 裝最新版 SDK 才能編譯。數值直接對應官方文件
// (DWMWINDOWATTRIBUTE / DWM_SYSTEMBACKDROP_TYPE)。
#ifndef DWMWA_USE_IMMERSIVE_DARK_MODE
#define DWMWA_USE_IMMERSIVE_DARK_MODE 20
#endif
#ifndef DWMWA_SYSTEMBACKDROP_TYPE
#define DWMWA_SYSTEMBACKDROP_TYPE 38
#endif
#ifndef DWMWA_WINDOW_CORNER_PREFERENCE
#define DWMWA_WINDOW_CORNER_PREFERENCE 33
#endif

enum MCSM_DWM_SYSTEMBACKDROP_TYPE {
    MCSM_DWMSBT_AUTO = 0,
    MCSM_DWMSBT_NONE = 1,
    MCSM_DWMSBT_MAINWINDOW = 2,   // Mica
    MCSM_DWMSBT_TRANSIENTWINDOW = 3, // Acrylic
    MCSM_DWMSBT_TABBEDWINDOW = 4, // Mica Alt
};

enum MCSM_DWM_WINDOW_CORNER_PREFERENCE {
    MCSM_DWMWCP_DEFAULT = 0,
    MCSM_DWMWCP_DONOTROUND = 1,
    MCSM_DWMWCP_ROUND = 2,
    MCSM_DWMWCP_ROUNDSMALL = 3,
};
#endif // Q_OS_WIN

bool NativeBackdrop::apply(QWidget *topLevelWidget, Kind kind, bool preferDarkTitleBar)
{
#ifdef Q_OS_WIN
    if (!topLevelWidget) return false;

    // WA_TranslucentBackground 讓 Qt 自己的合成不要在整個 client area
    // 畫一層不透明底色蓋住 DWM 背板；沒有這個屬性，即使下面
    // DwmSetWindowAttribute 成功，畫面上還是會被 Qt 預設的不透明背景
    // 完全遮住，看不到任何模糊效果。要在視窗第一次建立原生 handle
    // （也就是下面的 winId() 呼叫）之前設定才有效，所以呼叫端要在
    // show() 之前呼叫本函式。
    topLevelWidget->setAttribute(Qt::WA_TranslucentBackground, true);

    // 一定要先有原生視窗控制代碼才能呼叫 DwmSetWindowAttribute，
    // winId() 會強制 Qt 立刻建立底層 HWND（若還沒建立的話）。
    const HWND hwnd = reinterpret_cast<HWND>(topLevelWidget->winId());
    if (!hwnd) return false;

    if (preferDarkTitleBar) {
        const BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, DWMWA_USE_IMMERSIVE_DARK_MODE, &dark, sizeof(dark));
    }

    const MCSM_DWM_WINDOW_CORNER_PREFERENCE corner = MCSM_DWMWCP_ROUND;
    DwmSetWindowAttribute(hwnd, DWMWA_WINDOW_CORNER_PREFERENCE, &corner, sizeof(corner));

    // 把 DWM 的玻璃合成範圍延伸到「整個」client area（負值margin代表
    // 全延伸），而不是只有標題列那一小條——沒這行的話 Mica/Acrylic
    // 只會出現在標題列附近，主要內容區塊還是純色背景。這是 WinUI3/
    // Fluent 風格應用程式套用全視窗背板的標準做法。
    const MARGINS fullExtend = { -1, -1, -1, -1 };
    DwmExtendFrameIntoClientArea(hwnd, &fullExtend);

    MCSM_DWM_SYSTEMBACKDROP_TYPE backdrop = MCSM_DWMSBT_NONE;
    switch (kind) {
    case Kind::None:    backdrop = MCSM_DWMSBT_NONE; break;
    case Kind::Mica:    backdrop = MCSM_DWMSBT_MAINWINDOW; break;
    case Kind::Acrylic: backdrop = MCSM_DWMSBT_TRANSIENTWINDOW; break;
    case Kind::MicaAlt: backdrop = MCSM_DWMSBT_TABBEDWINDOW; break;
    }

    // 回傳值非 S_OK 代表這台機器的 Windows 版本不支援（Windows 10 及以下），
    // 這是預期內的正常情況，不當成錯誤處理，直接讓 QSS 假毛玻璃頂上。
    const HRESULT hr = DwmSetWindowAttribute(hwnd, DWMWA_SYSTEMBACKDROP_TYPE,
                                              &backdrop, sizeof(backdrop));
    return SUCCEEDED(hr);
#else
    // 非 Windows 平台（例如開發時在 Linux 上跑單元測試）直接是 no-op，
    // 讓呼叫端程式碼不用另外包 #ifdef。
    Q_UNUSED(topLevelWidget);
    Q_UNUSED(kind);
    Q_UNUSED(preferDarkTitleBar);
    return false;
#endif
}
