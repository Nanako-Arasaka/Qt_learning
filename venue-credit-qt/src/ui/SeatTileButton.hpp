#pragma once

#include <QAbstractButton>
#include <QEasingCurve>
#include <QEnterEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QVariantAnimation>

// 精绘资源单元卡片（内置 tileOpacity，避免 QGraphicsOpacityEffect 与父卡片投影冲突导致错位）
class SeatTileButton : public QAbstractButton {
    Q_OBJECT
    Q_PROPERTY(qreal tileOpacity READ tileOpacity WRITE setTileOpacity)

  public:
    explicit SeatTileButton(QWidget *parent = nullptr) : QAbstractButton(parent) {
        setMinimumSize(116, 76);
        setMouseTracking(true);
    }

    qreal tileOpacity() const { return m_opacity; }
    void setTileOpacity(qreal opacity) {
        m_opacity = qBound(0.0, opacity, 1.0);
        update();
    }

    void setData(const QString &code, const QString &name, const QString &meta,
                 const QString &state, bool selected) {
        m_code = code;
        m_name = name;
        m_meta = meta;
        m_state = state;
        const bool wasSelected = m_selected;
        m_selected = selected;
        setEnabled(state == "available");

        if (wasSelected != m_selected) {
            animateScalar(m_selectAnim, m_selectProgress, m_selected ? 1.0 : 0.0, 280,
                          [this](qreal v) { m_selectProgress = v; });
        } else {
            m_selectProgress = m_selected ? 1.0 : 0.0;
            update();
        }
    }

  protected:
    void enterEvent(QEnterEvent *event) override {
        if (isEnabled()) {
            animateScalar(m_hoverAnim, m_hoverProgress, 1.0, 180,
                          [this](qreal v) { m_hoverProgress = v; });
        }
        QAbstractButton::enterEvent(event);
    }

    void leaveEvent(QEvent *event) override {
        animateScalar(m_hoverAnim, m_hoverProgress, 0.0, 220,
                      [this](qreal v) { m_hoverProgress = v; });
        QAbstractButton::leaveEvent(event);
    }

    void mousePressEvent(QMouseEvent *event) override {
        if (isEnabled() && event->button() == Qt::LeftButton) {
            animateScalar(m_pressAnim, m_pressProgress, 1.0, 90,
                          [this](qreal v) { m_pressProgress = v; });
        }
        QAbstractButton::mousePressEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent *event) override {
        animateScalar(m_pressAnim, m_pressProgress, 0.0, 200,
                      [this](qreal v) { m_pressProgress = v; });
        QAbstractButton::mouseReleaseEvent(event);
    }

