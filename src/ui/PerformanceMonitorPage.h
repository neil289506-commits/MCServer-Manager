#pragma once
#include <QWidget>
#include <QLabel>
#include <QProgressBar>
#include <QTimer>
#include "../core/PerformanceMonitor.h"

class PerformanceMonitorPage : public QWidget
{
    Q_OBJECT
public:
    explicit PerformanceMonitorPage(QWidget *parent = nullptr);

    // ramLimitMb 傳入該伺服器啟動時的 -Xmx 設定，讓 RAM 百分比有正確基準
    void startMonitoring(qint64 processId, double ramLimitMb);
    void stopMonitoring();

private slots:
    void updateMetrics();

private:
    void setupUi();

    PerformanceMonitor *m_monitor;
    QTimer *m_updateTimer;
    qint64 m_currentProcessId = 0;
    double m_currentRamLimitMb = 4096.0;

    QLabel *m_cpuLabel;
    QProgressBar *m_cpuBar;

    QLabel *m_ramLabel;
    QProgressBar *m_ramBar;
    QLabel *m_ramPercentLabel;

    QLabel *m_threadLabel;
    QLabel *m_notRunningLabel;
};
