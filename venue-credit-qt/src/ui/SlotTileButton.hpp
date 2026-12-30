#pragma once

#include <QAbstractButton>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QEnterEvent>
#include <QMarginsF>
#include <QMouseEvent>
#include <QPainter>
#include <QTimer>
#include <QVariantAnimation>
#include <QtMath>

// 时段格按钮：悬停高亮、按压回弹；选中框体交由 ElasticSelectionOverlay 物理滑移渲染
class SlotTileButton : public QAbstractButton {
    Q_OBJECT

public:
    explicit SlotTileButton(QWidget* parent = nullptr) : QAbstractButton(parent) {
        setMinimumHeight(44);
        setMouseTracking(true);
    }

    void setData(const QString& range, int remaining, int capacity, bool selected) {
        m_range = range;
        m_remaining = remaining;
        m_capacity = capacity;
        const bool wasSelected = m_selected;
        m_selected = selected && remaining > 0;
        setEnabled(remaining > 0);

        if (wasSelected != m_selected) {
            animateScalar(m_selectAnim, m_selectProgress, m_selected ? 1.0 : 0.0, 260, [this](qreal v) {
                m_selectProgress = v;
            });
        } else {
            m_selectProgress = m_selected ? 1.0 : 0.0;
            update();
        }
    }

protected:
    void enterEvent(QEnterEvent* event) override {
        if (isEnabled()) {
            animateScalar(m_hoverAnim, m_hoverProgress, 1.0, 160, [this](qreal v) { m_hoverProgress = v; });
        }
        QAbstractButton::enterEvent(event);
    }

