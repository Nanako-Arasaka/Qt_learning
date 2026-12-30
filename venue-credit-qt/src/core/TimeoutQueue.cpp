#include "TimeoutQueue.h"

#include <utility>

void TimeoutQueue::push(const TimeoutItem& item) {
    if (item.reservationNo.isEmpty() || m_activeReservations.contains(item.reservationNo)) {
        return;
    }
    m_activeReservations.insert(item.reservationNo);
    m_heap.push_back(item);
    siftUp(m_heap.size() - 1);
}

bool TimeoutQueue::cancel(const QString& reservationNo) {
    return m_activeReservations.remove(reservationNo);
}

std::vector<TimeoutItem> TimeoutQueue::popExpired(qint64 nowSec) {
    std::vector<TimeoutItem> expired;
    while (true) {
        discardCancelledTop();
        if (m_heap.empty() || nowSec <= m_heap.front().checkinDeadlineSec) {
            break;
        }
        TimeoutItem top = std::move(m_heap.front());
        m_activeReservations.remove(top.reservationNo);
        if (m_heap.size() > 1) {
            m_heap.front() = std::move(m_heap.back());
            m_heap.pop_back();
            siftDown(0);
        } else {
            m_heap.pop_back();
        }
        expired.push_back(std::move(top));
    }
    return expired;
}

std::optional<qint64> TimeoutQueue::peekNextDeadline() {
    discardCancelledTop();
    if (m_heap.empty()) {
        return std::nullopt;
    }
    return m_heap.front().checkinDeadlineSec;
}

void TimeoutQueue::clear() {
    m_heap.clear();
    m_activeReservations.clear();
}

void TimeoutQueue::discardCancelledTop() {
    while (!m_heap.empty() && !m_activeReservations.contains(m_heap.front().reservationNo)) {
        if (m_heap.size() > 1) {
            m_heap.front() = std::move(m_heap.back());
            m_heap.pop_back();
            siftDown(0);
        } else {
            m_heap.pop_back();
        }
    }
}

void TimeoutQueue::siftUp(std::size_t idx) {
    while (idx > 0) {
        const std::size_t parent = (idx - 1) / 2;
        if (m_heap[idx].checkinDeadlineSec >= m_heap[parent].checkinDeadlineSec) {
            break;
        }
        std::swap(m_heap[idx], m_heap[parent]);
        idx = parent;
    }
}

void TimeoutQueue::siftDown(std::size_t idx) {
    const std::size_t n = m_heap.size();
    while (true) {
        const std::size_t left = idx * 2 + 1;
        const std::size_t right = left + 1;
        std::size_t smallest = idx;

        if (left < n && m_heap[left].checkinDeadlineSec < m_heap[smallest].checkinDeadlineSec) {
            smallest = left;
        }
        if (right < n && m_heap[right].checkinDeadlineSec < m_heap[smallest].checkinDeadlineSec) {
            smallest = right;
        }
        if (smallest == idx) {
            break;
        }
        std::swap(m_heap[idx], m_heap[smallest]);
        idx = smallest;
    }
}