    void paintEvent(QPaintEvent *) override {
        if (m_opacity <= 0.005)
            return;

        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setOpacity(m_opacity);

        const qreal yShift = -1.5 * m_hoverProgress + 2.0 * m_pressProgress;
        const QRectF r = QRectF(rect()).adjusted(2.0, 2.5 + yShift, -2.0, -2.5 + yShift);
        const qreal t = m_selectProgress;
        const qreal h = m_hoverProgress;

        if (h > 0.02 || t > 0.02) {
            QColor shadow(47, 91, 255, qRound(14 * qMax(h * 0.5, t)));
            p.setPen(Qt::NoPen);
            p.setBrush(shadow);
            p.drawRoundedRect(r.translated(0, 2.0), 10.5, 10.5);
        }

        QColor bg(255, 255, 255);
        QColor border(227, 230, 236);
        qreal borderWidth = 1.0;

        if (m_state == "occupied") {
            bg = QColor("#F4F5F7");
            border = QColor("#E5E7EB");
        } else if (m_state == "violated") {
            bg = QColor("#FEF2F2");
            border = QColor("#FECACA");
        } else {
            if (h > 0.001) {
                bg = blendColor(bg, QColor("#F8FAFF"), h);
                border = blendColor(border, QColor("#A5B4FC"), h);
            }
            if (t > 0.001) {
                bg = blendColor(bg, QColor("#EFF4FF"), t);
                border = blendColor(border, QColor("#C7D7FE"), t);
            }
        }

        p.setBrush(bg);
        p.setPen(QPen(border, borderWidth));
        p.drawRoundedRect(r, 10.0, 10.0);

        if (t > 0.02 && m_state == "available") {
            const qreal barH = 26.0 * t;
            const qreal barY = r.center().y() - barH / 2.0;
            p.setPen(Qt::NoPen);
            p.setBrush(QColor("#2F5BFF"));
            p.drawRoundedRect(QRectF(r.left() + 4.0, barY, 3.0, barH), 1.5, 1.5);
        }

        const qreal textLeft = r.left() + 12.0 + 4.0 * t;
        const qreal textRight = r.right() - 12.0;
        const qreal textW = qMax(20.0, textRight - textLeft);

        // 顶行：资源编号 + 状态圆点
        QFont codeFont = font();
        codeFont.setPointSize(10);
        codeFont.setWeight(QFont::Medium);
        p.setFont(codeFont);
        p.setPen(blendColor(QColor("#6B7280"), QColor("#2F5BFF"), t));
        p.drawText(QRectF(textLeft, r.top() + 8, textW - 18, 16), Qt::AlignLeft | Qt::AlignVCenter,
                   m_code);

        QColor dotColor("#16A34A");
        if (m_state == "occupied")
            dotColor = QColor("#9CA3AF");
        else if (m_state == "violated")
            dotColor = QColor("#E53935");
        else if (t > 0.2)
            dotColor = blendColor(QColor("#16A34A"), QColor("#2F5BFF"), t);

        const QPointF dotCenter(r.right() - 13, r.top() + 16);
        if (t > 0.05 && m_state == "available") {
            QColor halo("#2F5BFF");
            halo.setAlphaF(0.20 * t);
            p.setPen(Qt::NoPen);
            p.setBrush(halo);
            p.drawEllipse(dotCenter, 4.0 + 3.5 * t, 4.0 + 3.5 * t);
        }
        p.setPen(Qt::NoPen);
        p.setBrush(dotColor);
        p.drawEllipse(dotCenter, 3.6, 3.6);

        // 中行：资源名称
        QFont nameFont = font();
        nameFont.setPointSize(13);
        nameFont.setWeight(QFont::DemiBold);
        p.setFont(nameFont);
        QColor nameColor = (m_state == "occupied")
                               ? QColor("#9CA3AF")
                               : blendColor(QColor("#0E1420"), QColor("#1D39C4"), t);
        p.setPen(nameColor);
        p.drawText(QRectF(textLeft, r.top() + 26, textW, 20), Qt::AlignLeft | Qt::AlignVCenter,
                   m_name);

        // 底行：位置与属性（超出时自动省略，不截断错位）
        QFont metaFont = font();
        metaFont.setPointSize(11);
        metaFont.setWeight(QFont::Normal);
        p.setFont(metaFont);
        p.setPen(m_state == "violated" ? QColor("#DC2626") : QColor("#6B7280"));
        const QString bottomRaw = (m_state == "occupied")   ? "已占用"
                                  : (m_state == "violated") ? "违约冻结"
                                                            : m_meta;
        const QString bottomText =
            QFontMetricsF(metaFont).elidedText(bottomRaw, Qt::ElideRight, textW);
        p.drawText(QRectF(textLeft, r.top() + 48, textW, 16), Qt::AlignLeft | Qt::AlignVCenter,
                   bottomText);
    }

  private:
    template <typename Setter>
    void animateScalar(QVariantAnimation *&slot, qreal from, qreal to, int ms, Setter setter) {
        if (slot) {
            slot->stop();
            slot->deleteLater();
        }
        slot = new QVariantAnimation(this);
        slot->setDuration(ms);
        slot->setEasingCurve(QEasingCurve::OutExpo);
        slot->setStartValue(from);
        slot->setEndValue(to);
        connect(slot, &QVariantAnimation::valueChanged, this, [this, setter](const QVariant &v) {
            setter(v.toReal());
            update();
        });
        connect(slot, &QObject::destroyed, this, [&slot]() { slot = nullptr; });
        slot->start(QAbstractAnimation::DeleteWhenStopped);
    }

    static QColor blendColor(const QColor &a, const QColor &b, qreal t) {
        return QColor(qRound(a.red() + (b.red() - a.red()) * t),
                      qRound(a.green() + (b.green() - a.green()) * t),
                      qRound(a.blue() + (b.blue() - a.blue()) * t));
    }

    QString m_code;
    QString m_name;
    QString m_meta;
    QString m_state = "available";
    bool m_selected = false;
    qreal m_opacity = 1.0;
    qreal m_selectProgress = 0.0;
    qreal m_hoverProgress = 0.0;
    qreal m_pressProgress = 0.0;
    QVariantAnimation *m_selectAnim = nullptr;
    QVariantAnimation *m_hoverAnim = nullptr;
    QVariantAnimation *m_pressAnim = nullptr;
};
