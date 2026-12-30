#include "core/CreditLedger.h"
#include "core/IntervalTree.h"
#include "core/Reservation.h"
#include "core/Resource.h"
#include "ui/MainWindow.h"
#include "ui/RollingNumberWidget.h"
#include "ui/SeatTileButton.h"
#include "ui/SlotTileButton.h"

#include <QApplication>
#include <QFile>
#include <QtTest/QtTest>
#include <memory>
#include <vector>

class AllTests : public QObject {
    Q_OBJECT

private slots:
    void uiBuildsAndLoadsTheme() {
        QFile qss(":/theme.qss");
        QVERIFY(qss.open(QIODevice::ReadOnly | QIODevice::Text));
        const QString css = QString::fromUtf8(qss.readAll());
        QVERIFY(!css.isEmpty());
        qApp->setStyleSheet(css);

        MainWindow window;
        window.show();
        QTest::qWait(750);
        QVERIFY(!window.windowTitle().isEmpty());
        QCOMPARE(window.currentPageIndex(), 0);

        // 切换到「当前预约」界面，验证双页面导航分离与动画过渡
        window.switchPage(1, true);
        QTest::qWait(360);
        QCOMPARE(window.currentPageIndex(), 1);
        window.switchPage(0, true);
        QTest::qWait(360);
        QCOMPARE(window.currentPageIndex(), 0);
    }

    void everydayInteractionsAnimateCleanly() {
        SeatMapWidget seatMap;
        seatMap.resize(700, 560);
        seatMap.setTimeSlots({
            {"08:00-10:00", 5, 6},
            {"14:00-16:00", 4, 6},
        });
        seatMap.setResources({
            {"ST-A01", "自习室 A01", "SEAT", "图书馆 3F", "带电源", "available"},
            {"CT-01", "羽毛球 1号场", "COURT", "体育馆 1F", "4人场", "available"},
            {"ST-A02", "自习室 A02", "SEAT", "图书馆 3F", "静音", "occupied"},
        });
        seatMap.show();

        // 切换时段触发物理压缩回弹动画，验证运动状态与最终稳态收敛
        auto slotsList = seatMap.findChildren<SlotTileButton*>();
        auto* overlay = seatMap.findChild<SlotSelectionOverlay*>();
        QVERIFY(slotsList.size() == 2);
        QVERIFY(overlay != nullptr);
        QTest::qWait(30);
        QTest::mouseClick(slotsList.first(), Qt::LeftButton);
        QCOMPARE(seatMap.selectedTimeRange(), QString("08:00-10:00"));
        QVERIFY(overlay->isMoving());
        QTest::qWait(150);
        QVERIFY(!qFuzzyCompare(overlay->currentScaleParallel(), 1.0));
        QTest::qWait(800);
        QVERIFY(!overlay->isMoving());
        QVERIFY(qFuzzyCompare(overlay->currentScaleParallel(), 1.0));

        auto seats = seatMap.findChildren<SeatTileButton*>();
        QVERIFY(seats.size() == 3);
        QList<SeatTileButton*> enabledSeats;
        for (auto* s : seats) {
            if (s->isEnabled()) {
                enabledSeats.append(s);
            }
        }
        QVERIFY(enabledSeats.size() == 2);
        QTest::mouseClick(enabledSeats[0], Qt::LeftButton);
        QVERIFY(!seatMap.selectedResourceCode().isEmpty());

        // 切换第二个空闲座位，验证座位图物理选框也产生滑移与弹性形变
        QTest::qWait(40);
        const QString firstCode = seatMap.selectedResourceCode();
        QTest::mouseClick(enabledSeats[1], Qt::LeftButton);
        QVERIFY(seatMap.selectedResourceCode() != firstCode);
        QTest::qWait(760);

        seatMap.setFilterType("SEAT");
        QTest::qWait(40);
        seatMap.setFilterType("COURT");
        QTest::qWait(40);
        seatMap.setFilterType("ALL");
        QTest::qWait(520);

        int visibleSeats = 0;
        for (auto* b : seats) {
            if (b->isVisible()) {
                visibleSeats++;
            }
        }
        QCOMPARE(visibleSeats, 3);
    }

    void rollingDigitsAnimateAndSettle() {
        RollingNumberWidget roller;
        roller.setStyleConfig(28, QFont::DemiBold, QColor("#0E1420"), true);
        roller.setValueText("100", false);
        QVERIFY(!roller.isRolling());

        roller.setValueText("75", true);
        QVERIFY(roller.isRolling());
        QTest::qWait(650);
        QVERIFY(!roller.isRolling());
        QCOMPARE(roller.valueText(), QString("75"));
    }

