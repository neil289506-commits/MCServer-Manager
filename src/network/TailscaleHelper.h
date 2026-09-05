#pragma once
#include <QString>

// 「複製 IP」按鈕背後的邏輯：優先給朋友一組不用自己設定連接埠轉發
// 就能連進來的位址。Tailscale 建立的是一個 mesh VPN，只要對方也裝了
// Tailscale 並加入同一個 tailnet，透過 `tailscale ip -4` 查到的位址
// 直接就能連，路由器完全不用碰；沒裝 Tailscale 的話才退而求其次給
// 一般區域網路 IP（只能同一個 Wi-Fi/區網內連線，對外要另外設定連接埠轉發）。
class TailscaleHelper
{
public:
    struct Result {
        bool installed = false;   // 系統上找不找得到 tailscale 執行檔
        bool connected = false;   // 有裝，但這台機器目前有沒有實際連上 tailnet 並拿到位址
        QString ip;               // connected 為 true 時才有值
        QString errorMessage;     // 沒裝或沒連上時，給使用者看的說明
    };

    // 找不找得到 tailscale 執行檔——先查 PATH，找不到再查 Windows 上
    // Tailscale 官方安裝程式預設會放的路徑，兩個都沒有才視為未安裝。
    static QString findExecutable();

    // 實際執行 `tailscale ip -4` 拿這台機器的 Tailscale IPv4 位址。
    // timeoutMs 別設太長——這只是點一下複製 IP 按鈕的附帶動作，
    // 不該讓使用者等超過一兩秒，逾時或執行失敗都當作「未連線」處理，
    // 不會讓整個複製 IP 的操作卡住或跳一堆錯誤訊息。
    static Result getTailscaleIPv4(int timeoutMs = 1500);
};
