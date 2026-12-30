#pragma once

#include "CreditLedger.h"
#include "IntervalTree.h"
#include "Resource.h"

#include <QString>
#include <memory>

enum class ValidationErrorCode {
    None = 0,
    InvalidTimeRange,
    ResourceInactive,
    IntervalConflict,
    UserNotFound,
    InsufficientCredit,
};

struct ValidationResult {
    bool ok = true;
    ValidationErrorCode code = ValidationErrorCode::None;
    QString message;

    static ValidationResult pass() {
        return {true, ValidationErrorCode::None, QString()};
    }

    static ValidationResult fail(ValidationErrorCode errCode, QString msg) {
        return {false, errCode, std::move(msg)};
    }
};

struct BookingValidationContext {
    QString identityNo;
    const Resource* resource = nullptr;
    TimeInterval interval;
    const IntervalTree* intervalTree = nullptr;
    const CreditHashTable* creditTable = nullptr;
    int minCreditThreshold = CreditHashTable::kMinAllowedScore;
};

/**
 * @brief 预约校验责任链基类（Chain of Responsibility）。
 */
class ValidationHandler {
public:
    virtual ~ValidationHandler() = default;

    std::shared_ptr<ValidationHandler> setNext(std::shared_ptr<ValidationHandler> next) {
        m_next = std::move(next);
        return m_next;
    }

    ValidationResult validate(const BookingValidationContext& ctx) const {
        const ValidationResult current = check(ctx);
        if (!current.ok) {
            return current;
        }
        return m_next ? m_next->validate(ctx) : ValidationResult::pass();
    }

protected:
    virtual ValidationResult check(const BookingValidationContext& ctx) const = 0;

private:
    std::shared_ptr<ValidationHandler> m_next;
};

/**
 * @brief 环节 1：时段区间合法性与资源可用状态校验。
 */
class TimeAndResourceValidator final : public ValidationHandler {
protected:
    ValidationResult check(const BookingValidationContext& ctx) const override {
        if (!ctx.interval.isValid()) {
            return ValidationResult::fail(
                ValidationErrorCode::InvalidTimeRange,
                QStringLiteral("预约时间区间无效，结束时间必须晚于开始时间"));
        }
        if (!ctx.resource || !ctx.resource->isActive()) {
            return ValidationResult::fail(
                ValidationErrorCode::ResourceInactive,
                QStringLiteral("目标资源不存在或当前不可预约"));
        }
        return ValidationResult::pass();
    }
};

/**
 * @brief 环节 2：基于区间树的多时段重叠冲突校验。
 */
class IntervalConflictValidator final : public ValidationHandler {
protected:
    ValidationResult check(const BookingValidationContext& ctx) const override {
        if (ctx.intervalTree && ctx.intervalTree->hasConflict(ctx.interval)) {
            return ValidationResult::fail(
                ValidationErrorCode::IntervalConflict,
                QStringLiteral("所选时段与已有预约存在时间重叠，请更换时段或资源"));
        }
        return ValidationResult::pass();
    }
};

/**
 * @brief 环节 3：基于信用哈希表的信用分阈值拦截（低分拒单契约）。
 */
class CreditScoreValidator final : public ValidationHandler {
protected:
    ValidationResult check(const BookingValidationContext& ctx) const override {
        if (!ctx.creditTable) {
            return ValidationResult::fail(
                ValidationErrorCode::UserNotFound,
                QStringLiteral("信用档案服务未就绪"));
        }
        const auto score = ctx.creditTable->findScore(ctx.identityNo);
        if (!score.has_value()) {
            return ValidationResult::fail(
                ValidationErrorCode::UserNotFound,
                QString("未找到证件号 %1 的信用档案").arg(ctx.identityNo));
        }
        if (*score < ctx.minCreditThreshold) {
            return ValidationResult::fail(
                ValidationErrorCode::InsufficientCredit,
                QString("当前信用分 %1（低于阈值 %2），禁止发起预约")
                    .arg(*score)
                    .arg(ctx.minCreditThreshold));
        }
        return ValidationResult::pass();
    }
};

inline std::shared_ptr<ValidationHandler> createDefaultValidationChain() {
    auto step1 = std::make_shared<TimeAndResourceValidator>();
    auto step2 = std::make_shared<IntervalConflictValidator>();
    auto step3 = std::make_shared<CreditScoreValidator>();
    step1->setNext(step2)->setNext(step3);
    return step1;
}
