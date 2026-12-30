#pragma once

#include <QString>
#include <algorithm>
#include <cstdint>

/**
 * @brief 违约扣分策略抽象基类（Strategy Pattern）：按违约超时时长计算扣分值。
 */
class PenaltyStrategy {
public:
    virtual ~PenaltyStrategy() = default;

    virtual int calculatePenalty(qint64 overdueSeconds) const = 0;
    virtual QString strategyName() const = 0;
    virtual QString describePenalty(qint64 overdueSeconds) const = 0;
};

/**
 * @brief 阶梯违约扣分策略：
 *        - 未超时 (<= 0s): 0 分
 *        - 轻度超时 (1s ~ 15min): 扣 5 分
 *        - 中度超时 (15min ~ 30min): 扣 15 分
 *        - 严重爽约 (> 30min): 扣 25 分
 */
class TieredOverduePenaltyStrategy final : public PenaltyStrategy {
public:
    int calculatePenalty(qint64 overdueSeconds) const override {
        if (overdueSeconds <= 0) return 0;
        if (overdueSeconds <= 15 * 60) return 5;
        if (overdueSeconds <= 30 * 60) return 15;
        return 25;
    }

    QString strategyName() const override {
        return QStringLiteral("阶梯超时扣分策略");
    }

    QString describePenalty(qint64 overdueSeconds) const override {
        const int points = calculatePenalty(overdueSeconds);
        if (points == 0) return QStringLiteral("按时签到，未扣分");
        const qint64 mins = std::max<qint64>(1, (overdueSeconds + 59) / 60);
        return QString("超时 %1 分钟未签到，按阶梯规则扣除 %2 分").arg(mins).arg(points);
    }
};

/**
 * @brief 线性累计扣分策略：每超期一个步长（默认 10 分钟）扣固定分值，带单次扣分上限。
 */
class LinearOverduePenaltyStrategy final : public PenaltyStrategy {
public:
    LinearOverduePenaltyStrategy(int stepMinutes = 10, int pointsPerStep = 5, int maxPenalty = 30)
        : m_stepSeconds(std::max(1, stepMinutes) * 60LL),
          m_pointsPerStep(std::max(1, pointsPerStep)),
          m_maxPenalty(std::max(1, maxPenalty)) {}

    int calculatePenalty(qint64 overdueSeconds) const override {
        if (overdueSeconds <= 0) return 0;
        const qint64 steps = (overdueSeconds + m_stepSeconds - 1) / m_stepSeconds;
        return static_cast<int>(std::min<qint64>(m_maxPenalty, steps * m_pointsPerStep));
    }

    QString strategyName() const override {
        return QStringLiteral("线性累计扣分策略");
    }

    QString describePenalty(qint64 overdueSeconds) const override {
        const int points = calculatePenalty(overdueSeconds);
        if (points == 0) return QStringLiteral("按时签到，未扣分");
        const qint64 mins = std::max<qint64>(1, (overdueSeconds + 59) / 60);
        return QString("超时 %1 分钟未签到，按线性规则扣除 %2 分").arg(mins).arg(points);
    }

private:
    qint64 m_stepSeconds = 600;
    int m_pointsPerStep = 5;
    int m_maxPenalty = 30;
};
