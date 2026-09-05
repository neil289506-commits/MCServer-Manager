#pragma once
#include <QObject>
#include <QHash>
#include <QRect>

// 全域按鈕互動動畫。安裝成 QApplication 的 event filter 後，
// 所有 QPushButton / QToolButton（含各分頁內動態建立的按鈕）
// 滑鼠移入時會有一個輕微「浮起」的放大動畫，移出時縮回原尺寸；
// 按下時做一個快速的「按壓」內縮回彈，放開後彈回。
//
// 用 event filter 而不是逐一 subclass/安裝在每個按鈕上，是因為
// 專案裡按鈕分散在十幾個 UI 檔案裡，這樣才能一次套用、之後新增
// 按鈕也自動有動畫，不用每個檔案都手動加。
class ButtonAnimator : public QObject
{
    Q_OBJECT
public:
    explicit ButtonAnimator(QObject *parent = nullptr);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void animateTo(QWidget *widget, const QRect &targetGeometry, int durationMs);

    // 記住每個按鈕「原始（未套用任何動畫效果）」的 geometry，
    // 這樣不管疊加幾次 hover/press，永遠能精準地彈回原點，
    // 不會因為浮點誤差或動畫中途被打斷而讓按鈕越變越大/越變越小。
    QHash<QWidget*, QRect> m_originalGeometry;
};
