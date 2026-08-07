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

    void startMonitoring(qint64 processId);
    void stopMonitoring();

private slots:
    void updateMetrics();

private:
    void setupUi();

    PerformanceMonitor *m_monitor;
    QTimer *m_updateTimer;
    qint64 m_currentProcessId = 0;

    QLabel *m_ramLabel;
    QProgressBar *m_ramBar;
    QLabel *m_ramPercentLabel;

    QLabel *m_threadLabel;
};
