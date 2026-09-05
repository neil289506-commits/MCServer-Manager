#pragma once
#include <QObject>
#include <QString>
#include <windows.h>

// 整台電腦的效能數據（跟工作管理員「效能」頁籤同基準），
// 不是單一 Java 行程的數字。
struct PerformanceMetrics {
    double cpuPercent      = 0.0;  // 全系統 CPU 使用率（所有行程加總，0~100）
    double ramUsedMb       = 0.0;  // 全系統已用實體記憶體
    double ramTotalMb      = 0.0;  // 全系統總實體記憶體
    double ramPercentUsed  = 0.0;  // ramUsedMb / ramTotalMb * 100
    int    processCount    = 0;    // 目前系統行程總數（信息性數據）
};

class PerformanceMonitor : public QObject
{
    Q_OBJECT
public:
    explicit PerformanceMonitor(QObject *parent = nullptr);

    // 取得整台電腦目前的 CPU/RAM 使用率，用法跟工作管理員一致。
    PerformanceMetrics getSystemMetrics();

private:
    // 全系統 CPU 使用率一樣需要「前後兩次取樣」的差值來計算
    // （GetSystemTimes 回傳的是累積時間，不是即時百分比）。
    ULARGE_INTEGER m_lastIdleTime{};
    ULARGE_INTEGER m_lastKernelTime{};
    ULARGE_INTEGER m_lastUserTime{};
    bool m_hasSample = false;
};
