#include "MainWindow.hpp"
#include "RollingNumberWidget.hpp"
#include "UiMotion.hpp"

#include <QButtonGroup>
#include <QComboBox>
#include <QDateTime>
#include <QEasingCurve>
#include <QEvent>
#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPropertyAnimation>
#include <QPushButton>
#include <QShowEvent>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget *parent) : QMainWindow(parent) {
    setWindowTitle("城市公共资源预约与信用管控");
    resize(1180, 840);
    setMinimumSize(980, 720);

    auto *central = new QWidget(this);
    central->setObjectName("CentralPage");
    auto *root = new QVBoxLayout(central);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // 顶部栏：标题 + 双界面分段导航（「场地预约」/「当前预约」）+ 搜索 + 信用徽章 + 账号切换
    auto *topBar = new QFrame(central);
    topBar->setObjectName("TopBar");
    auto *topLayout = new QHBoxLayout(topBar);
    topLayout->setContentsMargins(24, 14, 24, 14);
    topLayout->setSpacing(14);

    auto *titleBox = new QVBoxLayout();
    titleBox->setSpacing(2);
    auto *titleLabel = new QLabel("公共资源预约与信用管控", topBar);
    titleLabel->setObjectName("AppTitle");
    auto *subLabel = new QLabel("预约选座与核销管控分离", topBar);
    subLabel->setObjectName("AppSubTitle");
    titleBox->addWidget(titleLabel);
    titleBox->addWidget(subLabel);

    // 顶部双页面切换器（带滑动指示器）
    m_navWrap = new QWidget(topBar);
    m_navWrap->setObjectName("NavWrap");
    m_navWrap->setAttribute(Qt::WA_StyledBackground, true);
    m_navWrap->setStyleSheet(
        "#NavWrap { background:#F4F5F7; border:1px solid #E3E6EC; border-radius:10px; }");
    m_navWrap->installEventFilter(this);

    m_navIndicator = new QWidget(m_navWrap);
    m_navIndicator->setStyleSheet("background:#0E1420; border:none; border-radius:7px;");

    auto *navLayout = new QHBoxLayout(m_navWrap);
    navLayout->setContentsMargins(4, 4, 4, 4);
    navLayout->setSpacing(4);

    m_navGroup = new QButtonGroup(this);
    m_navGroup->setExclusive(true);

    const QStringList tabs = {"场地预约", "当前预约"};
    for (int i = 0; i < tabs.size(); ++i) {
        auto *btn = new QPushButton(tabs[i], m_navWrap);
        btn->setCheckable(true);
        btn->setChecked(i == 0);
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet("QPushButton { background:transparent; border:none; padding:6px 16px; "
                           "font-weight:500; color:#4B5563; }"
                           "QPushButton:checked { color:#FFFFFF; font-weight:600; }"
                           "QPushButton:hover:!checked { color:#0E1420; }");
        m_navGroup->addButton(btn, i);
        m_navButtons.append(btn);
        connect(btn, &QPushButton::clicked, this, [this, i]() { switchPage(i, true); });
        navLayout->addWidget(btn);
    }
    m_navIndicator->lower();

    m_searchInput = new QLineEdit(topBar);
    m_searchInput->setObjectName("SearchInput");
    m_searchInput->setPlaceholderText("搜索座位号、场馆或区域…");

    m_creditMiniPill = new QWidget(topBar);
    m_creditMiniPill->setObjectName("CreditMiniPill");
    m_creditMiniPill->setAttribute(Qt::WA_StyledBackground, true);
    auto *pillLayout = new QHBoxLayout(m_creditMiniPill);
    pillLayout->setContentsMargins(10, 4, 10, 4);
    pillLayout->setSpacing(4);
    auto *pillPrefix = new QLabel("信用", m_creditMiniPill);
    pillPrefix->setStyleSheet("font-size:12px; font-weight:600; color:inherit;");
    m_topCreditRoller = new RollingNumberWidget(m_creditMiniPill);
    m_topCreditRoller->setStyleConfig(12, QFont::DemiBold, QColor("#059669"), true);
    m_topCreditRoller->setValueText("100", false);
    pillLayout->addWidget(pillPrefix);
    pillLayout->addWidget(m_topCreditRoller);

    m_userCombo = new QComboBox(topBar);
    m_userCombo->setObjectName("UserCombo");

    topLayout->addLayout(titleBox);
    topLayout->addSpacing(12);
    topLayout->addWidget(m_navWrap);
    topLayout->addStretch();
    topLayout->addWidget(m_searchInput);
    topLayout->addWidget(m_creditMiniPill);
    topLayout->addWidget(m_userCombo);
    root->addWidget(topBar);

    // 主体页面容器：0 = 场地预约，1 = 当前预约（与核销/信用流水）
    m_stack = new QStackedWidget(central);
    m_seatMap = new SeatMapWidget(m_stack);
    m_creditPanel = new CreditPanel(m_stack);
    m_stack->addWidget(m_seatMap);
    m_stack->addWidget(m_creditPanel);

    auto *bodyWrap = new QVBoxLayout();
    bodyWrap->setContentsMargins(24, 16, 24, 22);
    bodyWrap->addWidget(m_stack, 1);
    root->addLayout(bodyWrap, 1);

    setCentralWidget(central);

    initDemoData();

    connect(m_searchInput, &QLineEdit::textChanged, m_seatMap, &SeatMapWidget::setKeyword);
    connect(m_userCombo, &QComboBox::currentIndexChanged, this, &MainWindow::switchUser);
    connect(m_seatMap, &SeatMapWidget::bookingRequested, this, &MainWindow::handleBooking);
    connect(m_creditPanel, &CreditPanel::checkinClicked, this, &MainWindow::handleCheckin);
    connect(m_creditPanel, &CreditPanel::completeClicked, this, &MainWindow::handleComplete);
    connect(m_creditPanel, &CreditPanel::simulateTimeoutClicked, this,
            &MainWindow::handleSimulateTimeout);
    connect(m_creditPanel, &CreditPanel::backToBookingClicked, this,
            [this]() { switchPage(0, true); });

    switchUser(0);
}

