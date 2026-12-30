#include "CreditPanel.hpp"
#include "RollingNumberWidget.hpp"
#include "UiMotion.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

CreditPanel::CreditPanel(QWidget *parent) : QWidget(parent) {
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(16);

    // 顶排双卡：左（信用分主卡）+ 右（当前预约与核销操作卡）
    auto *topRow = new QHBoxLayout();
    topRow->setSpacing(16);

    // 1. 深墨信用分主卡
    auto *heroCard = new QFrame(this);
    heroCard->setObjectName("CreditHeroCard");
    auto *heroLayout = new QVBoxLayout(heroCard);
    heroLayout->setContentsMargins(20, 18, 20, 18);
    heroLayout->setSpacing(12);

    auto *userRow = new QHBoxLayout();
    auto *userInfo = new QVBoxLayout();
    userInfo->setSpacing(3);
    m_userNameLabel = new QLabel("张同学", heroCard);
    m_userNameLabel->setStyleSheet("font-size: 17px; font-weight: 600;");
    m_identityLabel = new QLabel("证件号 20230001", heroCard);
    m_identityLabel->setStyleSheet("font-size: 12px; color: #9CA3AF;");
    userInfo->addWidget(m_userNameLabel);
    userInfo->addWidget(m_identityLabel);

    m_badgeLabel = new QLabel("信用良好", heroCard);
    m_badgeLabel->setObjectName("CreditBadge");
    m_badgeLabel->setProperty("creditLevel", "good");

    userRow->addLayout(userInfo);
    userRow->addStretch();
    userRow->addWidget(m_badgeLabel, 0, Qt::AlignTop);
    heroLayout->addLayout(userRow);

    auto *scoreRow = new QHBoxLayout();
    scoreRow->setSpacing(8);
    m_scoreRoller = new RollingNumberWidget(heroCard);
    m_scoreRoller->setStyleConfig(36, QFont::DemiBold, QColor("#FFFFFF"), true);
    m_scoreRoller->setValueText("100", false);
    auto *scoreUnit = new QLabel("/ 100 分（低于 60 禁止预约）", heroCard);
    scoreUnit->setStyleSheet("font-size: 12px; color: #9CA3AF; padding-bottom: 5px;");
    scoreRow->addWidget(m_scoreRoller);
    scoreRow->addWidget(scoreUnit, 0, Qt::AlignBottom);
    scoreRow->addStretch();
    heroLayout->addLayout(scoreRow);

    m_scoreBar = new QProgressBar(heroCard);
    m_scoreBar->setObjectName("CreditBar");
    m_scoreBar->setRange(0, 1000);
    m_scoreBar->setValue(1000);
    m_scoreBar->setTextVisible(false);
    heroLayout->addWidget(m_scoreBar);
    heroLayout->addStretch();

    // 2. 当前预约与核销卡
    m_resCard = new AccentCardFrame(this);
    m_resCard->setObjectName("ResCard");
    m_resCard->setProperty("card", true);
    auto *resLayout = new QVBoxLayout(m_resCard);
    resLayout->setContentsMargins(20, 18, 20, 18);
    resLayout->setSpacing(10);

    auto *resTop = new QHBoxLayout();
    auto *resTitle = new QLabel("当前预约与核销", m_resCard);
    resTitle->setProperty("sectionTitle", true);
    m_resStateLabel = new QLabel("暂无预约", m_resCard);
    m_resStateLabel->setProperty("resState", "COMPLETED");
    resTop->addWidget(resTitle);
    resTop->addStretch();
    resTop->addWidget(m_resStateLabel);
    resLayout->addLayout(resTop);

    m_resNoLabel = new QLabel("单号：--", m_resCard);
    m_resNoLabel->setProperty("muted", true);
    m_resInfoLabel = new QLabel("当前暂无进行中的预约，可前往「场地预约」选座下单", m_resCard);
    m_resInfoLabel->setStyleSheet("font-size: 14px; font-weight: 600; color: #0E1420;");
    m_resCodeLabel = new QLabel("核销凭证码：--", m_resCard);
    m_resCodeLabel->setStyleSheet("font-size: 12px; color: #2F5BFF; font-weight: 500;");

    resLayout->addWidget(m_resNoLabel);
    resLayout->addWidget(m_resInfoLabel);
    resLayout->addWidget(m_resCodeLabel);
    resLayout->addStretch();

    auto *btnRow = new QHBoxLayout();
    btnRow->setSpacing(8);
    m_checkinBtn = new QPushButton("签到核销", m_resCard);
    m_checkinBtn->setProperty("variant", "primary");
    m_checkinBtn->setCursor(Qt::PointingHandCursor);
    m_completeBtn = new QPushButton("结束离场", m_resCard);
    m_completeBtn->setProperty("variant", "secondary");
    m_completeBtn->setCursor(Qt::PointingHandCursor);
    m_timeoutBtn = new QPushButton("模拟超时违约", m_resCard);
    m_timeoutBtn->setProperty("variant", "danger");
    m_timeoutBtn->setCursor(Qt::PointingHandCursor);
    m_goBookingBtn = new QPushButton("去预约", m_resCard);
    m_goBookingBtn->setProperty("variant", "secondary");
    m_goBookingBtn->setCursor(Qt::PointingHandCursor);

    connect(m_checkinBtn, &QPushButton::clicked, this, &CreditPanel::checkinClicked);
    connect(m_completeBtn, &QPushButton::clicked, this, &CreditPanel::completeClicked);
    connect(m_timeoutBtn, &QPushButton::clicked, this, &CreditPanel::simulateTimeoutClicked);
    connect(m_goBookingBtn, &QPushButton::clicked, this, &CreditPanel::backToBookingClicked);

    btnRow->addWidget(m_checkinBtn);
    btnRow->addWidget(m_completeBtn);
    btnRow->addWidget(m_timeoutBtn);
    btnRow->addStretch();
    btnRow->addWidget(m_goBookingBtn);
    resLayout->addLayout(btnRow);

    topRow->addWidget(heroCard, 4);
    topRow->addWidget(m_resCard, 6);
    root->addLayout(topRow);

    // 3. 底部全宽信用流水记录卡片
    m_ledgerCard = new AccentCardFrame(this);
    m_ledgerCard->setObjectName("LedgerCard");
    m_ledgerCard->setProperty("card", true);
    auto *ledgerLayout = new QVBoxLayout(m_ledgerCard);
    ledgerLayout->setContentsMargins(20, 16, 20, 16);
    ledgerLayout->setSpacing(10);

    auto *ledgerHeader = new QHBoxLayout();
    auto *ledgerTitle = new QLabel("信用流水记录", m_ledgerCard);
    ledgerTitle->setProperty("sectionTitle", true);
    auto *ledgerHint = new QLabel("所有扣分与履约加分均记录于此", m_ledgerCard);
    ledgerHint->setProperty("muted", true);
    ledgerHeader->addWidget(ledgerTitle);
    ledgerHeader->addStretch();
    ledgerHeader->addWidget(ledgerHint);
    ledgerLayout->addLayout(ledgerHeader);

    m_ledgerTable = new QTableWidget(0, 4, m_ledgerCard);
    m_ledgerTable->setHorizontalHeaderLabels({"时间", "分值变动", "变更后信用分", "流水说明"});
    m_ledgerTable->verticalHeader()->setVisible(false);
    m_ledgerTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_ledgerTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_ledgerTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_ledgerTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_ledgerTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_ledgerTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    ledgerLayout->addWidget(m_ledgerTable, 1);

    root->addWidget(m_ledgerCard, 1);
}

