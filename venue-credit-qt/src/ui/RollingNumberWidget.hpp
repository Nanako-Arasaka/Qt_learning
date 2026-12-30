#pragma once

#include <QColor>
#include <QEasingCurve>
#include <QElapsedTimer>
#include <QFont>
#include <QFontMetricsF>
#include <QPainter>
#include <QTimer>
#include <QVariantAnimation>
#include <QVector>
#include <QWidget>

// 垂直滚动数字控件（对应原 rolling-number / odometer，纯 QPainter 绘制，无 QGraphicsEffect）
class RollingNumberWidget : public QWidget {
    Q_OBJECT

public:
    explicit RollingNumberWidget(QWidget* parent = nullptr) : QWidget(parent) {
        m_tick.setInterval(16);
        connect(&m_tick, &QTimer::timeout, this, &RollingNumberWidget::stepRoll);
        updateFont();
    }

    void setStyleConfig(int pixelSize, QFont::Weight weight, const QColor& color, bool rightAlignDigits = false) {
        m_pixelSize = pixelSize;
        m_weight = weight;
        m_color = color;
        m_rightAlignDigits = rightAlignDigits;
        updateFont();
        updateGeometry();
        update();
    }

    void setTextColor(const QColor& color) {
        m_color = color;
        update();
    }

    void setValueText(const QString& text, bool animate = true) {
        if (m_text == text && !m_cells.isEmpty()) return;

        const QString prev = m_text;
        m_text = text;

        if (!animate || prev.isEmpty()) {
            m_tick.stop();
            m_cells.clear();
            for (const QChar ch : text) {
                m_cells.push_back({ch, ch, false, 0});
            }
            m_rolling = false;
            updateGeometry();
            update();
            return;
        }

        bool okA = false, okB = false;
        const double numPrev = prev.toDouble(&okA);
        const double numNext = text.toDouble(&okB);
        if (okA && okB) {
            m_goingUp = (numNext >= numPrev);
        } else {
            m_goingUp = (text >= prev);
        }

        const int len = qMax(prev.size(), text.size());
        const QString oldPad = m_rightAlignDigits ? prev.rightJustified(len, QChar(' ')) : prev.leftJustified(len, QChar(' '));
        const QString newPad = m_rightAlignDigits ? text.rightJustified(len, QChar(' ')) : text.leftJustified(len, QChar(' '));

        m_cells.clear();
        int delayIdx = 0;
        bool anyRolling = false;
        for (int i = 0; i < len; ++i) {
            const QChar o = oldPad[i];
            const QChar n = newPad[i];
            const bool isDigitChange = (o != n) && (o.isDigit() || n.isDigit());
            Cell cell;
            cell.oldCh = o;
            cell.newCh = n;
            cell.rolling = isDigitChange;
            cell.delayMs = isDigitChange ? qMin(delayIdx * 28, 120) : 0;
            if (isDigitChange) {
                delayIdx++;
                anyRolling = true;
            }
            m_cells.push_back(cell);
        }

        updateGeometry();
        if (!anyRolling) {
            m_rolling = false;
            m_tick.stop();
            update();
            return;
        }

        m_durationMs = 540;
        m_elapsedMs = 0;
        m_rolling = true;
        m_clock.restart();
        if (!m_tick.isActive()) {
            m_tick.start();
        }
        update();
    }

    QString valueText() const { return m_text; }
    bool isRolling() const { return m_rolling; }

    QSize sizeHint() const override {
        const QFontMetricsF fm(m_font);
        qreal w = 0.0;
        for (int i = 0; i < m_cells.size(); ++i) {
            w += cellWidth(fm, m_cells[i].newCh);
        }
        if (m_cells.isEmpty()) {
            w = fm.horizontalAdvance("00");
        }
        const int h = qCeil(fm.height() * 1.40);
        return QSize(qCeil(w) + 4, h);
    }

    QSize minimumSizeHint() const override {
        return sizeHint();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::TextAntialiasing, true);
        p.setFont(m_font);

        const QFontMetricsF fm(m_font);
        const qreal cellH = height();
        qreal x = 0.0;

        for (const auto& cell : m_cells) {
            const qreal w = cellWidth(fm, cell.newCh);
            if (!cell.rolling || !m_rolling) {
                if (cell.newCh != QChar(' ')) {
                    p.setOpacity(1.0);
                    p.setPen(m_color);
                    p.drawText(QRectF(x, 0, w, cellH), Qt::AlignCenter, QString(cell.newCh));
                }
                x += w;
                continue;
            }

            const qreal localMs = qMax(0.0, static_cast<qreal>(m_elapsedMs - cell.delayMs));
            const qreal rawT = qBound(0.0, localMs / static_cast<qreal>(m_durationMs), 1.0);
            const qreal t = QEasingCurve(QEasingCurve::OutExpo).valueForProgress(rawT);

            p.save();
            p.setClipRect(QRectF(x - 1.0, 0.0, w + 2.0, cellH));

            const qreal dir = m_goingUp ? -1.0 : 1.0;
            const qreal oldY = dir * cellH * t;
            const qreal newY = dir * cellH * (t - 1.0);

            if (cell.oldCh != QChar(' ') && t < 0.98) {
                p.setOpacity(1.0 - t);
                p.setPen(m_color);
                p.drawText(QRectF(x, oldY, w, cellH), Qt::AlignCenter, QString(cell.oldCh));
            }
            if (cell.newCh != QChar(' ')) {
                p.setOpacity(qBound(0.0, t * 1.15, 1.0));
                p.setPen(m_color);
                p.drawText(QRectF(x, newY, w, cellH), Qt::AlignCenter, QString(cell.newCh));
            }
            p.restore();

            x += w;
        }
    }

