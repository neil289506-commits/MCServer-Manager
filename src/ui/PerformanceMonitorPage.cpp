#include "PerformanceMonitorPage.h"
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QGroupBox>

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

    auto *gridLayout = new QGridLayout();
    gridLayout->setSpacing(10);

    // 記憶體使用
    auto *ramTitleLabel = new QLabel("記憶體使用：");
    ramTitleLabel->setStyleSheet("font-weight: bold;");
    gridLayout->addWidget(ramTitleLabel, 0, 0);

    m_ramLabel = new QLabel("0 MB / 0 MB");
    gridLayout->addWidget(m_ramLabel, 0, 1);

    m_ramBar = new QProgressBar();
    m_ramBar->setMaximum(100);
    gridLayout->addWidget(m_ramBar, 1, 0, 1, 2);

    m_ramPercentLabel = new QLabel("0%");
    m_ramPercentLabel->setAlignment(Qt::AlignRight);
    gridLayout->addWidget(m_ramPercentLabel, 1, 2);

    // 執行緒數
    auto *threadTitleLabel = new QLabel("執行緒數：");
    threadTitleLabel->setStyleSheet("font-weight: bold;");
    gridLayout->addWidget(threadTitleLabel, 2, 0);

    m_threadLabel = new QLabel("0");
    gridLayout->addWidget(m_threadLabel, 2, 1);

    layout->addLayout(gridLayout);
    layout->addStretch();
}

void PerformanceMonitorPage::startMonitoring(qint64 processId)
{
    m_currentProcessId = processId;
    m_updateTimer->start(1000); // 每秒更新一次
    updateMetrics();
}

void PerformanceMonitorPage::stopMonitoring()
{
    m_updateTimer->stop();
    m_currentProcessId = 0;
}

void PerformanceMonitorPage::updateMetrics()
{
    if (m_currentProcessId == 0) return;

    const auto metrics = m_monitor->getMetrics(m_currentProcessId);

    m_ramLabel->setText(QString("%1 MB / %2 MB")
        .arg(QString::number(metrics.ramUsageMb, 'f', 1),
             QString::number(metrics.ramTotalMb, 'f', 0)));

    m_ramBar->setValue(static_cast<int>(metrics.ramPercentUsed));
    m_ramPercentLabel->setText(QString("%1%").arg(QString::number(metrics.ramPercentUsed, 'f', 1)));

    m_threadLabel->setText(QString::number(metrics.threadCount));
}
