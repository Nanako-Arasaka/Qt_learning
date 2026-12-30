#pragma once

#include "CreditPanel.hpp"
#include "SeatMapWidget.hpp"

#include <QList>
#include <QMainWindow>

class QButtonGroup;
class QComboBox;
class QLabel;
class QLineEdit;
class QPropertyAnimation;
class QPushButton;
class QStackedWidget;
class RollingNumberWidget;

class MainWindow : public QMainWindow {
    Q_OBJECT

  public:
    explicit MainWindow(QWidget *parent = nullptr);

    int currentPageIndex() const;
    void switchPage(int index, bool animate = true);

  protected:
    void showEvent(QShowEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

  private:
    struct DemoUser {
        QString identityNo;
        QString name;
        int creditScore = 100;
        QList<CreditLedgerItem> ledger;
        ActiveReservationView activeRes;
    };

    void initDemoData();
    void switchUser(int index);
    void moveNavIndicator(int index, bool animate);
    void updateTopBarCreditPill();
    void handleBooking(const QString &resourceCode, const QString &timeRange);
    void handleCheckin();
    void handleComplete();
    void handleSimulateTimeout();

    SeatMapWidget *m_seatMap = nullptr;
    CreditPanel *m_creditPanel = nullptr;
    QStackedWidget *m_stack = nullptr;

    QWidget *m_navWrap = nullptr;
    QWidget *m_navIndicator = nullptr;
    QList<QPushButton *> m_navButtons;
    QButtonGroup *m_navGroup = nullptr;
    QPropertyAnimation *m_navAnim = nullptr;

    QWidget *m_creditMiniPill = nullptr;
    RollingNumberWidget *m_topCreditRoller = nullptr;
    QComboBox *m_userCombo = nullptr;
    QLineEdit *m_searchInput = nullptr;

    QList<DemoUser> m_users;
    int m_currentUserIndex = 0;
    int m_currentPage = 0;
    bool m_entrancePlayed = false;
};
