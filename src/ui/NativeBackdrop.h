#pragma once
#include <QWidget>

// 真正的「毛玻璃」——不是用半透明 rgba 疊層假裝，而是呼叫 Windows 11
// DWM 合成器的系統背板（System Backdrop），讓桌面/其他視窗的內容
// 真的透過去被模糊、疊上一層material，效果跟 macOS 的
// NSVisualEffectView（毛玻璃側欄）或 Windows 11 原生 Acrylic 一致。
//
// 只在 Windows 11 (build 22000+) 有效；Windows 10 或更舊版本會
// silently 什麼都不做，此時畫面回退成 style_dark.qss 裡純 QSS
// 半透明疊層模擬的「假毛玻璃」，不會白屏或壞掉，只是少了真正的
// 背景模糊。這是刻意設計的降級路徑，不需要另外偵測版本再切換 QSS。
class NativeBackdrop
{
public:
    enum class Kind {
        None,       // 不套用，維持一般不透明視窗
        Mica,       // Windows 11 桌面材質：柔和、貼近桌布色調，效能開銷最小
        Acrylic,    // 更接近 macOS 毛玻璃的強烈模糊+半透明，透視感最強
        MicaAlt,    // Mica 的分頁/多層視窗變體
    };

    // 對一個已經 create() 過（也就是已經有原生 HWND）的頂層視窗套用
    // 系統背板效果。回傳是否成功套用；失敗（非 Windows 11 或 API 不存在）
    // 時回傳 false，呼叫端不需要特別處理，QSS 的假毛玻璃會自動頂上。
    static bool apply(QWidget *topLevelWidget, Kind kind, bool preferDarkTitleBar = true);
};
