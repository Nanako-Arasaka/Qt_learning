#include <QtTest/QtTest>

class AllTests : public QObject {
    Q_OBJECT

private slots:
    void smokeTest() {
        QVERIFY(true);
    }
};

QTEST_MAIN(AllTests)
#include "test_all.moc"