int MainWindow::currentPageIndex() const { return m_currentPage; }

void MainWindow::switchPage(int index, bool animate) {
    if (index < 0 || index >= m_stack->count())
        return;
    if (index == m_currentPage)
        return;

    const int dir = (index > m_currentPage) ? 1 : -1;
    m_currentPage = index;
    m_navButtons[index]->setChecked(true);
    moveNavIndicator(index, animate);
    m_searchInput->setVisible(index == 0);

    m_stack->setCurrentIndex(index);
    if (animate) {
        QWidget *page = m_stack->currentWidget();
        auto *eff = UiMotion::ensureOpacity(page, 0.0);
        eff->setOpacity(0.0);
        const QPoint target = page->pos();
        const QPoint start = target + QPoint(28 * dir, 0);

        auto *group = new QParallelAnimationGroup(page);
        auto *fade = new QPropertyAnimation(eff, "opacity", group);
        fade->setDuration(300);
        fade->setStartValue(0.0);
        fade->setEndValue(1.0);
        fade->setEasingCurve(QEasingCurve::OutExpo);

        auto *slide = new QPropertyAnimation(page, "pos", group);
        slide->setDuration(320);
        slide->setStartValue(start);
        slide->setEndValue(target);
        slide->setEasingCurve(QEasingCurve::OutExpo);

        group->addAnimation(fade);
        group->addAnimation(slide);
        connect(group, &QAbstractAnimation::finished, page,
                [page]() { page->setGraphicsEffect(nullptr); });
        group->start(QAbstractAnimation::DeleteWhenStopped);
    }
}

void MainWindow::showEvent(QShowEvent *event) {
    QMainWindow::showEvent(event);
    if (m_entrancePlayed)
        return;
    m_entrancePlayed = true;

    QTimer::singleShot(60, this, [this]() {
        UiMotion::revealPanel(findChild<QWidget *>("SlotCard"), 0, false);
        UiMotion::revealPanel(findChild<QWidget *>("SeatCard"), 75, false);
    });
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event) {
    if (watched == m_navWrap &&
        (event->type() == QEvent::Resize || event->type() == QEvent::Show)) {
        QTimer::singleShot(0, this, [this]() { moveNavIndicator(m_currentPage, false); });
    }
    return QMainWindow::eventFilter(watched, event);
}

