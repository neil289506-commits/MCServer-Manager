#include "PerformanceMonitorPage.h"
#include <QVBoxLayout>
#include <QGridLayout>
#include <QLabel>
#include <QShowEvent>
#include <QHideEvent>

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

    auto *titleLabel = new QLabel("效能監控（整台電腦，同工作管理員數據）");
    titleLabel->setObjectName("SectionTitle");
    layout->addWidget(titleLabel);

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

    m_ramLabel = new QLabel("0 GB / 0 GB");
    gridLayout->addWidget(m_ramLabel, 1, 1);

    m_ramBar = new QProgressBar();
    m_ramBar->setMaximum(100);
    gridLayout->addWidget(m_ramBar, 2, 0, 1, 2);

    m_ramPercentLabel = new QLabel("0%");
    m_ramPercentLabel->setAlignment(Qt::AlignRight);
    gridLayout->addWidget(m_ramPercentLabel, 2, 2);

    // 系統行程總數
    auto *procTitleLabel = new QLabel("系統行程數：");
    procTitleLabel->setStyleSheet("font-weight: bold;");
    gridLayout->addWidget(procTitleLabel, 3, 0);

    m_processCountLabel = new QLabel("0");
    gridLayout->addWidget(m_processCountLabel, 3, 1);

    layout->addLayout(gridLayout);
    layout->addStretch();
}

void PerformanceMonitorPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    // 切到這個頁籤才開始更新，不用的時候不用背景一直輪詢，
    // 省資源之外也符合「跟工作管理員一樣，看的時候才即時更新」的直覺。
    m_updateTimer->start(1000);
    updateMetrics(); // 立刻更新一次，不用等到第一個 timer tick
}

void PerformanceMonitorPage::hideEvent(QHideEvent *event)
{
    QWidget::hideEvent(event);
    m_updateTimer->stop();
}

void PerformanceMonitorPage::updateMetrics()
{
    const auto metrics = m_monitor->getSystemMetrics();

    m_cpuBar->setValue(static_cast<int>(metrics.cpuPercent));
    m_cpuLabel->setText(QString("%1%").arg(QString::number(metrics.cpuPercent, 'f', 1)));

    m_ramLabel->setText(QString("%1 GB / %2 GB")
        .arg(QString::number(metrics.ramUsedMb / 1024.0, 'f', 1),
             QString::number(metrics.ramTotalMb / 1024.0, 'f', 1)));

    m_ramBar->setValue(static_cast<int>(metrics.ramPercentUsed));
    m_ramPercentLabel->setText(QString("%1%").arg(QString::number(metrics.ramPercentUsed, 'f', 1)));

    m_processCountLabel->setText(QString::number(metrics.processCount));
}
