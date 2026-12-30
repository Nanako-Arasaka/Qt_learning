#pragma once

#include <QString>
#include <cstdint>
#include <memory>
#include <vector>

/**
 * @brief 左闭右开时间区间 [startSec, endSec)，用于预约时段重叠校验。
 */
struct TimeInterval {
    qint64 startSec = 0;
    qint64 endSec = 0;
    QString reservationNo;

    bool isValid() const {
        return startSec < endSec;
    }

    // 严格处理半开边界：[08:00, 10:00) 与 [10:00, 12:00) 不重叠
    bool overlaps(const TimeInterval& other) const {
        if (!isValid() || !other.isValid()) return false;
        return startSec < other.endSec && other.startSec < endSec;
    }
};

/**
 * @brief 区间树（Augmented BST）：支持单资源多时段预约的 O(log N + K) 冲突检测与动态释放。
 */
class IntervalTree {
public:
    IntervalTree() = default;
    ~IntervalTree() = default;

    IntervalTree(const IntervalTree&) = delete;
    IntervalTree& operator=(const IntervalTree&) = delete;

    bool insert(const TimeInterval& interval);
    bool removeByReservationNo(const QString& reservationNo);
    void clear();

    bool hasConflict(const TimeInterval& query) const;
    std::vector<TimeInterval> findConflicts(const TimeInterval& query) const;
    std::size_t size() const { return m_size; }

private:
    struct Node {
        TimeInterval interval;
        qint64 maxEnd = 0;
        std::unique_ptr<Node> left;
        std::unique_ptr<Node> right;

        explicit Node(TimeInterval iv)
            : interval(std::move(iv)), maxEnd(interval.endSec) {}
    };

    static void updateMax(Node* node);
    static std::unique_ptr<Node> insertNode(std::unique_ptr<Node> root, TimeInterval interval, bool& inserted);
    static std::unique_ptr<Node> removeNode(std::unique_ptr<Node> root, const QString& reservationNo, bool& removed);
    static Node* minNode(Node* node);
    static void searchNode(const Node* node, const TimeInterval& query, std::vector<TimeInterval>& out);

    std::unique_ptr<Node> m_root;
    std::size_t m_size = 0;
};
