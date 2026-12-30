#pragma once

#include <QString>
#include <cstdint>

/**
 * @brief 预约单生命周期状态：预约中 -> 使用中 -> 已完成 / 已违约。
 */
enum class ReservationState {
    Reserved,
    InUse,
    Completed,
    Violated,
};

inline QString reservationStateCode(ReservationState state) {
    switch (state) {
    case ReservationState::Reserved: return QStringLiteral("RESERVED");
    case ReservationState::InUse: return QStringLiteral("IN_USE");
    case ReservationState::Completed: return QStringLiteral("COMPLETED");
    case ReservationState::Violated: return QStringLiteral("VIOLATED");
    }
    return QStringLiteral("UNKNOWN");
}

inline bool canTransitionReservationState(ReservationState from, ReservationState to) {
    switch (from) {
    case ReservationState::Reserved:
        return to == ReservationState::InUse || to == ReservationState::Violated;
    case ReservationState::InUse:
        return to == ReservationState::Completed;
    case ReservationState::Completed:
    case ReservationState::Violated:
        return false;
    }
    return false;
}

/**
 * @brief 预约单领域实体，内置状态机合法性校验。
 */
struct Reservation {
    QString reservationNo;
    QString identityNo;
    QString resourceCode;
    qint64 startTimeSec = 0;      // 左闭端点 [startTimeSec, endTimeSec)
    qint64 endTimeSec = 0;        // 右开端点
    qint64 checkinDeadlineSec = 0;
    ReservationState state = ReservationState::Reserved;

    bool transitionTo(ReservationState next) {
        if (!canTransitionReservationState(state, next)) {
            return false;
        }
        state = next;
        return true;
    }

    bool checkIn(qint64 nowSec) {
        if (state != ReservationState::Reserved || nowSec > checkinDeadlineSec) {
            return false;
        }
        return transitionTo(ReservationState::InUse);
    }

    bool complete() {
        return transitionTo(ReservationState::Completed);
    }

    bool markViolated() {
        return transitionTo(ReservationState::Violated);
    }
};