void CreditPanel::setUserCredit(const QString &identityNo, const QString &name, int score) {
    m_userNameLabel->setText(name);
    m_identityLabel->setText(QString("证件号 %1").arg(identityNo));
    m_scoreRoller->setValueText(QString::number(score), score != m_displayedScore);
    UiMotion::animateProgressBar(m_scoreBar, m_displayedScore, score);
    m_displayedScore = score;

    QString level = "good";
    QString badge = "信用良好";
    if (score < 60) {
        level = "blocked";
        badge = "低分受限";
    } else if (score < 80) {
        level = "warning";
        badge = "信用预警";
    }
    m_badgeLabel->setText(badge);
    m_badgeLabel->setProperty("creditLevel", level);
    m_scoreBar->setProperty("creditLevel", level);
    repolish(m_badgeLabel);
    repolish(m_scoreBar);
}

void CreditPanel::setActiveReservation(const ActiveReservationView &reservation) {
    if (reservation.reservationNo.isEmpty()) {
        m_lastResState.clear();
        m_resNoLabel->setText("单号：--");
        m_resInfoLabel->setText("当前暂无进行中的预约，可前往「场地预约」选座下单");
        m_resCodeLabel->setText("核销凭证码：--");
        m_resStateLabel->setText("暂无预约");
        m_resStateLabel->setProperty("resState", "COMPLETED");
        repolish(m_resStateLabel);
        m_checkinBtn->setEnabled(false);
        m_completeBtn->setEnabled(false);
        m_timeoutBtn->setEnabled(false);
        m_goBookingBtn->setVisible(true);
        return;
    }

    m_resNoLabel->setText(QString("预约单号：%1").arg(reservation.reservationNo));
    m_resInfoLabel->setText(
        QString("%1  ·  %2").arg(reservation.resourceName, reservation.timeRange));
    m_resCodeLabel->setText(QString("核销凭证码：SV-%1").arg(reservation.reservationNo.right(6)));
    m_resStateLabel->setText(stateText(reservation.state));
    m_resStateLabel->setProperty("resState", reservation.state);
    repolish(m_resStateLabel);

    if (m_lastResState != reservation.state) {
        m_lastResState = reservation.state;
        const QColor flashColor =
            (reservation.state == "VIOLATED") ? QColor("#E53935")
            : (reservation.state == "IN_USE" || reservation.state == "COMPLETED")
                ? QColor("#16A34A")
                : QColor("#2F5BFF");
        m_resCard->flashAccent(flashColor);
        UiMotion::pulseFade(m_resStateLabel);
    }

    m_checkinBtn->setEnabled(reservation.state == "RESERVED");
    m_completeBtn->setEnabled(reservation.state == "IN_USE");
    m_timeoutBtn->setEnabled(reservation.state == "RESERVED");
    m_goBookingBtn->setVisible(reservation.state == "COMPLETED" || reservation.state == "VIOLATED");
}

