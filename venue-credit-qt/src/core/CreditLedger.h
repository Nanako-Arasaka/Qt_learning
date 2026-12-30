#pragma once

#include <QString>
#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

/**
 * @brief 信用流水记录：每次加减分必须生成对应流水。
 */
struct CreditLedgerEntry {
    QString identityNo;
    QString reservationNo;
    int delta = 0;
    int scoreBefore = 100;
    int scoreAfter = 100;
    QString reason;
    qint64 timestampSec = 0;
};

/**
 * @brief 链地址法哈希表：提供学号 / 身份证号到用户信用分的 O(1) 均摊查询与阈值校验。
 */
class CreditHashTable {
public:
    static constexpr int kDefaultScore = 100;
    static constexpr int kMinAllowedScore = 60;

    explicit CreditHashTable(std::size_t initialBuckets = 16)
        : m_buckets(std::max<std::size_t>(8, initialBuckets)) {}

    void upsert(const QString& identityNo, int score) {
        if (identityNo.isEmpty()) return;
        if (static_cast<double>(m_size + 1) / static_cast<double>(m_buckets.size()) > 0.75) {
            rehash(m_buckets.size() * 2);
        }
        const int clamped = std::clamp(score, 0, 100);
        auto& bucket = m_buckets[bucketIndex(identityNo, m_buckets.size())];
        for (auto& node : bucket) {
            if (node.identityNo == identityNo) {
                node.score = clamped;
                return;
            }
        }
        bucket.push_back({identityNo, clamped});
        ++m_size;
    }

    std::optional<int> findScore(const QString& identityNo) const {
        if (identityNo.isEmpty()) return std::nullopt;
        const auto& bucket = m_buckets[bucketIndex(identityNo, m_buckets.size())];
        for (const auto& node : bucket) {
            if (node.identityNo == identityNo) {
                return node.score;
            }
        }
        return std::nullopt;
    }

    bool canReserve(const QString& identityNo, int threshold = kMinAllowedScore) const {
        const auto score = findScore(identityNo);
        return score.has_value() && *score >= threshold;
    }

    /**
     * @brief 原子更新信用分并生成对应的信用流水记录（调用方再与数据库同事务落盘）。
     */
    std::optional<CreditLedgerEntry> applyDelta(const QString& identityNo,
                                                int delta,
                                                const QString& reservationNo,
                                                const QString& reason,
                                                qint64 timestampSec) {
        const auto current = findScore(identityNo);
        if (!current.has_value()) {
            return std::nullopt;
        }
        const int before = *current;
        const int after = std::clamp(before + delta, 0, 100);
        upsert(identityNo, after);
        return CreditLedgerEntry{identityNo, reservationNo, after - before, before, after, reason, timestampSec};
    }

    std::size_t size() const { return m_size; }
    std::size_t bucketCount() const { return m_buckets.size(); }

private:
    struct Entry {
        QString identityNo;
        int score = kDefaultScore;
    };

    static std::size_t fnv1a(const QString& key) {
        std::size_t hash = 14695981039346656037ULL;
        for (const QChar ch : key) {
            const ushort code = ch.unicode();
            hash ^= static_cast<unsigned char>(code & 0xFF);
            hash *= 1099511628211ULL;
            hash ^= static_cast<unsigned char>((code >> 8) & 0xFF);
            hash *= 1099511628211ULL;
        }
        return hash;
    }

    static std::size_t bucketIndex(const QString& key, std::size_t mod) {
        return fnv1a(key) % mod;
    }

    void rehash(std::size_t newBucketCount) {
        std::vector<std::vector<Entry>> next(newBucketCount);
        for (const auto& bucket : m_buckets) {
            for (const auto& node : bucket) {
                next[bucketIndex(node.identityNo, newBucketCount)].push_back(node);
            }
        }
        m_buckets.swap(next);
    }

    std::vector<std::vector<Entry>> m_buckets;
    std::size_t m_size = 0;
};