void MainWindow::moveNavIndicator(int index, bool animate) {
    if (!m_navIndicator || index < 0 || index >= m_navButtons.size())
        return;
    const QRect target = m_navButtons[index]->geometry();
    if (!target.isValid())
        return;

    if (m_navAnim) {
        m_navAnim->stop();
        m_navAnim->deleteLater();
        m_navAnim = nullptr;
    }

    if (!animate || !m_navIndicator->geometry().isValid() || m_navIndicator->width() == 0) {
        m_navIndicator->setGeometry(target);
        return;
    }

    m_navAnim = new QPropertyAnimation(m_navIndicator, "geometry", this);
    m_navAnim->setDuration(300);
    m_navAnim->setEasingCurve(QEasingCurve::OutExpo);
    m_navAnim->setStartValue(m_navIndicator->geometry());
    m_navAnim->setEndValue(target);
    connect(m_navAnim, &QObject::destroyed, this, [this]() { m_navAnim = nullptr; });
    m_navAnim->start(QAbstractAnimation::DeleteWhenStopped);
}

void MainWindow::initDemoData() {
    m_seatMap->setTimeSlots({
        {"08:00-10:00", 5, 6},
        {"10:00-12:00", 2, 6},
        {"14:00-16:00", 4, 6},
        {"16:00-18:00", 1, 6},
        {"18:00-20:00", 0, 6},
        {"20:00-22:00", 3, 6},
    });

    m_seatMap->setResources({
        {"ST-A01", "自习室 A01", "SEAT", "图书馆 3F", "带电源·静音", "available"},
        {"ST-A02", "自习室 A02", "SEAT", "图书馆 3F", "带电源·静音", "available"},
        {"ST-A03", "自习室 A03", "SEAT", "图书馆 3F", "靠窗·静音", "occupied"},
        {"ST-B01", "研学座 B01", "SEAT", "文体中心 2F", "付费·电源", "available"},
        {"ST-B02", "研学座 B02", "SEAT", "文体中心 2F", "付费·电源", "violated"},
        {"CT-01", "羽毛球 1号场", "COURT", "体育馆 1F", "4人场", "available"},
        {"CT-02", "羽毛球 2号场", "COURT", "体育馆 1F", "4人场", "occupied"},
        {"CT-03", "篮球半场 A", "COURT", "体育馆 2F", "10人场", "available"},
        {"CT-04", "网球场 1号", "COURT", "西区球场", "4人场", "available"},
    });

    m_users = {
        {
            "20230001",
            "张同学",
            100,
            {
                {"12-26 14:05", +2, 100, "按时签到履约奖励"},
                {"12-24 09:00", +0, 98, "初始信用建档"},
            },
            {},
        },
        {
            "20230002",
            "李同学",
            75,
            {
                {"12-27 16:20", -15, 75, "超时 25 分钟未签到违约"},
                {"12-25 10:00", -10, 90, "爽约未取消"},
            },
            {},
        },
        {
            "20230003",
            "王同学",
            45,
            {
                {"12-27 20:15", -20, 45, "连续爽约扣分（低于60分受限）"},
                {"12-22 14:15", -35, 65, "恶意占座超时违约"},
            },
            {},
        },
    };

    for (const auto &u : m_users) {
        m_userCombo->addItem(
            QString("%1 · %2 (%3分)").arg(u.identityNo, u.name).arg(u.creditScore));
    }
}

void MainWindow::updateTopBarCreditPill() {
    const int score = m_users[m_currentUserIndex].creditScore;
    m_topCreditRoller->setValueText(QString::number(score), true);
    if (score < 60) {
        m_creditMiniPill->setStyleSheet(
            "#CreditMiniPill { background:#FEF2F2; border:1px solid #FECACA; border-radius:8px; }"
            "#CreditMiniPill QLabel { color:#DC2626; }");
        m_topCreditRoller->setTextColor(QColor("#DC2626"));
    } else if (score < 80) {
        m_creditMiniPill->setStyleSheet(
            "#CreditMiniPill { background:#FFFBEB; border:1px solid #FDE68A; border-radius:8px; }"
            "#CreditMiniPill QLabel { color:#B45309; }");
        m_topCreditRoller->setTextColor(QColor("#B45309"));
    } else {
        m_creditMiniPill->setStyleSheet(
            "#CreditMiniPill { background:#ECFDF5; border:1px solid #A7F3D0; border-radius:8px; }"
            "#CreditMiniPill QLabel { color:#059669; }");
        m_topCreditRoller->setTextColor(QColor("#059669"));
    }
}