    void leaveEvent(QEvent* event) override {
        animateScalar(m_hoverAnim, m_hoverProgress, 0.0, 200, [this](qreal v) { m_hoverProgress = v; });
        QAbstractButton::leaveEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override {
        if (isEnabled() && event->button() == Qt::LeftButton) {
            animateScalar(m_pressAnim, m_pressProgress, 1.0, 80, [this](qreal v) { m_pressProgress = v; });
        }
        QAbstractButton::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override {
        animateScalar(m_pressAnim, m_pressProgress, 0.0, 180, [this](qreal v) { m_pressProgress = v; });
        QAbstractButton::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const qreal yShift = -1.0 * m_hoverProgress + 1.5 * m_pressProgress;
        const QRectF r = QRectF(rect()).adjusted(1.0, 2.0 + yShift, -1.0, -2.0 + yShift);
        const qreal t = m_selectProgress;
        const qreal h = m_hoverProgress;

        QColor bg(255, 255, 255);
        QColor border(227, 230, 236);
        QColor fg("#0E1420");
        QColor subFg("#6B7280");

        if (m_remaining <= 0) {
            bg = QColor("#F4F5F7");
            border = QColor("#E5E7EB");
            fg = QColor("#9CA3AF");
            subFg = QColor("#9CA3AF");
        } else {
            if (m_remaining <= 2) {
                bg = QColor("#FFFBEB");
                border = QColor("#FDE68A");
                subFg = QColor("#B45309");
            }
            if (h > 0.001 && !m_selected) {
                bg = blendColor(bg, QColor("#F8FAFF"), h);
                border = blendColor(border, QColor("#A5B4FC"), h);
            }
            if (t > 0.001) {
                fg = blendColor(fg, QColor("#1D39C4"), t);
                subFg = blendColor(subFg, QColor("#2F5BFF"), t);
            }
        }

        p.setBrush(bg);
        p.setPen(QPen(border, 1.0));
        p.drawRoundedRect(r, 8.0, 8.0);

        QFont f = font();
        f.setPointSize(12);
        f.setWeight(t > 0.5 ? QFont::DemiBold : QFont::Medium);
        p.setFont(f);
        p.setPen(fg);
        const QString status = (m_remaining <= 0)
                                   ? QStringLiteral("已满")
                                   : QString("余 %1/%2").arg(m_remaining).arg(m_capacity);
        const QRectF leftRect = r.adjusted(10, 0, -56, 0);
        const QRectF rightRect = r.adjusted(r.width() - 56, 0, -10, 0);
        p.drawText(leftRect, Qt::AlignLeft | Qt::AlignVCenter, m_range);

        f.setPointSize(11);
        f.setWeight(QFont::Medium);
        p.setFont(f);
        p.setPen(subFg);
        p.drawText(rightRect, Qt::AlignRight | Qt::AlignVCenter, status);
    }

private:
    template <typename Setter>
    void animateScalar(QVariantAnimation*& slot, qreal from, qreal to, int ms, Setter setter) {
        if (slot) {
            slot->stop();
            slot->deleteLater();
        }
        slot = new QVariantAnimation(this);
        slot->setDuration(ms);
        slot->setEasingCurve(QEasingCurve::OutExpo);
        slot->setStartValue(from);
        slot->setEndValue(to);
        connect(slot, &QVariantAnimation::valueChanged, this, [this, setter](const QVariant& v) {
            setter(v.toReal());
            update();
        });
        connect(slot, &QObject::destroyed, this, [&slot]() { slot = nullptr; });
        slot->start(QAbstractAnimation::DeleteWhenStopped);
    }

    static QColor blendColor(const QColor& a, const QColor& b, qreal t) {
        return QColor(
            qRound(a.red() + (b.red() - a.red()) * t),
            qRound(a.green() + (b.green() - a.green()) * t),
            qRound(a.blue() + (b.blue() - a.blue()) * t));
    }

    QString m_range;
    int m_remaining = 0;
    int m_capacity = 0;
    bool m_selected = false;
    qreal m_selectProgress = 0.0;
    qreal m_hoverProgress = 0.0;
    qreal m_pressProgress = 0.0;
    QVariantAnimation* m_selectAnim = nullptr;
    QVariantAnimation* m_hoverAnim = nullptr;
    QVariantAnimation* m_pressAnim = nullptr;
};

// 物理弹性选择框覆盖层（通用于时段格与资源座位图）：
// 前70%高速推进、后30%缓速落位，并依据实时速度与加速度驱动弹性压缩和回弹
class ElasticSelectionOverlay : public QWidget {
    Q_OBJECT

public:
    explicit ElasticSelectionOverlay(QWidget* parent = nullptr) : QWidget(parent) {
        setAttribute(Qt::WA_TransparentForMouseEvents, true);
        setAttribute(Qt::WA_NoSystemBackground, true);
        m_tick.setInterval(16);
        connect(&m_tick, &QTimer::timeout, this, &ElasticSelectionOverlay::stepPhysics);
    }

    void setAppearance(qreal cornerRadius, const QMarginsF& insets, int fillAlpha = 24) {
        m_baseRadius = cornerRadius;
        m_insets = insets;
        m_fillAlpha = fillAlpha;
    }

    void clearTarget() {
        m_tick.stop();
        m_hasRect = false;
        m_moving = false;
        m_sPar = 1.0;
        m_vPar = 0.0;
        update();
    }

    void moveToTarget(const QRect& targetRect, bool animate) {
        if (!targetRect.isValid()) return;
        const QRectF adj = QRectF(targetRect).marginsRemoved(m_insets);
        if (!animate || !m_hasRect) {
            m_tick.stop();
            m_hasRect = true;
            m_startCenter = adj.center();
            m_currentCenter = adj.center();
            m_targetCenter = adj.center();
            m_baseSize = adj.size();
            m_dirCos = 1.0;
            m_dirSin = 0.0;

            if (animate) {
                // 首次从无到有选中：轻度压缩后弹性回弹展开
                m_sPar = 0.88;
                m_vPar = 0.0;
                m_distScale = 1.0;
                m_durationSec = 0.01;
                m_elapsedSec = 0.01;
                m_moving = true;
                m_clock.restart();
                m_tick.start();
            } else {
                m_moving = false;
                m_sPar = 1.0;
                m_vPar = 0.0;
            }
            update();
            return;
        }

        m_startCenter = m_currentCenter;
        m_targetCenter = adj.center();
        m_baseSize = adj.size();

        const qreal dx = m_targetCenter.x() - m_startCenter.x();
        const qreal dy = m_targetCenter.y() - m_startCenter.y();
        const qreal dist = qHypot(dx, dy);
        if (dist < 1.0) {
            m_currentCenter = m_targetCenter;
            update();
            return;
        }

        m_dirCos = qAbs(dx) / dist;
        m_dirSin = qAbs(dy) / dist;
        m_distScale = qBound(0.90, dist / 195.0, 1.45);
        m_durationSec = 0.36;
        m_elapsedSec = 0.0;
        m_moving = true;
        m_clock.restart();
        if (!m_tick.isActive()) {
            m_tick.start();
        }
    }

    bool hasTarget() const { return m_hasRect; }
    bool isMoving() const { return m_moving; }
    qreal currentScaleParallel() const { return m_sPar; }

protected:
    void paintEvent(QPaintEvent*) override {
        if (!m_hasRect) return;

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);

        const qreal sPar = m_sPar;
        const qreal sPerp = 1.0 / qMax(0.72, sPar);
        const qreal sx = qPow(sPar, m_dirCos) * qPow(sPerp, m_dirSin);
        const qreal sy = qPow(sPar, m_dirSin) * qPow(sPerp, m_dirCos);

        const qreal w = m_baseSize.width() * sx;
        const qreal h = m_baseSize.height() * sy;
        const QRectF drawRect(m_currentCenter.x() - w * 0.5, m_currentCenter.y() - h * 0.5, w, h);
        const qreal radius = m_baseRadius + 3.0 * qMin(0.35, qAbs(1.0 - sPar)) * 4.0;

        p.setBrush(QColor(47, 91, 255, m_fillAlpha));
        p.setPen(QPen(QColor("#2F5BFF"), 1.9));
        p.drawRoundedRect(drawRect, radius, radius);
    }

private:
    static qreal hermite(qreal t, qreal p0, qreal p1, qreal m0, qreal m1) {
        const qreal t2 = t * t;
        const qreal t3 = t2 * t;
        return (2 * t3 - 3 * t2 + 1) * p0 + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * p1 + (t3 - t2) * m1;
    }

    static qreal hermiteD(qreal t, qreal p0, qreal p1, qreal m0, qreal m1) {
        const qreal t2 = t * t;
        return (6 * t2 - 6 * t) * p0 + (3 * t2 - 4 * t + 1) * m0 + (-6 * t2 + 6 * t) * p1 + (3 * t2 - 2 * t) * m1;
    }

    static qreal hermiteDD(qreal t, qreal p0, qreal p1, qreal m0, qreal m1) {
        return (12 * t - 6) * p0 + (6 * t - 4) * m0 + (-12 * t + 6) * p1 + (6 * t - 2) * m1;
    }

    static void evalTrajectory(qreal u, qreal& p, qreal& v, qreal& a) {
        constexpr qreal splitU = 0.70;
        constexpr qreal splitP = 0.88;
        constexpr qreal splitV = 0.62;
        if (u <= splitU) {
            const qreal tau = qBound(0.0, u / splitU, 1.0);
            p = hermite(tau, 0.0, splitP, 0.0, splitV * splitU);
            v = hermiteD(tau, 0.0, splitP, 0.0, splitV * splitU) / splitU;
            a = hermiteDD(tau, 0.0, splitP, 0.0, splitV * splitU) / (splitU * splitU);
        } else {
            const qreal rem = 1.0 - splitU;
            const qreal tau = qBound(0.0, (u - splitU) / rem, 1.0);
            p = hermite(tau, splitP, 1.0, splitV * rem, 0.0);
            v = hermiteD(tau, splitP, 1.0, splitV * rem, 0.0) / rem;
            a = hermiteDD(tau, splitP, 1.0, splitV * rem, 0.0) / (rem * rem);
        }
    }

    void stepPhysics() {
        const qreal dt = qBound(0.001, m_clock.restart() / 1000.0, 0.033);
        m_elapsedSec += dt;

        const qreal u = qMin(1.0, m_elapsedSec / m_durationSec);
        qreal p = 1.0, v = 0.0, a = 0.0;
        if (m_elapsedSec < m_durationSec) {
            evalTrajectory(u, p, v, a);
        }
        m_currentCenter = m_startCenter + (m_targetCenter - m_startCenter) * p;

        constexpr qreal omega = 32.0;
        constexpr qreal zeta = 0.30;
        constexpr qreal k = omega * omega;
        constexpr qreal c = 2.0 * zeta * omega;

        const qreal aCoef = (a < 0.0) ? 0.036 : 0.010;
        const qreal drive = m_distScale * (0.082 * v + aCoef * a);
        const qreal springAcc = -k * (m_sPar - 1.0) - c * m_vPar + k * drive;
        m_vPar += springAcc * dt;
        m_sPar = qBound(0.74, m_sPar + m_vPar * dt, 1.28);

        if (m_elapsedSec >= m_durationSec && qAbs(m_sPar - 1.0) < 0.003 && qAbs(m_vPar) < 0.03) {
            m_sPar = 1.0;
            m_vPar = 0.0;
            m_currentCenter = m_targetCenter;
            m_moving = false;
            m_tick.stop();
        }
        update();
    }

    QTimer m_tick;
    QElapsedTimer m_clock;
    bool m_hasRect = false;
    bool m_moving = false;
    QPointF m_startCenter;
    QPointF m_currentCenter;
    QPointF m_targetCenter;
    QSizeF m_baseSize;
    qreal m_baseRadius = 8.0;
    QMarginsF m_insets{1.0, 2.0, 1.0, 2.0};
    int m_fillAlpha = 24;
    qreal m_dirCos = 1.0;
    qreal m_dirSin = 0.0;
    qreal m_distScale = 1.0;
    qreal m_durationSec = 0.36;
    qreal m_elapsedSec = 0.0;
    qreal m_sPar = 1.0;
    qreal m_vPar = 0.0;
};

using SlotSelectionOverlay = ElasticSelectionOverlay;
