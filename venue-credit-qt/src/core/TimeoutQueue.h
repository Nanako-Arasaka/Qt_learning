#pragma once

#include <QSet>
#include <QString>
#include <cstdint>
#include <optional>
#include <vector>

/**
 * @brief 待签到超时监控项，按最晚签到截止时间排序。
 */
struct TimeoutItem {
    QString reservationNo;
    QString identityNo;
    QString resourceCode;
    qint64 checkinDeadlineSec = 0;
};

/**
 * @brief 最小堆优先队列：高效检索并清理超时未签到预约（与 UI 定时器解耦）。
 */
class TimeoutQueue {
public:
    void push(const TimeoutItem& item);
    bool cancel(const QString& reservationNo);
    std::vector<TimeoutItem> popExpired(qint64 nowSec);

    std::optional<qint64> peekNextDeadline();
    std::size_t activeSize() const { return static_cast<std::size_t>(m_activeReservations.size()); }
    bool empty() const { return m_activeReservations.isEmpty(); }
    void clear();

private:
    void discardCancelledTop();
    void siftUp(std::size_t idx);
    void siftDown(std::size_t idx);

    std::vector<TimeoutItem> m_heap;
    QSet<QString> m_activeReservations;
};
