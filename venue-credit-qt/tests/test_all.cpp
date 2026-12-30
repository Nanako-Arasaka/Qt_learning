#include "core/CreditLedger.h"
#include "core/IntervalTree.h"
#include "core/PenaltyStrategy.h"
#include "core/Reservation.h"
#include "core/Resource.h"
#include "core/TimeoutQueue.h"
#include "core/ValidationChain.h"
#include "ui/MainWindow.hpp"
#include "ui/RollingNumberWidget.hpp"
#include "ui/SeatTileButton.hpp"
#include "ui/SlotTileButton.hpp"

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
        auto slotsList = seatMap.findChildren<SlotTileButton *>();
        auto *overlay = seatMap.findChild<SlotSelectionOverlay *>();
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

        auto seats = seatMap.findChildren<SeatTileButton *>();
        QVERIFY(seats.size() == 3);
        QList<SeatTileButton *> enabledSeats;
        for (auto *s : seats) {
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
        for (auto *b : seats) {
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

    void timeoutQueueMinHeapAndCancellation() {
        TimeoutQueue queue;
        queue.push({"RES-3000", "20230003", "CT-01", 3000});
        queue.push({"RES-1000", "20230001", "ST-A01", 1000});
        queue.push({"RES-2000", "20230002", "ST-A02", 2000});
        QCOMPARE(queue.activeSize(), std::size_t(3));
        QCOMPARE(queue.peekNextDeadline().value_or(-1), qint64(1000));

        // 模拟 RES-1000 正常签到后移出监控
        QVERIFY(queue.cancel("RES-1000"));
        QVERIFY(!queue.cancel("RES-1000"));
        QCOMPARE(queue.peekNextDeadline().value_or(-1), qint64(2000));

        // 恰好等于截止时间 2000 不算超时（与 Reservation::checkIn 一致）
        QVERIFY(queue.popExpired(2000).empty());

        // 2001 时弹出 RES-2000（自动跳过已取消的 RES-1000），保留 RES-3000
        const auto expired = queue.popExpired(2001);
        QCOMPARE(expired.size(), std::size_t(1));
        QCOMPARE(expired[0].reservationNo, QString("RES-2000"));
        QCOMPARE(queue.activeSize(), std::size_t(1));
        QCOMPARE(queue.peekNextDeadline().value_or(-1), qint64(3000));
    }

    void penaltyStrategyCalculation() {
        std::unique_ptr<PenaltyStrategy> tiered = std::make_unique<TieredOverduePenaltyStrategy>();
        QCOMPARE(tiered->calculatePenalty(0), 0);
        QCOMPARE(tiered->calculatePenalty(60), 5);
        QCOMPARE(tiered->calculatePenalty(15 * 60), 5);
        QCOMPARE(tiered->calculatePenalty(15 * 60 + 1), 15);
        QCOMPARE(tiered->calculatePenalty(30 * 60), 15);
        QCOMPARE(tiered->calculatePenalty(30 * 60 + 1), 25);

        std::unique_ptr<PenaltyStrategy> linear = std::make_unique<LinearOverduePenaltyStrategy>(10, 6, 24);
        QCOMPARE(linear->calculatePenalty(0), 0);
        QCOMPARE(linear->calculatePenalty(1), 6);
        QCOMPARE(linear->calculatePenalty(25 * 60), 18);
        QCOMPARE(linear->calculatePenalty(120 * 60), 24);
    }

    void validationChainOrderAndErrorContract() {
        Seat seat("ST-A01", "自习室 A01", "图书馆 3F", true, true);
        IntervalTree tree;
        QVERIFY(tree.insert({800, 1000, "RES-EXIST"}));

        CreditHashTable credits;
        credits.upsert("20230001", 85);
        credits.upsert("20230003", 59);

        const auto chain = createDefaultValidationChain();

        // 1. 时间区间非法 -> 拦截在第一环
        auto r1 = chain->validate({"20230001", &seat, {1000, 1000, "NEW1"}, &tree, &credits});
        QVERIFY(!r1.ok);
        QCOMPARE(r1.code, ValidationErrorCode::InvalidTimeRange);

        // 2. 资源停用 -> ResourceInactive
        seat.setActive(false);
        auto r2 = chain->validate({"20230001", &seat, {1000, 1200, "NEW2"}, &tree, &credits});
        QVERIFY(!r2.ok);
        QCOMPARE(r2.code, ValidationErrorCode::ResourceInactive);
        seat.setActive(true);

        // 3. 区间重叠 -> IntervalConflict
        auto r3 = chain->validate({"20230001", &seat, {900, 1100, "NEW3"}, &tree, &credits});
        QVERIFY(!r3.ok);
        QCOMPARE(r3.code, ValidationErrorCode::IntervalConflict);

        // 4. 信用分低于 60 -> InsufficientCredit
        auto r4 = chain->validate({"20230003", &seat, {1000, 1200, "NEW4"}, &tree, &credits});
        QVERIFY(!r4.ok);
        QCOMPARE(r4.code, ValidationErrorCode::InsufficientCredit);

        // 5. 未知用户 -> UserNotFound
        auto r5 = chain->validate({"99999999", &seat, {1000, 1200, "NEW5"}, &tree, &credits});
        QVERIFY(!r5.ok);
        QCOMPARE(r5.code, ValidationErrorCode::UserNotFound);

        // 6. 边界相邻时段且信用足够 -> 通过
        auto r6 = chain->validate({"20230001", &seat, {1000, 1200, "NEW6"}, &tree, &credits});
        QVERIFY(r6.ok);
        QCOMPARE(r6.code, ValidationErrorCode::None);
    }
};

QTEST_MAIN(AllTests)
#include "test_all.moc"
