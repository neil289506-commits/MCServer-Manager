#include "PerformanceMonitorPage.h"
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>

PerformanceMonitorPage::PerformanceMonitorPage(QWidget *parent)
    : QWidget(parent), m_monitor(new PerformanceMonitor(this))
{
    m_updateTimer = new QTimer(this);
    connect(m_updateTimer, &QTimer::timeout, this, &PerformanceMonitorPage::updateMetrics);

    setupUi();
}

void PerformanceMonitorPage::setupUi()
{
    auto *layout = new QVBoxLayout(this);
    layout->setContentsMargins(12, 12, 12, 12);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel("效能監控");
    titleLabel->setObjectName("SectionTitle");
    layout->addWidget(titleLabel);

    m_notRunningLabel = new QLabel("伺服器未執行，無效能資料可顯示。");
    m_notRunningLabel->setStyleSheet("color:#9aa0a6;");
    layout->addWidget(m_notRunningLabel);

    auto *gridLayout = new QGridLayout();
    gridLayout->setSpacing(10);

    // CPU 使用率
    auto *cpuTitleLabel = new QLabel("CPU 使用率：");
    cpuTitleLabel->setStyleSheet("font-weight: bold;");
    gridLayout->addWidget(cpuTitleLabel, 0, 0);

    m_cpuBar = new QProgressBar();
    m_cpuBar->setMaximum(100);
    gridLayout->addWidget(m_cpuBar, 0, 1);

    m_cpuLabel = new QLabel("0.0%");
    m_cpuLabel->setAlignment(Qt::AlignRight);
    gridLayout->addWidget(m_cpuLabel, 0, 2);

    // 記憶體使用
    auto *ramTitleLabel = new QLabel("記憶體使用：");
    ramTitleLabel->setStyleSheet("font-weight: bold;");
    gridLayout->addWidget(ramTitleLabel, 1, 0);

    m_ramLabel = new QLabel("0 MB / 0 MB（相對於 -Xmx 上限）");
    gridLayout->addWidget(m_ramLabel, 1, 1);

    m_ramBar = new QProgressBar();
    m_ramBar->setMaximum(100);
    gridLayout->addWidget(m_ramBar, 2, 0, 1, 2);

    m_ramPercentLabel = new QLabel("0%");
    m_ramPercentLabel->setAlignment(Qt::AlignRight);
    gridLayout->addWidget(m_ramPercentLabel, 2, 2);

    // 執行緒數
    auto *threadTitleLabel = new QLabel("執行緒數：");
    threadTitleLabel->setStyleSheet("font-weight: bold;");
    gridLayout->addWidget(threadTitleLabel, 3, 0);

    m_threadLabel = new QLabel("0");
    gridLayout->addWidget(m_threadLabel, 3, 1);

    layout->addLayout(gridLayout);
    layout->addStretch();
}

void PerformanceMonitorPage::startMonitoring(qint64 processId, double ramLimitMb)
{
    m_currentProcessId  = processId;
    m_currentRamLimitMb = ramLimitMb > 0 ? ramLimitMb : 4096.0;
    m_notRunningLabel->setVisible(false);
    m_updateTimer->start(1000); // 每秒更新一次

    // CPU 使用率需要前後兩次取樣才有數字，第一次呼叫先不顯示，
    // 等 1 秒後 timer 觸發的下一次呼叫才會有正確的 CPU%。
}

void PerformanceMonitorPage::stopMonitoring()
{
    m_updateTimer->stop();
    m_currentProcessId = 0;
    m_notRunningLabel->setVisible(true);
    m_cpuBar->setValue(0);
    m_cpuLabel->setText("0.0%");
    m_ramBar->setValue(0);
    m_ramPercentLabel->setText("0%");
    m_ramLabel->setText("0 MB / 0 MB（相對於 -Xmx 上限）");
    m_threadLabel->setText("0");
}

void PerformanceMonitorPage::updateMetrics()
{
    if (m_currentProcessId == 0) return;

    const auto metrics = m_monitor->getMetrics(m_currentProcessId, m_currentRamLimitMb);

    m_cpuBar->setValue(static_cast<int>(metrics.cpuPercent));
    m_cpuLabel->setText(QString("%1%").arg(QString::number(metrics.cpuPercent, 'f', 1)));

    m_ramLabel->setText(QString("%1 MB / %2 MB（相對於 -Xmx 上限）")
        .arg(QString::number(metrics.ramUsageMb, 'f', 1),
             QString::number(metrics.ramLimitMb, 'f', 0)));

    m_ramBar->setValue(static_cast<int>(metrics.ramPercentUsed));
    m_ramPercentLabel->setText(QString("%1%").arg(QString::number(metrics.ramPercentUsed, 'f', 1)));

    m_threadLabel->setText(QString::number(metrics.threadCount));
}