void CreditPanel::setLedger(const QList<CreditLedgerItem> &items, bool highlightNew) {
    m_ledgerTable->setRowCount(items.size());
    for (int i = 0; i < items.size(); ++i) {
        const auto &row = items[i];
        auto *timeItem = new QTableWidgetItem(row.time);
        const QString deltaText =
            row.delta >= 0 ? QString("+%1").arg(row.delta) : QString::number(row.delta);
        auto *deltaItem = new QTableWidgetItem(deltaText);
        deltaItem->setForeground(row.delta < 0 ? QColor("#FF4D4F") : QColor("#00B96B"));
        deltaItem->setTextAlignment(Qt::AlignCenter);
        auto *afterItem = new QTableWidgetItem(QString::number(row.scoreAfter));
        afterItem->setTextAlignment(Qt::AlignCenter);
        auto *reasonItem = new QTableWidgetItem(row.reason);

        m_ledgerTable->setItem(i, 0, timeItem);
        m_ledgerTable->setItem(i, 1, deltaItem);
        m_ledgerTable->setItem(i, 2, afterItem);
        m_ledgerTable->setItem(i, 3, reasonItem);
    }

    if (highlightNew && !items.isEmpty()) {
        const QColor base = items.first().delta < 0 ? QColor("#FEF2F2") : QColor("#EFF4FF");
        m_ledgerCard->flashAccent(items.first().delta < 0 ? QColor("#E53935") : QColor("#2F5BFF"));
        auto *anim = new QVariantAnimation(this);
        anim->setDuration(750);
        anim->setEasingCurve(QEasingCurve::OutExpo);
        anim->setStartValue(1.0);
        anim->setEndValue(0.0);
        connect(anim, &QVariantAnimation::valueChanged, this, [this, base](const QVariant &v) {
            if (m_ledgerTable->rowCount() == 0)
                return;
            const qreal t = v.toReal();
            const QColor c(qRound(255 + (base.red() - 255) * t),
                           qRound(255 + (base.green() - 255) * t),
                           qRound(255 + (base.blue() - 255) * t));
            for (int col = 0; col < m_ledgerTable->columnCount(); ++col) {
                if (auto *cell = m_ledgerTable->item(0, col)) {
                    cell->setBackground(c);
                }
            }
        });
        anim->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

QString CreditPanel::stateText(const QString &state) {
    if (state == "RESERVED")
        return "预约中";
    if (state == "IN_USE")
        return "使用中";
    if (state == "COMPLETED")
        return "已完成";
    if (state == "VIOLATED")
        return "已违约";
    return state;
}

void CreditPanel::repolish(QWidget *w) {
    w->style()->unpolish(w);
    w->style()->polish(w);
}
