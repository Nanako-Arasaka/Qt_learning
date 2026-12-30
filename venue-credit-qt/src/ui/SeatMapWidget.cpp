#include "SeatMapWidget.hpp"
#include "RollingNumberWidget.hpp"
#include "SeatTileButton.hpp"
#include "SlotTileButton.hpp"
#include "UiMotion.hpp"

#include <QButtonGroup>
#include <QEasingCurve>
#include <QEvent>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QParallelAnimationGroup>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QScrollArea>
#include <QSet>
#include <QTimer>
#include <QVBoxLayout>

SeatMapWidget::SeatMapWidget(QWidget *parent) : QWidget(parent) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(14);

    // 1. 分类筛选栏（点击滑块丝滑滑动）
    auto *filterRow = new QHBoxLayout();
    m_filterWrap = new QWidget(this);
    m_filterWrap->setObjectName("FilterWrap");
    m_filterWrap->setAttribute(Qt::WA_StyledBackground, true);
    m_filterWrap->setStyleSheet(
        "#FilterWrap { background:#FFFFFF; border:1px solid #E3E6EC; border-radius:10px; }");
    m_filterWrap->installEventFilter(this);

    m_filterIndicator = new QWidget(m_filterWrap);
    m_filterIndicator->setStyleSheet("background:#0E1420; border:none; border-radius:7px;");

    auto *segLayout = new QHBoxLayout(m_filterWrap);
    segLayout->setContentsMargins(4, 4, 4, 4);
    segLayout->setSpacing(4);

    m_filterGroup = new QButtonGroup(this);
    m_filterGroup->setExclusive(true);

    struct FilterItem {
        QString key;
        QString label;
    };
    const QList<FilterItem> filters = {
        {"ALL", "全部资源"},
        {"SEAT", "自习室座位"},
        {"COURT", "体育场馆"},
    };
    for (int i = 0; i < filters.size(); ++i) {
        auto *btn = new QPushButton(filters[i].label, m_filterWrap);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet("QPushButton { background:transparent; border:none; padding:6px 14px; "
                           "font-weight:500; color:#4B5563; }"
                           "QPushButton:checked { color:#FFFFFF; font-weight:600; }"
                           "QPushButton:hover:!checked { color:#0E1420; }");
        m_filterGroup->addButton(btn, i);
        m_filterButtons.append(btn);
        connect(btn, &QPushButton::clicked, this, [this, i, key = filters[i].key]() {
            m_activeFilterIdx = i;
            moveFilterIndicator(i, true);
            setFilterType(key);
        });
        segLayout->addWidget(btn);
    }
    m_filterIndicator->lower();
    filterRow->addWidget(m_filterWrap);
    filterRow->addStretch();
    root->addLayout(filterRow);

    // 2. 时段余量卡片（物理滑移压缩与回弹）
    auto *slotCard = new QFrame(this);
    slotCard->setObjectName("SlotCard");
    slotCard->setProperty("card", true);
    auto *slotLayout = new QVBoxLayout(slotCard);
    slotLayout->setContentsMargins(16, 14, 16, 14);
    slotLayout->setSpacing(8);

    auto *slotHeader = new QHBoxLayout();
    auto *slotTitle = new QLabel("选择预约时段", slotCard);
    slotTitle->setProperty("sectionTitle", true);
    auto *slotHint = new QLabel("左闭右开区间 [start, end)", slotCard);
    slotHint->setProperty("muted", true);
    slotHeader->addWidget(slotTitle);
    slotHeader->addStretch();
    slotHeader->addWidget(slotHint);
    slotLayout->addLayout(slotHeader);

    m_slotCanvas = new QWidget(slotCard);
    m_slotCanvas->installEventFilter(this);
    m_slotGrid = new QGridLayout(m_slotCanvas);
    m_slotGrid->setContentsMargins(10, 10, 10, 10);
    m_slotGrid->setSpacing(8);
    m_slotOverlay = new SlotSelectionOverlay(m_slotCanvas);
    m_slotOverlay->raise();
    slotLayout->addWidget(m_slotCanvas);
    root->addWidget(slotCard);

    // 3. 座位 / 场地网格卡片
    auto *seatCard = new QFrame(this);
    seatCard->setObjectName("SeatCard");
    seatCard->setProperty("card", true);
    auto *seatLayout = new QVBoxLayout(seatCard);
    seatLayout->setContentsMargins(16, 14, 16, 14);
    seatLayout->setSpacing(12);

    auto *seatHeader = new QHBoxLayout();
    seatHeader->setSpacing(6);
    auto *seatTitle = new QLabel("资源座位图", seatCard);
    seatTitle->setProperty("sectionTitle", true);
    seatHeader->addWidget(seatTitle);
    seatHeader->addStretch();

    auto addLegend = [&](const QString &dotHex, const QString &text) {
        auto *wrap = new QWidget(seatCard);
        auto *l = new QHBoxLayout(wrap);
        l->setContentsMargins(6, 3, 8, 3);
        l->setSpacing(5);
        auto *dot = new QLabel(wrap);
        dot->setFixedSize(7, 7);
        dot->setStyleSheet(QString("background-color:%1; border-radius:3px;").arg(dotHex));
        auto *lbl = new QLabel(text, wrap);
        lbl->setStyleSheet("font-size:11px; color:#4B5563; font-weight:500;");
        l->addWidget(dot);
        l->addWidget(lbl);
        wrap->setStyleSheet(
            "background-color:#F8FAFC; border:1px solid #E3E6EC; border-radius:6px;");
        seatHeader->addWidget(wrap);
    };
    addLegend("#16A34A", "空闲");
    addLegend("#2F5BFF", "已选");
    addLegend("#9CA3AF", "占用");
    addLegend("#E53935", "违约");
    seatLayout->addLayout(seatHeader);

    auto *seatScroll = new QScrollArea(seatCard);
    seatScroll->setWidgetResizable(true);
    seatScroll->setFrameShape(QFrame::NoFrame);
    seatScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    seatScroll->setStyleSheet("QScrollArea { background:transparent; } QScrollArea > QWidget > "
                              "QWidget { background:transparent; }");
    seatScroll->setMinimumHeight(210);

    m_seatCanvas = new QWidget();
    m_seatCanvas->setMinimumHeight(250);
    m_seatCanvas->installEventFilter(this);

    m_emptyLabel = new QLabel("无匹配资源", m_seatCanvas);
    m_emptyLabel->setProperty("muted", true);
    m_emptyLabel->setAlignment(Qt::AlignCenter);
    m_emptyLabel->hide();

    m_seatOverlay = new ElasticSelectionOverlay(m_seatCanvas);
    m_seatOverlay->setAppearance(10.0, QMarginsF(2.0, 2.5, 2.0, 2.5), 16);
    m_seatOverlay->raise();

    seatScroll->setWidget(m_seatCanvas);
    seatLayout->addWidget(seatScroll, 1);
    root->addWidget(seatCard, 1);

    // 4. 底部已选场地与时段确认栏（独立占位 + 大号滚动数字，永不被上方挤压裁切）
    m_actionCard = new AccentCardFrame(this);
    m_actionCard->setObjectName("ActionCard");
    m_actionCard->setProperty("card", true);
    m_actionCard->setMinimumHeight(112);
    auto *actionLayout = new QHBoxLayout(m_actionCard);
    actionLayout->setContentsMargins(22, 18, 22, 18);
    actionLayout->setSpacing(16);

    m_summaryBox = new QWidget(m_actionCard);
    auto *sumLayout = new QVBoxLayout(m_summaryBox);
    sumLayout->setContentsMargins(0, 0, 0, 0);
    sumLayout->setSpacing(10);

    auto *pillRow = new QHBoxLayout();
    pillRow->setSpacing(10);
    auto *tagPrefix = new QLabel("当前选择", m_summaryBox);
    tagPrefix->setStyleSheet("font-size:13px; color:#6B7280; font-weight:500;");

    m_selectedVenuePill = new AnimatedVenuePill(m_summaryBox);
    m_selectedVenuePill->setDisplay("未选择场地/座位", false, false);

    m_selectedTimePill = new QWidget(m_summaryBox);
    m_selectedTimePill->setObjectName("SelectedTimePill");
    m_selectedTimePill->setAttribute(Qt::WA_StyledBackground, true);
    m_selectedTimePill->setStyleSheet(
        "#SelectedTimePill { background:#EFF4FF; border:1px solid #BFDBFE; border-radius:8px; }");
    auto *timePillLayout = new QHBoxLayout(m_selectedTimePill);
    timePillLayout->setContentsMargins(12, 5, 12, 5);
    timePillLayout->setSpacing(6);
    auto *timePrefix = new QLabel("时段", m_selectedTimePill);
    timePrefix->setStyleSheet("font-size:12px; color:#2F5BFF; font-weight:600;");
    m_timeRoller = new RollingNumberWidget(m_selectedTimePill);
    m_timeRoller->setStyleConfig(16, QFont::DemiBold, QColor("#2F5BFF"), false);
    m_timeRoller->setValueText("14:00-16:00", false);
    timePillLayout->addWidget(timePrefix);
    timePillLayout->addWidget(m_timeRoller);

    auto *remainPill = new QWidget(m_summaryBox);
    remainPill->setObjectName("RemainPill");
    remainPill->setAttribute(Qt::WA_StyledBackground, true);
    remainPill->setStyleSheet(
        "#RemainPill { background:#F8FAFC; border:1px solid #E3E6EC; border-radius:8px; }");
    auto *remainLayout = new QHBoxLayout(remainPill);
    remainLayout->setContentsMargins(10, 5, 10, 5);
    remainLayout->setSpacing(5);
    auto *remainPrefix = new QLabel("剩余名额", remainPill);
    remainPrefix->setStyleSheet("font-size:12px; color:#6B7280; font-weight:500;");
    m_remainRoller = new RollingNumberWidget(remainPill);
    m_remainRoller->setStyleConfig(16, QFont::DemiBold, QColor("#0E1420"), true);
    m_remainRoller->setValueText("0", false);
    remainLayout->addWidget(remainPrefix);
    remainLayout->addWidget(m_remainRoller);

    pillRow->addWidget(tagPrefix);
    pillRow->addWidget(m_selectedVenuePill);
    pillRow->addWidget(m_selectedTimePill);
    pillRow->addWidget(remainPill);
    pillRow->addStretch();

    m_summaryMetaLabel = new QLabel(
        "请在上方座位图中点选一个空闲资源，确认后将进入「当前预约」界面核销", m_summaryBox);
    m_summaryMetaLabel->setStyleSheet("font-size:12px; color:#6B7280;");

    sumLayout->addLayout(pillRow);
    sumLayout->addWidget(m_summaryMetaLabel);

    m_bookButton = new QPushButton("确认预约并锁座", m_actionCard);
    m_bookButton->setProperty("variant", "primary");
    m_bookButton->setMinimumSize(176, 48);
    m_bookButton->setCursor(Qt::PointingHandCursor);
    m_bookButton->setEnabled(false);

    connect(m_bookButton, &QPushButton::clicked, this, [this]() {
        if (!m_selectedCode.isEmpty() && !m_selectedSlot.isEmpty()) {
            m_actionCard->flashAccent(QColor("#2F5BFF"));
            emit bookingRequested(m_selectedCode, m_selectedSlot);
        }
    });

    actionLayout->addWidget(m_summaryBox, 1);
    actionLayout->addWidget(m_bookButton, 0, Qt::AlignVCenter);
    root->addWidget(m_actionCard);
}

