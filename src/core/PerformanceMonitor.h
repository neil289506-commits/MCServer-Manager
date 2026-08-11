#pragma once
#include <QObject>
#include <QString>
#include <windows.h>
#include <QHash>
struct PerformanceMetrics {
    double cpuPercent      = 0.0;  // 相對於「全系統所有核心」的使用率（跟工作管理員同基準）
    double ramUsageMb      = 0.0;  // 該行程目前的 Working Set
    double ramLimitMb      = 0.0;  // -Xmx 設定的上限（伺服器啟動時傳入，不是系統總記憶體）
    double ramPercentUsed  = 0.0;  // ramUsageMb / ramLimitMb（相對於 Java 配置的上限，不是系統總量）
    int    threadCount     = 0;
};

class PerformanceMonitor : public QObject
{
    Q_OBJECT
public:
    explicit PerformanceMonitor(QObject *parent = nullptr);

    // ramLimitMb 傳入啟動時的 -Xmx 設定值，讓 ramPercentUsed 算出來的比例
    // 對使用者才有意義（例如 "已用 1500MB / 上限 4096MB = 36%"），
    // 而不是拿系統總記憶體當分母（那樣不管怎麼設定 -Xmx，數字都會小到看不出意義）。
    PerformanceMetrics getMetrics(qint64 processId, double ramLimitMb);

private:
    // CPU 使用率需要「前後兩次取樣」的差值來計算，這裡用 processId 當 key
    // 快取每個行程上一次取樣的 CPU 時間與牆鐘時間。
    struct CpuSample {
        ULARGE_INTEGER lastKernelTime{};
        ULARGE_INTEGER lastUserTime{};
        ULARGE_INTEGER lastSampleTime{}; // wall clock time of the sample
        bool hasSample = false;
    };
    QHash<qint64, CpuSample> m_cpuSamples;
};