private:
    struct Cell {
        QChar oldCh;
        QChar newCh;
        bool rolling = false;
        int delayMs = 0;
    };

    void updateFont() {
        m_font = font();
        m_font.setFamily("PingFang SC");
        m_font.setPixelSize(m_pixelSize);
        m_font.setWeight(m_weight);
        m_digitAdvance = QFontMetricsF(m_font).horizontalAdvance('0');
    }

    qreal cellWidth(const QFontMetricsF& fm, QChar ch) const {
        if (ch.isDigit()) return m_digitAdvance + 1.0;
        if (ch == QChar(' ')) return m_digitAdvance * 0.45;
        return fm.horizontalAdvance(ch) + 1.0;
    }

    void stepRoll() {
        m_elapsedMs += m_clock.restart();
        int maxEnd = m_durationMs;
        for (const auto& cell : m_cells) {
            if (cell.rolling) {
                maxEnd = qMax(maxEnd, m_durationMs + cell.delayMs);
            }
        }
        if (m_elapsedMs >= maxEnd) {
            m_rolling = false;
            m_tick.stop();
            for (auto& cell : m_cells) {
                cell.rolling = false;
                cell.oldCh = cell.newCh;
            }
        }
        update();
    }

    QString m_text;
    QVector<Cell> m_cells;
    QFont m_font;
    int m_pixelSize = 14;
    QFont::Weight m_weight = QFont::DemiBold;
    QColor m_color{"#0E1420"};
    qreal m_digitAdvance = 8.0;
    bool m_rightAlignDigits = false;
    bool m_goingUp = true;
    bool m_rolling = false;
    int m_durationMs = 540;
    qint64 m_elapsedMs = 0;
    QTimer m_tick;
    QElapsedTimer m_clock;
};

// 已选场地/座位动态胶囊：文字切换时垂直滑入淡入 + 底色/边框平滑过渡（纯 QPainter 绘制）
class AnimatedVenuePill : public QWidget {
    Q_OBJECT

public:
    explicit AnimatedVenuePill(QWidget* parent = nullptr) : QWidget(parent) {
        m_font = font();
        m_font.setFamily("PingFang SC");
        m_font.setPixelSize(14);
        m_font.setWeight(QFont::DemiBold);
    }

    void setDisplay(const QString& text, bool active, bool animate = true) {
        if (m_text == text && m_active == active) return;
        m_prevText = m_text;
        m_text = text;
        m_active = active;

        if (!animate || m_prevText.isEmpty()) {
            m_swapProgress = 1.0;
            m_activeBlend = active ? 1.0 : 0.0;
            updateGeometry();
            update();
            return;
        }

        if (m_anim) {
            m_anim->stop();
            m_anim->deleteLater();
        }
        m_startBlend = m_activeBlend;
        m_targetBlend = active ? 1.0 : 0.0;
        m_swapProgress = 0.0;
        updateGeometry();

        m_anim = new QVariantAnimation(this);
        m_anim->setDuration(300);
        m_anim->setEasingCurve(QEasingCurve::OutExpo);
        m_anim->setStartValue(0.0);
        m_anim->setEndValue(1.0);
        connect(m_anim, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) {
            m_swapProgress = v.toReal();
            m_activeBlend = m_startBlend + (m_targetBlend - m_startBlend) * m_swapProgress;
            update();
        });
        connect(m_anim, &QObject::destroyed, this, [this]() { m_anim = nullptr; });
        m_anim->start(QAbstractAnimation::DeleteWhenStopped);
    }

    QSize sizeHint() const override {
        const QFontMetricsF fm(m_font);
        const qreal w = qMax(fm.horizontalAdvance(m_text), fm.horizontalAdvance(m_prevText));
        return QSize(qCeil(w) + 28, qCeil(fm.height() * 1.45) + 8);
    }

    QSize minimumSizeHint() const override {
        return sizeHint();
    }

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.setRenderHint(QPainter::TextAntialiasing, true);

        const QRectF r = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
        const qreal b = m_activeBlend;
        const QColor bg = blendColor(QColor("#F4F5F7"), QColor("#EFF4FF"), b);
        const QColor border = blendColor(QColor("#E5E7EB"), QColor("#93C5FD"), b);
        const QColor fg = blendColor(QColor("#6B7280"), QColor("#1D39C4"), b);

        p.setBrush(bg);
        p.setPen(QPen(border, 1.0));
        p.drawRoundedRect(r, 8.0, 8.0);

        p.setFont(m_font);
        p.setClipRect(r.adjusted(8, 2, -8, -2));

        const qreal t = m_swapProgress;
        const qreal h = r.height();
        if (t < 0.99 && !m_prevText.isEmpty()) {
            p.setOpacity(1.0 - t);
            p.setPen(fg);
            p.drawText(r.translated(0, -h * 0.55 * t), Qt::AlignCenter, m_prevText);
        }
        p.setOpacity(qBound(0.0, t * 1.15, 1.0));
        p.setPen(fg);
        p.drawText(r.translated(0, h * 0.55 * (1.0 - t)), Qt::AlignCenter, m_text);
    }

private:
    static QColor blendColor(const QColor& a, const QColor& b, qreal t) {
        return QColor(
            qRound(a.red() + (b.red() - a.red()) * t),
            qRound(a.green() + (b.green() - a.green()) * t),
            qRound(a.blue() + (b.blue() - a.blue()) * t));
    }

    QFont m_font;
    QString m_text{"未选择场地/座位"};
    QString m_prevText;
    bool m_active = false;
    qreal m_swapProgress = 1.0;
    qreal m_activeBlend = 0.0;
    qreal m_startBlend = 0.0;
    qreal m_targetBlend = 0.0;
    QVariantAnimation* m_anim = nullptr;
};
