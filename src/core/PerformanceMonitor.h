#pragma once
#include <QObject>
#include <QString>

struct PerformanceMetrics {
    double cpuPercent = 0.0;
    double ramUsageMb = 0.0;
    double ramTotalMb = 0.0;
    double ramPercentUsed = 0.0;
    int threadCount = 0;
};

class PerformanceMonitor : public QObject
{
    Q_OBJECT
public:
    explicit PerformanceMonitor(QObject *parent = nullptr);

    // 取得 Java 行程的 CPU 與記憶體使用情況
    PerformanceMetrics getMetrics(qint64 processId);

    // 取得系統整體記憶體使用
    double getSystemRamUsagePercent() const;

signals:
    void metricsUpdated(const PerformanceMetrics &metrics);

private:
    PerformanceMetrics m_lastMetrics;
};
