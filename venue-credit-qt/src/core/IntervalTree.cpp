#include "IntervalTree.h"

#include <algorithm>

bool IntervalTree::insert(const TimeInterval& interval) {
    if (!interval.isValid()) {
        return false;
    }
    bool inserted = false;
    m_root = insertNode(std::move(m_root), interval, inserted);
    if (inserted) {
        ++m_size;
    }
    return inserted;
}

bool IntervalTree::removeByReservationNo(const QString& reservationNo) {
    if (reservationNo.isEmpty()) return false;
    bool removed = false;
    m_root = removeNode(std::move(m_root), reservationNo, removed);
    if (removed && m_size > 0) {
        --m_size;
    }
    return removed;
}

void IntervalTree::clear() {
    m_root.reset();
    m_size = 0;
}

bool IntervalTree::hasConflict(const TimeInterval& query) const {
    return !findConflicts(query).empty();
}

std::vector<TimeInterval> IntervalTree::findConflicts(const TimeInterval& query) const {
    std::vector<TimeInterval> result;
    if (!query.isValid()) {
        return result;
    }
    searchNode(m_root.get(), query, result);
    return result;
}

void IntervalTree::updateMax(Node* node) {
    if (!node) return;
    qint64 m = node->interval.endSec;
    if (node->left) m = std::max(m, node->left->maxEnd);
    if (node->right) m = std::max(m, node->right->maxEnd);
    node->maxEnd = m;
}

std::unique_ptr<IntervalTree::Node> IntervalTree::insertNode(
    std::unique_ptr<Node> root, TimeInterval interval, bool& inserted) {
    if (!root) {
        inserted = true;
        return std::make_unique<Node>(std::move(interval));
    }

    if (interval.startSec < root->interval.startSec ||
        (interval.startSec == root->interval.startSec && interval.endSec < root->interval.endSec)) {
        root->left = insertNode(std::move(root->left), std::move(interval), inserted);
    } else {
        root->right = insertNode(std::move(root->right), std::move(interval), inserted);
    }
    updateMax(root.get());
    return root;
}

IntervalTree::Node* IntervalTree::minNode(Node* node) {
    while (node && node->left) {
        node = node->left.get();
    }
    return node;
}

std::unique_ptr<IntervalTree::Node> IntervalTree::removeNode(
    std::unique_ptr<Node> root, const QString& reservationNo, bool& removed) {
    if (!root) return nullptr;

    if (root->interval.reservationNo == reservationNo) {
        removed = true;
        if (!root->left) return std::move(root->right);
        if (!root->right) return std::move(root->left);

        Node* succ = minNode(root->right.get());
        root->interval = succ->interval;
        bool dummy = false;
        root->right = removeNode(std::move(root->right), succ->interval.reservationNo, dummy);
        updateMax(root.get());
        return root;
    }

    root->left = removeNode(std::move(root->left), reservationNo, removed);
    if (!removed) {
        root->right = removeNode(std::move(root->right), reservationNo, removed);
    }
    updateMax(root.get());
    return root;
}

void IntervalTree::searchNode(const Node* node, const TimeInterval& query, std::vector<TimeInterval>& out) {
    if (!node || node->maxEnd <= query.startSec) {
        return;
    }

    if (node->left && node->left->maxEnd > query.startSec) {
        searchNode(node->left.get(), query, out);
    }

    if (node->interval.overlaps(query)) {
        out.push_back(node->interval);
    }

    // 右子树所有节点均满足 startSec >= node->interval.startSec；若 >= query.endSec 可直接剪枝
    if (node->right && node->interval.startSec < query.endSec) {
        searchNode(node->right.get(), query, out);
    }
}
