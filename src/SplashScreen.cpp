#include "SplashScreen.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGraphicsOpacityEffect>
#include <QScreen>
#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>

// 整個視窗用 WA_TranslucentBackground + 自繪圓角卡片，
// 才能在 Windows 上做出無邊框但仍是圓角的浮動視窗（原生 QWidget
// 邊框沒辦法直接套用 border-radius）。
namespace {
class RoundedCard : public QWidget
{
public:
    explicit RoundedCard(QWidget *parent = nullptr) : QWidget(parent) {}

protected:
    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        QPainterPath path;
        path.addRoundedRect(rect(), 16, 16);
        // alpha 降到 190（不是 246 那種幾乎不透明的深色底），
        // 讓 main.cpp 用 NativeBackdrop 套上的 DWM Acrylic 背板能透出來；
        // 在沒有原生毛玻璃的 Windows 10 上，這層半透明深色也還是
        // 看起來像卡片，不會變成看不清楚文字的透明玻璃。
        p.fillPath(path, QColor(21, 23, 28, 190));
        QPen border(QColor(255, 255, 255, 22));
        border.setWidth(1);
        p.setPen(border);
        p.drawPath(path);
    }
};
}

SplashScreen::SplashScreen(QWidget *parent)
    : QWidget(parent, Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::Tool)
{
    setAttribute(Qt::WA_TranslucentBackground);
    setAttribute(Qt::WA_DeleteOnClose);
    setFixedSize(560, 340);

    // 硬編碼的六個階段：文字、該階段結束時的進度百分比、持續時間(ms)。
    // 總和固定 10000ms，符合「都是寫死」的需求；不依賴任何真實工作
    // 完成與否 —— 真正的資源檢查/字型載入在背景同時默默進行。
    m_stages = {
        { "Copyright  ·  QuaZip · vcpkg · OpenSSL", 0,   1200 },
        { "正在檢查完整性...",                        30,  1800 },
        { "正在載入 OpenSSL...",                      45,  900  },
        { "正在載入第三方元件庫...",                    60,  1200 },
        { "正在載入使用者設定...",                      85,  3000 },
        { "正在渲染畫面...",                          100, 1900 },
    };

    setupUi();

    // 進場淡入
    auto *winEffect = new QGraphicsOpacityEffect(this);
    setGraphicsEffect(winEffect);
    winEffect->setOpacity(0.0);
    auto *fadeIn = new QPropertyAnimation(winEffect, "opacity", this);
    fadeIn->setDuration(250);
    fadeIn->setStartValue(0.0);
    fadeIn->setEndValue(1.0);
    fadeIn->start(QAbstractAnimation::DeleteWhenStopped);

    if (const QScreen *screen = QGuiApplication::primaryScreen()) {
        const QRect avail = screen->availableGeometry();
        move(avail.center() - rect().center());
    }

    m_stageTimer = new QTimer(this);
    m_stageTimer->setSingleShot(true);
    connect(m_stageTimer, &QTimer::timeout, this, &SplashScreen::nextStage);
}

void SplashScreen::setupUi()
{
    auto *card = new RoundedCard(this);
    auto *outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(card);

    auto *cardLayout = new QVBoxLayout(card);
    cardLayout->setContentsMargins(40, 0, 40, 36);
    cardLayout->addStretch(1);

    // ---- Copyright 面板（第一階段顯示） ----
    m_copyrightPanel = new QWidget(card);
    auto *cpLayout = new QVBoxLayout(m_copyrightPanel);
    cpLayout->setSpacing(6);
    auto *titleLabel = new QLabel("MC Server Manager", m_copyrightPanel);
    titleLabel->setStyleSheet("color:#ffffff; font-size:22px; font-weight:700;");
    m_copyrightLabel = new QLabel(
        "Copyright \u00A9 2026 MC Server Manager\n"
        "Built with QuaZip \u00B7 vcpkg \u00B7 OpenSSL",
        m_copyrightPanel);
    m_copyrightLabel->setStyleSheet("color:#9aa0ac; font-size:12px;");
    cpLayout->addWidget(titleLabel, 0, Qt::AlignHCenter);
    cpLayout->addWidget(m_copyrightLabel, 0, Qt::AlignHCenter);
    cardLayout->addWidget(m_copyrightPanel, 0, Qt::AlignHCenter);

    // ---- 進度面板（第二階段起顯示） ----
    m_progressPanel = new QWidget(card);
    auto *ppLayout = new QVBoxLayout(m_progressPanel);
    ppLayout->setSpacing(10);

    m_statusLabel = new QLabel(m_progressPanel);
    m_statusLabel->setStyleSheet("color:#e8eaf0; font-size:13px;");
    m_statusLabel->setAlignment(Qt::AlignLeft);

    m_progressBar = new QProgressBar(m_progressPanel);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(false);
    m_progressBar->setFixedHeight(6);
    m_progressBar->setStyleSheet(
        "QProgressBar { background: rgba(255,255,255,20); border: none; border-radius: 3px; }"
        "QProgressBar::chunk { background: #3d8bff; border-radius: 3px; }");

    ppLayout->addWidget(m_statusLabel);
    ppLayout->addWidget(m_progressBar);
    cardLayout->addWidget(m_progressPanel);

    cardLayout->addStretch(1);

    // 一開始只顯示 Copyright 面板，進度面板先隱藏並保持透明，
    // 等第一階段結束才交叉淡入淡出切換過去。
    m_progressPanel->setVisible(false);
    auto *progressOpacity = new QGraphicsOpacityEffect(m_progressPanel);
    m_progressPanel->setGraphicsEffect(progressOpacity);
    progressOpacity->setOpacity(0.0);
}

