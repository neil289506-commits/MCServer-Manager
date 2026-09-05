#pragma once
#include <QWidget>
#include <QLabel>
#include <QProgressBar>
#include <QTimer>
#include <QPropertyAnimation>

// 開機載入畫面。所有階段時間都是寫死的固定值（不是真的在等對應工作
// 完成，資源檢查/字型載入等實際工作在背景同時進行，這個畫面純粹是
// 視覺上的「儀式感」，讓啟動過程感覺更完整、更有質感，而不是主視窗
// 突然彈出）。流程：
//   Copyright（1.2s）→ 完整性檢查（1.8s）→ OpenSSL 載入（0.9s）
//   → 第三方庫載入（1.2s）→ 用戶設定載入（3.0s）→ 渲染畫面（1.9s）
//   總計 10 秒，完成後淡出並發出 finished() 讓 main.cpp 顯示主視窗。
class SplashScreen : public QWidget
{
    Q_OBJECT
public:
    explicit SplashScreen(QWidget *parent = nullptr);

    // 開始播放整個載入序列
    void start();

signals:
    void finished();

private:
    void setupUi();
    void nextStage();
    void showStage(const QString &text, int progressPercent);
    void fadeOutAndFinish();

    QLabel *m_copyrightLabel;
    QLabel *m_statusLabel;
    QProgressBar *m_progressBar;
    QWidget *m_copyrightPanel;
    QWidget *m_progressPanel;

    QTimer *m_stageTimer;
    int m_currentStage = 0;

    // 各階段（文字, 該階段結束時的進度百分比, 持續時間 ms），
    // 全部寫死固定值，符合需求「都是硬編碼」。
    struct Stage { QString text; int endPercent; int durationMs; };
    QList<Stage> m_stages;
};
