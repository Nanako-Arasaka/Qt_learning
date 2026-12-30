#pragma once

#include <QString>

enum class ResourceType {
    Seat,
    Court,
};

/**
 * @brief 公共资源抽象基类，统一自习室座位（Seat）与体育场地（Court）的通用属性与接口。
 */
class Resource {
public:
    Resource(QString code, QString name, QString zone, int hourlyRateCents = 0)
        : m_code(std::move(code)),
          m_name(std::move(name)),
          m_zone(std::move(zone)),
          m_hourlyRateCents(hourlyRateCents) {}

    virtual ~Resource() = default;

    virtual ResourceType type() const = 0;
    virtual QString typeLabel() const = 0;
    virtual QString featureSummary() const = 0;

    const QString& code() const { return m_code; }
    const QString& name() const { return m_name; }
    const QString& zone() const { return m_zone; }
    int hourlyRateCents() const { return m_hourlyRateCents; }
    bool isActive() const { return m_active; }
    void setActive(bool active) { m_active = active; }

private:
    QString m_code;
    QString m_name;
    QString m_zone;
    int m_hourlyRateCents = 0;
    bool m_active = true;
};

/**
 * @brief 自习室座位资源，包含电源与静音区属性。
 */
class Seat final : public Resource {
public:
    Seat(QString code, QString name, QString zone, bool hasPower, bool isQuiet, int hourlyRateCents = 0)
        : Resource(std::move(code), std::move(name), std::move(zone), hourlyRateCents),
          m_hasPower(hasPower),
          m_isQuiet(isQuiet) {}

    ResourceType type() const override { return ResourceType::Seat; }
    QString typeLabel() const override { return QStringLiteral("SEAT"); }

    QString featureSummary() const override {
        if (m_hasPower && m_isQuiet) return QStringLiteral("带电源·静音");
        if (m_hasPower) return QStringLiteral("带电源");
        if (m_isQuiet) return QStringLiteral("静音区");
        return QStringLiteral("普通座");
    }

    bool hasPower() const { return m_hasPower; }
    bool isQuiet() const { return m_isQuiet; }

private:
    bool m_hasPower = false;
    bool m_isQuiet = false;
};

/**
 * @brief 体育场地资源，包含运动分类与最大容纳人数。
 */
class Court final : public Resource {
public:
    Court(QString code, QString name, QString zone, QString sportCategory, int maxPlayers, int hourlyRateCents = 0)
        : Resource(std::move(code), std::move(name), std::move(zone), hourlyRateCents),
          m_sportCategory(std::move(sportCategory)),
          m_maxPlayers(maxPlayers) {}

    ResourceType type() const override { return ResourceType::Court; }
    QString typeLabel() const override { return QStringLiteral("COURT"); }

    QString featureSummary() const override {
        return QString("%1人场").arg(m_maxPlayers);
    }

    const QString& sportCategory() const { return m_sportCategory; }
    int maxPlayers() const { return m_maxPlayers; }

private:
    QString m_sportCategory;
    int m_maxPlayers = 1;
};
