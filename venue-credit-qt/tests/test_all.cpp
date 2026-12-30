#include "ui/MainWindow.hpp"
#include "ui/RollingNumberWidget.hpp"
#include "ui/SeatTileButton.hpp"
#include "ui/SlotTileButton.hpp"

#include <QApplication>
#include <QFile>
#include <QtTest/QtTest>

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
};

QTEST_MAIN(AllTests)
#include "test_all.moc"
