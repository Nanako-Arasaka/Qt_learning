#pragma once

#include <QColor>
#include <QEasingCurve>
#include <QFrame>
#include <QGraphicsDropShadowEffect>
#include <QGraphicsOpacityEffect>
#include <QLabel>
#include <QPainter>
#include <QParallelAnimationGroup>
#include <QPoint>
#include <QProgressBar>
#include <QPropertyAnimation>
#include <QTimer>
#include <QVariantAnimation>
#include <QWidget>

// 支持边界闪光反馈的圆角卡片
class AccentCardFrame : public QFrame {
    Q_OBJECT

  public:
    explicit AccentCardFrame(QWidget *parent = nullptr) : QFrame(parent) {}

    void flashAccent(const QColor &color) {
        m_flashColor = color;
        if (m_flashAnim) {
            m_flashAnim->stop();
            m_flashAnim->deleteLater();
        }
        m_flashAnim = new QVariantAnimation(this);
        m_flashAnim->setDuration(680);
        m_flashAnim->setEasingCurve(QEasingCurve::OutExpo);
        m_flashAnim->setStartValue(1.0);
        m_flashAnim->setEndValue(0.0);
        connect(m_flashAnim, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_flashStrength = v.toReal();
            update();
        });
        connect(m_flashAnim, &QObject::destroyed, this, [this]() { m_flashAnim = nullptr; });
        m_flashAnim->start(QAbstractAnimation::DeleteWhenStopped);
    }

  protected:
    void paintEvent(QPaintEvent *event) override {
        QFrame::paintEvent(event);
        if (m_flashStrength > 0.01) {
            QPainter p(this);
            p.setRenderHint(QPainter::Antialiasing, true);
            QColor border = m_flashColor;
            border.setAlphaF(0.75 * m_flashStrength);
            QColor fill = m_flashColor;
            fill.setAlphaF(0.06 * m_flashStrength);
            p.setBrush(fill);
            p.setPen(QPen(border, 1.8));
            p.drawRoundedRect(QRectF(rect()).adjusted(1, 1, -1, -1), 12.0, 12.0);
        }
    }

  private:
    QColor m_flashColor{"#2F5BFF"};
    qreal m_flashStrength = 0.0;
    QVariantAnimation *m_flashAnim = nullptr;
};

namespace UiMotion {

inline QGraphicsOpacityEffect *ensureOpacity(QWidget *w, qreal initial = 1.0) {
    auto *eff = qobject_cast<QGraphicsOpacityEffect *>(w->graphicsEffect());
    if (!eff) {
        eff = new QGraphicsOpacityEffect(w);
        eff->setOpacity(initial);
        w->setGraphicsEffect(eff);
    }
    return eff;
}

inline void applySoftShadow(QWidget *card, bool darkSurface = false) {
    if (!card)
        return;
    auto *shadow = new QGraphicsDropShadowEffect(card);
    shadow->setBlurRadius(18);
    shadow->setOffset(0, 3);
    shadow->setColor(darkSurface ? QColor(14, 20, 32, 42) : QColor(14, 20, 32, 16));
    card->setGraphicsEffect(shadow);
}

inline void revealPanel(QWidget *panel, int delayMs = 0, bool darkSurface = false) {
    if (!panel)
        return;
    auto *eff = ensureOpacity(panel, 0.0);
    eff->setOpacity(0.0);

    QTimer::singleShot(delayMs, panel, [panel, eff, darkSurface]() {
        const QPoint target = panel->pos();
        const QPoint start(target.x(), target.y() + 24);
        panel->move(start);

        auto *group = new QParallelAnimationGroup(panel);
        auto *fade = new QPropertyAnimation(eff, "opacity", group);
        fade->setDuration(560);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutExpo);

        auto *slide = new QPropertyAnimation(panel, "pos", group);
        slide->setDuration(560);
        slide->setStartValue(start);
        slide->setEndValue(target);
        slide->setEasingCurve(QEasingCurve::OutExpo);

        group->addAnimation(fade);
        group->addAnimation(slide);
        QObject::connect(group, &QAbstractAnimation::finished, panel,
                         [panel, darkSurface]() { applySoftShadow(panel, darkSurface); });
        group->start(QAbstractAnimation::DeleteWhenStopped);
    });
}

inline void animateProgressBar(QProgressBar *bar, int from, int to) {
    if (!bar)
        return;
    if (auto *prev = bar->findChild<QVariantAnimation *>("creditRollAnim")) {
        prev->stop();
        prev->deleteLater();
    }

    bar->setRange(0, 1000);
    if (from == to) {
        bar->setValue(qBound(0, to * 10, 1000));
        return;
    }

    auto *anim = new QVariantAnimation(bar);
    anim->setObjectName("creditRollAnim");
    anim->setDuration(560);
    anim->setEasingCurve(QEasingCurve::OutExpo);
    anim->setStartValue(static_cast<qreal>(from));
    anim->setEndValue(static_cast<qreal>(to));
    QObject::connect(anim, &QVariantAnimation::valueChanged, bar, [bar](const QVariant &v) {
        bar->setValue(qBound(0, qRound(v.toReal() * 10.0), 1000));
    });
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

inline void pulseFade(QWidget *w) {
    if (!w)
        return;
    auto *eff = ensureOpacity(w, 1.0);
    auto *anim = new QPropertyAnimation(eff, "opacity", w);
    anim->setDuration(260);
    anim->setEasingCurve(QEasingCurve::OutExpo);
    anim->setStartValue(0.35);
    anim->setEndValue(1.0);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
}

// 底部已选摘要容器的滑入+淡入换值动画
inline void slideRefresh(QWidget *w, int offsetY = 10) {
    if (!w)
        return;
    if (auto *prev = w->findChild<QParallelAnimationGroup *>("slideRefreshGroup")) {
        prev->stop();
        prev->deleteLater();
    }
    auto *eff = ensureOpacity(w, 1.0);
    const QPoint restPos =
        w->property("restPos").isValid() ? w->property("restPos").toPoint() : w->pos();
    if (!w->property("restPos").isValid()) {
        w->setProperty("restPos", restPos);
    }

    auto *group = new QParallelAnimationGroup(w);
    group->setObjectName("slideRefreshGroup");

    auto *fade = new QPropertyAnimation(eff, "opacity", group);
    fade->setDuration(280);
    fade->setStartValue(0.15);
    fade->setEndValue(1.0);
    fade->setEasingCurve(QEasingCurve::OutExpo);

    auto *slide = new QPropertyAnimation(w, "pos", group);
    slide->setDuration(300);
    slide->setStartValue(restPos + QPoint(0, offsetY));
    slide->setEndValue(restPos);
    slide->setEasingCurve(QEasingCurve::OutExpo);

    group->addAnimation(fade);
    group->addAnimation(slide);
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

} // namespace UiMotion
