#include "ButtonAnimator.h"
#include <QAbstractButton>
#include <QEvent>
#include <QPropertyAnimation>
#include <QWidget>

ButtonAnimator::ButtonAnimator(QObject *parent) : QObject(parent) {}

void ButtonAnimator::animateTo(QWidget *widget, const QRect &targetGeometry, int durationMs)
{
    auto *anim = new QPropertyAnimation(widget, "geometry", widget);
    anim->setDuration(durationMs);
    anim->setStartValue(widget->geometry());
    anim->setEndValue(targetGeometry);
    anim->setEasingCurve(QEasingCurve::OutCubic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

bool ButtonAnimator::eventFilter(QObject *watched, QEvent *event)
{
    auto *button = qobject_cast<QAbstractButton*>(watched);
    if (!button) return QObject::eventFilter(watched, event);

    switch (event->type()) {
    case QEvent::Enter: {
        // 第一次碰到這顆按鈕時記住原始 geometry，後面所有動畫都以
        // 這個為基準，避免疊加誤差。
        if (!m_originalGeometry.contains(button))
            m_originalGeometry[button] = button->geometry();

        const QRect base = m_originalGeometry[button];
        // 往外「長」2px（四周各放大 2px），做出滑鼠移入時輕微浮起的感覺。
        const QRect grown = base.adjusted(-2, -2, 2, 2);
        animateTo(button, grown, 120);
        break;
    }
    case QEvent::Leave: {
        if (m_originalGeometry.contains(button))
            animateTo(button, m_originalGeometry[button], 120);
        break;
    }
    case QEvent::MouseButtonPress: {
        if (!button->isEnabled()) break;
        const QRect base = m_originalGeometry.value(button, button->geometry());
        // 按下時往內縮 2px，放開/滑鼠移出時交給 Enter/Leave 或
        // MouseButtonRelease 分支彈回去，模擬實體按鈕的按壓回饋。
        const QRect pressed = base.adjusted(2, 2, -2, -2);
        animateTo(button, pressed, 60);
        break;
    }
    case QEvent::MouseButtonRelease: {
        if (!m_originalGeometry.contains(button)) break;
        // 放開時：滑鼠若還停在按鈕上就彈回「浮起」尺寸，否則彈回原尺寸。
        const QRect base = m_originalGeometry[button];
        const QRect target = button->underMouse() ? base.adjusted(-2, -2, 2, 2) : base;
        animateTo(button, target, 90);
        break;
    }
    default:
        break;
    }

    return QObject::eventFilter(watched, event);
}