void SeatMapWidget::setResources(const QList<ResourceTileData> &resources) {
    m_resources = resources;
    syncTileWidgets();
    layoutTiles(false);
    updateSummary(false);
}

void SeatMapWidget::setTimeSlots(const QList<TimeSlotData> &slotsList) {
    m_slots = slotsList;
    if (!m_slots.isEmpty() && m_selectedSlot.isEmpty()) {
        m_selectedSlot = m_slots.first().range;
    }
    syncSlotWidgets();
    updateSummary(false);
}

void SeatMapWidget::setFilterType(const QString &type) {
    if (m_filterType == type)
        return;
    m_filterType = type;

    const int targetIdx = (type == "SEAT") ? 1 : (type == "COURT") ? 2 : 0;
    if (targetIdx != m_activeFilterIdx && targetIdx < m_filterButtons.size()) {
        m_activeFilterIdx = targetIdx;
        m_filterButtons[targetIdx]->setChecked(true);
        moveFilterIndicator(targetIdx, true);
    }

    layoutTiles(true);
    updateSummary(false);
}

void SeatMapWidget::setKeyword(const QString &keyword) {
    const QString trimmed = keyword.trimmed();
    if (m_keyword == trimmed)
        return;
    m_keyword = trimmed;
    layoutTiles(true);
    updateSummary(false);
}