void SplashScreen::start()
{
    m_currentStage = 0;
    showStage(m_stages.first().text, m_stages.first().endPercent);
    m_stageTimer->start(m_stages.first().durationMs);
}

void SplashScreen::nextStage()
{
    ++m_currentStage;

    if (m_currentStage >= m_stages.size()) {
        fadeOutAndFinish();
        return;
    }

    // 第一次離開 Copyright 階段時，交叉淡出 Copyright 面板、淡入進度面板。
    if (m_currentStage == 1) {
        auto *cpEffect = new QGraphicsOpacityEffect(m_copyrightPanel);
        m_copyrightPanel->setGraphicsEffect(cpEffect);
        auto *cpFade = new QPropertyAnimation(cpEffect, "opacity", this);
        cpFade->setDuration(300);
        cpFade->setStartValue(1.0);
        cpFade->setEndValue(0.0);
        connect(cpFade, &QPropertyAnimation::finished, m_copyrightPanel, &QWidget::hide);
        cpFade->start(QAbstractAnimation::DeleteWhenStopped);

        m_progressPanel->setVisible(true);
        auto *ppEffect = qobject_cast<QGraphicsOpacityEffect*>(m_progressPanel->graphicsEffect());
        auto *ppFade = new QPropertyAnimation(ppEffect, "opacity", this);
        ppFade->setDuration(300);
        ppFade->setStartValue(0.0);
        ppFade->setEndValue(1.0);
        ppFade->start(QAbstractAnimation::DeleteWhenStopped);
    }

    const Stage &stage = m_stages.at(m_currentStage);
    showStage(stage.text, stage.endPercent);
    m_stageTimer->start(stage.durationMs);
}

void SplashScreen::showStage(const QString &text, int progressPercent)
{
    m_statusLabel->setText(text);

    // 進度條用動畫平滑推進到目標百分比，而不是瞬間跳值，
    // 動畫時間跟這個階段的持續時間一致，視覺上感覺「正在做事」。
    const int durationMs = m_stages.at(m_currentStage).durationMs;
    auto *progressAnim = new QPropertyAnimation(m_progressBar, "value", this);
    progressAnim->setDuration(qMax(150, durationMs - 100));
    progressAnim->setStartValue(m_progressBar->value());
    progressAnim->setEndValue(progressPercent);
    progressAnim->setEasingCurve(QEasingCurve::OutCubic);
    progressAnim->start(QAbstractAnimation::DeleteWhenStopped);
}

void SplashScreen::fadeOutAndFinish()
{
    auto *winEffect = qobject_cast<QGraphicsOpacityEffect*>(graphicsEffect());
    if (!winEffect) {
        winEffect = new QGraphicsOpacityEffect(this);
        setGraphicsEffect(winEffect);
    }
    auto *fadeOut = new QPropertyAnimation(winEffect, "opacity", this);
    fadeOut->setDuration(350);
    fadeOut->setStartValue(1.0);
    fadeOut->setEndValue(0.0);
    connect(fadeOut, &QPropertyAnimation::finished, this, [this]() {
        emit finished();
        close();
    });
    fadeOut->start(QAbstractAnimation::DeleteWhenStopped);
}
