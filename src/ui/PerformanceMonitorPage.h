#pragma once
#include <QWidget>
#include <QLabel>
#include <QProgressBar>
#include <QTimer>
#include "../core/PerformanceMonitor.h"

// 顯示整台電腦的效能（CPU/RAM），跟工作管理員數字一致。
// 不依賴特定伺服器行程是否執行中，開啟頁籤就會持續更新。
class PerformanceMonitorPage : public QWidget
{
    Q_OBJECT
public:
    explicit PerformanceMonitorPage(QWidget *parent = nullptr);

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private slots:
    void updateMetrics();

private:
    void setupUi();

    PerformanceMonitor *m_monitor;
    QTimer *m_updateTimer;

    QLabel *m_cpuLabel;
    QProgressBar *m_cpuBar;

    QLabel *m_ramLabel;
    QProgressBar *m_ramBar;
    QLabel *m_ramPercentLabel;

    QLabel *m_processCountLabel;
};