void SeatMapWidget::setResourceState(const QString &code, const QString &state) {
    for (auto &item : m_resources) {
        if (item.code == code) {
            item.state = state;
            if (auto *btn = m_tileButtons.value(code, nullptr)) {
                updateTilePresentation(btn, item);
            }
            break;
        }
    }
    if (m_selectedCode == code && state != "available") {
        m_selectedCode.clear();
        m_seatOverlay->clearTarget();
    }
    updateSummary(true);
}

QString SeatMapWidget::selectedResourceCode() const { return m_selectedCode; }

QString SeatMapWidget::selectedResourceName() const {
    for (const auto &item : m_resources) {
        if (item.code == m_selectedCode) {
            return item.name;
        }
    }
    return {};
}

QString SeatMapWidget::selectedTimeRange() const { return m_selectedSlot; }

bool SeatMapWidget::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_seatCanvas && event->type() == QEvent::Resize) {
        layoutTiles(false);
        m_seatOverlay->setGeometry(m_seatCanvas->rect());
        m_seatOverlay->raise();
        if (!m_seatOverlay->isMoving()) {
            moveSeatIndicator(false);
        }
    } else if (watched == m_filterWrap &&
               (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        QTimer::singleShot(0, this, [this]() { moveFilterIndicator(m_activeFilterIdx, false); });
    } else if (watched == m_slotCanvas &&
               (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        m_slotOverlay->setGeometry(m_slotCanvas->rect());
        m_slotOverlay->raise();
        if (!m_slotOverlay->isMoving()) {
            QTimer::singleShot(0, this, [this]() { moveSlotIndicator(false); });
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SeatMapWidget::moveFilterIndicator(int index, bool animate) {
    if (!m_filterIndicator || index < 0 || index >= m_filterButtons.size())
        return;
    const QRect target = m_filterButtons[index]->geometry();
    if (!target.isValid())
        return;

    if (m_indicatorAnim) {
        m_indicatorAnim->stop();
        m_indicatorAnim->deleteLater();
        m_indicatorAnim = nullptr;
    }

    if (!animate || !m_filterIndicator->geometry().isValid() || m_filterIndicator->width() == 0) {
        m_filterIndicator->setGeometry(target);
        return;
    }

    m_indicatorAnim = new QPropertyAnimation(m_filterIndicator, "geometry", this);
    m_indicatorAnim->setDuration(320);
    m_indicatorAnim->setEasingCurve(QEasingCurve::OutExpo);
    m_indicatorAnim->setStartValue(m_filterIndicator->geometry());
    m_indicatorAnim->setEndValue(target);
    connect(m_indicatorAnim, &QObject::destroyed, this, [this]() { m_indicatorAnim = nullptr; });
    m_indicatorAnim->start(QAbstractAnimation::DeleteWhenStopped);
}

void SeatMapWidget::syncSlotWidgets() {
    while (QLayoutItem *item = m_slotGrid->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    m_slotButtons.clear();

    const int cols = 3;
    for (int i = 0; i < m_slots.size(); ++i) {
        const auto &s = m_slots[i];
        auto *btn = new SlotTileButton(m_slotCanvas);
        btn->setCursor(s.remaining > 0 ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
        m_slotButtons.append(btn);

        connect(btn, &SlotTileButton::clicked, this, [this, range = s.range]() {
            if (m_selectedSlot == range)
                return;
            m_selectedSlot = range;
            updateSlotStates();
            moveSlotIndicator(true);
            updateSummary(true);
            emit selectionChanged();
        });

        m_slotGrid->addWidget(btn, i / cols, i % cols);
    }
    m_slotOverlay->raise();
    updateSlotStates();
    QTimer::singleShot(0, this, [this]() { moveSlotIndicator(false); });
}

void SeatMapWidget::moveSlotIndicator(bool animate) {
    if (!m_slotOverlay || !m_slotCanvas)
        return;
    m_slotOverlay->setGeometry(m_slotCanvas->rect());
    m_slotOverlay->raise();
    for (int i = 0; i < m_slots.size() && i < m_slotButtons.size(); ++i) {
        if (m_slots[i].range == m_selectedSlot && m_slots[i].remaining > 0) {
            m_slotOverlay->moveToTarget(m_slotButtons[i]->geometry(), animate);
            return;
        }
    }
}

void SeatMapWidget::updateSlotStates() {
    for (int i = 0; i < m_slots.size() && i < m_slotButtons.size(); ++i) {
        const auto &s = m_slots[i];
        m_slotButtons[i]->setData(s.range, s.remaining, s.capacity, s.range == m_selectedSlot);
    }
}

void SeatMapWidget::syncTileWidgets() {
    QSet<QString> keep;
    for (const auto &r : m_resources) {
        keep.insert(r.code);
        auto *btn = m_tileButtons.value(r.code, nullptr);
        if (!btn) {
            btn = new SeatTileButton(m_seatCanvas);
            btn->setProperty("seatTile", true);
            m_tileButtons.insert(r.code, btn);

            connect(btn, &SeatTileButton::clicked, this, [this, code = r.code]() {
                m_selectedCode = (m_selectedCode == code) ? QString() : code;
                for (const auto &item : m_resources) {
                    if (auto *tile = m_tileButtons.value(item.code, nullptr)) {
                        updateTilePresentation(tile, item);
                    }
                }
                moveSeatIndicator(true);
                updateSummary(true);
                emit selectionChanged();
            });
        }
        updateTilePresentation(btn, r);
    }

    for (auto it = m_tileButtons.begin(); it != m_tileButtons.end();) {
        if (!keep.contains(it.key())) {
            it.value()->deleteLater();
            it = m_tileButtons.erase(it);
        } else {
            ++it;
        }
    }
    m_seatOverlay->raise();
}

void SeatMapWidget::moveSeatIndicator(bool animate) {
    if (!m_seatOverlay || !m_seatCanvas)
        return;
    m_seatOverlay->setGeometry(m_seatCanvas->rect());
    m_seatOverlay->raise();
    if (m_selectedCode.isEmpty()) {
        m_seatOverlay->clearTarget();
        return;
    }
    if (auto *btn = m_tileButtons.value(m_selectedCode, nullptr)) {
        if (btn->isVisible()) {
            m_seatOverlay->moveToTarget(btn->geometry(), animate);
            return;
        }
    }
    m_seatOverlay->clearTarget();
}

void SeatMapWidget::updateTilePresentation(SeatTileButton *btn, const ResourceTileData &r) {
    const QString meta = QString("%1 · %2").arg(r.zone, r.feature);
    btn->setData(r.code, r.name, meta, r.state, r.code == m_selectedCode);
    btn->setCursor(r.state == "available" ? Qt::PointingHandCursor : Qt::ForbiddenCursor);
}

void SeatMapWidget::layoutTiles(bool animate) {
    if (!m_seatCanvas)
        return;

    if (m_filterAnim) {
        m_filterAnim->stop();
        m_filterAnim->deleteLater();
        m_filterAnim = nullptr;
    }

    const int cols = 3;
    const int gap = 10;
    const int canvasW = qMax(380, m_seatCanvas->width());
    const int tileW = (canvasW - gap * (cols - 1)) / cols;
    const int tileH = 76;

    QList<const ResourceTileData *> visible;
    QSet<QString> visibleCodes;
    for (const auto &r : m_resources) {
        if (m_filterType != "ALL" && r.type != m_filterType) {
            continue;
        }
        if (!m_keyword.isEmpty()) {
            const bool matched = r.code.contains(m_keyword, Qt::CaseInsensitive) ||
                                 r.name.contains(m_keyword, Qt::CaseInsensitive) ||
                                 r.zone.contains(m_keyword, Qt::CaseInsensitive);
            if (!matched) {
                continue;
            }
        }
        visible.append(&r);
        visibleCodes.insert(r.code);
    }

    if (visible.isEmpty()) {
        m_emptyLabel->setGeometry(0, 40, canvasW, 40);
        m_emptyLabel->show();
    } else {
        m_emptyLabel->hide();
    }

    const int rows = qMax(1, (visible.size() + cols - 1) / cols);
    m_seatCanvas->setMinimumHeight(rows * tileH + qMax(0, rows - 1) * gap + 4);

    if (!animate) {
        for (int i = 0; i < visible.size(); ++i) {
            if (auto *btn = m_tileButtons.value(visible[i]->code, nullptr)) {
                const int x = (i % cols) * (tileW + gap);
                const int y = (i / cols) * (tileH + gap);
                btn->setGeometry(x, y, tileW, tileH);
                btn->setTileOpacity(1.0);
                btn->show();
            }
        }
        for (auto it = m_tileButtons.begin(); it != m_tileButtons.end(); ++it) {
            if (!visibleCodes.contains(it.key())) {
                it.value()->hide();
            }
        }
        moveSeatIndicator(false);
        return;
    }

    // 筛选动画期间先收起弹性选框，动画完成后若选中项仍可见则平滑恢复
    m_seatOverlay->clearTarget();

    auto *group = new QParallelAnimationGroup(this);
    m_filterAnim = group;

    for (int i = 0; i < visible.size(); ++i) {
        const QString code = visible[i]->code;
        auto *btn = m_tileButtons.value(code, nullptr);
        if (!btn)
            continue;

        const QPoint targetPos((i % cols) * (tileW + gap), (i / cols) * (tileH + gap));
        const bool wasVisible = btn->isVisible() && btn->tileOpacity() > 0.05;

        btn->resize(tileW, tileH);
        if (wasVisible) {
            const QPoint currentPos = btn->pos();
            if (currentPos != targetPos) {
                auto *moveAnim = new QPropertyAnimation(btn, "pos", group);
                moveAnim->setDuration(460);
                moveAnim->setStartValue(currentPos);
                moveAnim->setEndValue(targetPos);
                moveAnim->setEasingCurve(QEasingCurve::OutExpo);
                group->addAnimation(moveAnim);
            }
            if (btn->tileOpacity() < 1.0) {
                auto *fadeIn = new QPropertyAnimation(btn, "tileOpacity", group);
                fadeIn->setDuration(320);
                fadeIn->setStartValue(btn->tileOpacity());
                fadeIn->setEndValue(1.0);
                fadeIn->setEasingCurve(QEasingCurve::OutExpo);
                group->addAnimation(fadeIn);
            }
        } else {
            btn->move(targetPos + QPoint(0, 10));
            btn->setTileOpacity(0.0);
            btn->show();

            auto *moveIn = new QPropertyAnimation(btn, "pos", group);
            moveIn->setDuration(380);
            moveIn->setStartValue(targetPos + QPoint(0, 10));
            moveIn->setEndValue(targetPos);
            moveIn->setEasingCurve(QEasingCurve::OutExpo);
            group->addAnimation(moveIn);

            auto *fadeIn = new QPropertyAnimation(btn, "tileOpacity", group);
            fadeIn->setDuration(360);
            fadeIn->setStartValue(0.0);
            fadeIn->setEndValue(1.0);
            fadeIn->setEasingCurve(QEasingCurve::OutExpo);
            group->addAnimation(fadeIn);
        }
        btn->raise();
    }

    for (auto it = m_tileButtons.begin(); it != m_tileButtons.end(); ++it) {
        if (visibleCodes.contains(it.key()))
            continue;
        auto *btn = it.value();
        if (!btn->isVisible())
            continue;

        auto *fadeOut = new QPropertyAnimation(btn, "tileOpacity", group);
        fadeOut->setDuration(240);
        fadeOut->setStartValue(btn->tileOpacity());
        fadeOut->setEndValue(0.0);
        fadeOut->setEasingCurve(QEasingCurve::OutCubic);
        connect(fadeOut, &QAbstractAnimation::finished, btn, [btn]() {
            if (btn->tileOpacity() <= 0.01) {
                btn->hide();
            }
        });
        group->addAnimation(fadeOut);
    }

    connect(group, &QAbstractAnimation::finished, this, [this, group]() {
        if (m_filterAnim == group) {
            m_filterAnim = nullptr;
            moveSeatIndicator(true);
        }
    });
    group->start(QAbstractAnimation::DeleteWhenStopped);
}

void SeatMapWidget::updateSummary(bool animateChange) {
    ResourceTileData selectedItem;
    bool found = false;
    for (const auto &r : m_resources) {
        if (r.code == m_selectedCode) {
            selectedItem = r;
            found = true;
            break;
        }
    }

    int slotRemaining = 0;
    for (const auto &s : m_slots) {
        if (s.range == m_selectedSlot) {
            slotRemaining = s.remaining;
            break;
        }
    }

    const QString key = QString("%1|%2").arg(m_selectedCode, m_selectedSlot);
    const bool changed = (key != m_lastSummaryKey);
    m_lastSummaryKey = key;

    m_timeRoller->setValueText(m_selectedSlot, animateChange);
    m_remainRoller->setValueText(QString::number(slotRemaining), animateChange);

    if (!found) {
        m_selectedVenuePill->setDisplay("未选择场地/座位", false, animateChange);
        m_summaryMetaLabel->setText(
            "请在上方座位图中点选一个空闲资源，确认后将进入「当前预约」界面核销");
        m_bookButton->setEnabled(false);
    } else {
        m_selectedVenuePill->setDisplay(
            QString("%1 · %2").arg(selectedItem.code, selectedItem.name), true, animateChange);
        m_summaryMetaLabel->setText(
            QString("区域：%1  ·  属性：%2  ·  锁座后请在「当前预约」按时签到核销")
                .arg(selectedItem.zone, selectedItem.feature));
        m_bookButton->setEnabled(true);
    }

    if (animateChange && changed && m_actionCard->isVisible()) {
        m_actionCard->flashAccent(QColor("#2F5BFF"));
    }
}