    void resourcePolymorphism() {
        std::vector<std::unique_ptr<Resource>> items;
        items.push_back(std::make_unique<Seat>("ST-A01", "自习室 A01", "图书馆 3F", true, true, 0));
        items.push_back(std::make_unique<Court>("CT-01", "羽毛球 1号场", "体育馆 1F", "BADMINTON", 4, 4000));

        QCOMPARE(items[0]->typeLabel(), QString("SEAT"));
        QCOMPARE(items[0]->featureSummary(), QString("带电源·静音"));
        QCOMPARE(items[1]->typeLabel(), QString("COURT"));
        QCOMPARE(items[1]->featureSummary(), QString("4人场"));
    }

    void reservationStateMachineTransitions() {
        Reservation res{"RES001", "20230001", "ST-A01", 1000, 2000, 1300, ReservationState::Reserved};

        // 超过签到截止时间禁止签到
        QVERIFY(!res.checkIn(1301));
        QCOMPARE(res.state, ReservationState::Reserved);

        // 截止前正常签到：Reserved -> InUse -> Completed
        QVERIFY(res.checkIn(1200));
        QCOMPARE(res.state, ReservationState::InUse);
        QVERIFY(!res.markViolated()); // 使用中不能直接跳到违约
        QVERIFY(res.complete());
        QCOMPARE(res.state, ReservationState::Completed);
        QVERIFY(!res.transitionTo(ReservationState::Reserved));

        // 违约终态不可逆
        Reservation late{"RES002", "20230002", "CT-01", 1000, 2000, 1300, ReservationState::Reserved};
        QVERIFY(late.markViolated());
        QCOMPARE(late.state, ReservationState::Violated);
        QVERIFY(!late.checkIn(1100));
        QVERIFY(!late.complete());
    }

    void intervalTreeOverlapAndBoundaries() {
        IntervalTree tree;
        // 无效区间 [start >= end] 禁止插入
        QVERIFY(!tree.insert({1000, 1000, "BAD1"}));
        QVERIFY(!tree.insert({1200, 1000, "BAD2"}));
        QCOMPARE(tree.size(), std::size_t(0));

        QVERIFY(tree.insert({800, 1000, "R1"}));
        QVERIFY(tree.insert({1200, 1400, "R2"}));
        QVERIFY(tree.insert({1600, 1800, "R3"}));
        QCOMPARE(tree.size(), std::size_t(3));

        // 严格左闭右开边界：[1000, 1200) 与 [800, 1000)、[1200, 1400) 端点相接，不重叠
        QVERIFY(!tree.hasConflict({1000, 1200, "Q_ADJ"}));
        QVERIFY(!tree.hasConflict({600, 800, "Q_BEFORE"}));

        // 1 秒交叉、完全包含均判定冲突
        QVERIFY(tree.hasConflict({999, 1200, "Q_EDGE"}));
        QVERIFY(tree.hasConflict({1100, 1500, "Q_SPAN"}));
        QCOMPARE(tree.findConflicts({700, 1700, "Q_MULTI"}).size(), std::size_t(3));

        // 释放 R2 后，[1200, 1400) 恢复可用
        QVERIFY(tree.removeByReservationNo("R2"));
        QCOMPARE(tree.size(), std::size_t(2));
        QVERIFY(!tree.hasConflict({1200, 1400, "Q_REBOOK"}));
        QVERIFY(!tree.removeByReservationNo("R_NOT_EXIST"));
    }

    void creditHashTableAndLedger() {
        CreditHashTable table(8);
        for (int i = 0; i < 20; ++i) {
            table.upsert(QString("2023%1").arg(i, 4, 10, QChar('0')), 80 + (i % 21));
        }
        QCOMPARE(table.size(), std::size_t(20));
        QVERIFY(table.bucketCount() >= 32); // 已触发扩容 rehash

        table.upsert("20230001", 60);
        QVERIFY(table.canReserve("20230001"));
        QVERIFY(!table.canReserve("UNKNOWN_ID"));

        const auto entry = table.applyDelta("20230001", -15, "RES009", "超时未签到违约", 1735520000);
        QVERIFY(entry.has_value());
        QCOMPARE(entry->scoreBefore, 60);
        QCOMPARE(entry->scoreAfter, 45);
        QCOMPARE(entry->delta, -15);
        QVERIFY(!table.canReserve("20230001")); // 低于 60 分禁止预约

        // 下限截断到 0
        const auto clampEntry = table.applyDelta("20230001", -100, "RES010", "严重违约", 1735523600);
        QVERIFY(clampEntry.has_value());
        QCOMPARE(clampEntry->scoreAfter, 0);
        QCOMPARE(clampEntry->delta, -45);
    }
};

QTEST_MAIN(AllTests)
#include "test_all.moc"