void MainWindow::switchUser(int index) {
    if (index < 0 || index >= m_users.size())
        return;
    m_currentUserIndex = index;
    const auto &u = m_users[index];
    m_creditPanel->setUserCredit(u.identityNo, u.name, u.creditScore);
    m_creditPanel->setActiveReservation(u.activeRes);
    m_creditPanel->setLedger(u.ledger);
    updateTopBarCreditPill();
}

void MainWindow::handleBooking(const QString &resourceCode, const QString &timeRange) {
    auto &u = m_users[m_currentUserIndex];
    if (u.creditScore < 60) {
        QMessageBox::warning(
            this, "信用分不足",
            QString("当前信用分 %1（低于 60 分阈值），禁止发起预约。").arg(u.creditScore));
        return;
    }
    if (!u.activeRes.reservationNo.isEmpty() &&
        (u.activeRes.state == "RESERVED" || u.activeRes.state == "IN_USE")) {
        QMessageBox::information(this, "已有进行中预约",
                                 "请先在「当前预约」界面完成核销或处理当前预约单。");
        switchPage(1, true);
        return;
    }

    const QString resNo = QString("RES%1").arg(QDateTime::currentDateTime().toString("MMddhhmmss"));
    u.activeRes = {resNo, resourceCode, m_seatMap->selectedResourceName(), timeRange, "RESERVED"};
    m_seatMap->setResourceState(resourceCode, "occupied");
    m_creditPanel->setActiveReservation(u.activeRes);
    switchPage(1, true);
}

void MainWindow::handleCheckin() {
    auto &u = m_users[m_currentUserIndex];
    if (u.activeRes.state != "RESERVED")
        return;
    u.activeRes.state = "IN_USE";
    m_creditPanel->setActiveReservation(u.activeRes);
}

void MainWindow::handleComplete() {
    auto &u = m_users[m_currentUserIndex];
    if (u.activeRes.state != "IN_USE")
        return;
    u.activeRes.state = "COMPLETED";
    bool addedLedger = false;
    if (u.creditScore < 100) {
        const int delta = qMin(2, 100 - u.creditScore);
        u.creditScore += delta;
        u.ledger.prepend({QDateTime::currentDateTime().toString("MM-dd hh:mm"), delta,
                          u.creditScore, "按时签到并完成履约"});
        addedLedger = true;
        m_userCombo->setItemText(
            m_currentUserIndex,
            QString("%1 · %2 (%3分)").arg(u.identityNo, u.name).arg(u.creditScore));
    }
    m_creditPanel->setUserCredit(u.identityNo, u.name, u.creditScore);
    m_creditPanel->setActiveReservation(u.activeRes);
    m_creditPanel->setLedger(u.ledger, addedLedger);
    updateTopBarCreditPill();
}

void MainWindow::handleSimulateTimeout() {
    auto &u = m_users[m_currentUserIndex];
    if (u.activeRes.state != "RESERVED")
        return;
    const int penalty = 15;
    u.creditScore = qMax(0, u.creditScore - penalty);
    u.activeRes.state = "VIOLATED";
    if (!u.activeRes.resourceCode.isEmpty()) {
        m_seatMap->setResourceState(u.activeRes.resourceCode, "available");
    }
    u.ledger.prepend({QDateTime::currentDateTime().toString("MM-dd hh:mm"), -penalty, u.creditScore,
                      "超时未签到自动释放并扣分"});
    m_userCombo->setItemText(
        m_currentUserIndex, QString("%1 · %2 (%3分)").arg(u.identityNo, u.name).arg(u.creditScore));
    m_creditPanel->setUserCredit(u.identityNo, u.name, u.creditScore);
    m_creditPanel->setActiveReservation(u.activeRes);
    m_creditPanel->setLedger(u.ledger, true);
    updateTopBarCreditPill();
}
