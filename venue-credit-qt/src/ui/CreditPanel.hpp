#pragma once

#include <QList>
#include <QString>
#include <QWidget>

class AccentCardFrame;
class QLabel;
class QProgressBar;
class QPushButton;
class QTableWidget;
class RollingNumberWidget;

struct CreditLedgerItem {
    QString time;
    int delta = 0;
    int scoreAfter = 100;
    QString reason;
};

struct ActiveReservationView {
    QString reservationNo;
    QString resourceCode;
    QString resourceName;
    QString timeRange;
    QString state; // "RESERVED" | "IN_USE" | "COMPLETED" | "VIOLATED"
};

class CreditPanel : public QWidget {
    Q_OBJECT

  public:
    explicit CreditPanel(QWidget *parent = nullptr);

    void setUserCredit(const QString &identityNo, const QString &name, int score);
    void setActiveReservation(const ActiveReservationView &reservation);
    void setLedger(const QList<CreditLedgerItem> &items, bool highlightNew = false);

  signals:
    void checkinClicked();
    void completeClicked();
    void simulateTimeoutClicked();
    void backToBookingClicked();

  private:
    static QString stateText(const QString &state);
    static void repolish(QWidget *w);

    QLabel *m_userNameLabel = nullptr;
    QLabel *m_identityLabel = nullptr;
    RollingNumberWidget *m_scoreRoller = nullptr;
    QLabel *m_badgeLabel = nullptr;
    QProgressBar *m_scoreBar = nullptr;
    int m_displayedScore = 100;

    AccentCardFrame *m_resCard = nullptr;
    AccentCardFrame *m_ledgerCard = nullptr;
    QString m_lastResState;
    QLabel *m_resNoLabel = nullptr;
    QLabel *m_resInfoLabel = nullptr;
    QLabel *m_resCodeLabel = nullptr;
    QLabel *m_resStateLabel = nullptr;
    QPushButton *m_checkinBtn = nullptr;
    QPushButton *m_completeBtn = nullptr;
    QPushButton *m_timeoutBtn = nullptr;
    QPushButton *m_goBookingBtn = nullptr;

    QTableWidget *m_ledgerTable = nullptr;
};
