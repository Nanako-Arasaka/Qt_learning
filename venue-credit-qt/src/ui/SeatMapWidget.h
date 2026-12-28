#pragma once

#include <QList>
#include <QMap>
#include <QString>
#include <QWidget>

class AccentCardFrame;
class AnimatedVenuePill;
class QButtonGroup;
class QGridLayout;
class QLabel;
class QParallelAnimationGroup;
class QPropertyAnimation;
class QPushButton;
class RollingNumberWidget;
class SeatTileButton;
class ElasticSelectionOverlay;
using SlotSelectionOverlay = ElasticSelectionOverlay;
class SlotTileButton;

struct ResourceTileData {
    QString code;
    QString name;
    QString type;      // "SEAT" | "COURT"
    QString zone;
    QString feature;   // 带电源·静音 | 4人场
    QString state;     // "available" | "occupied" | "violated"
};

struct TimeSlotData {
    QString range;     // e.g. "08:00-10:00"
    int remaining = 0;
    int capacity = 0;
};

class SeatMapWidget : public QWidget {
    Q_OBJECT

public:
    explicit SeatMapWidget(QWidget* parent = nullptr);

    void setResources(const QList<ResourceTileData>& resources);
    void setTimeSlots(const QList<TimeSlotData>& slotsList);
    void setFilterType(const QString& type);
    void setKeyword(const QString& keyword);
    void setResourceState(const QString& code, const QString& state);

    QString selectedResourceCode() const;
    QString selectedResourceName() const;
    QString selectedTimeRange() const;

signals:
    void selectionChanged();
    void bookingRequested(const QString& resourceCode, const QString& timeRange);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void moveFilterIndicator(int index, bool animate);
    void moveSlotIndicator(bool animate);
    void moveSeatIndicator(bool animate);
    void syncSlotWidgets();
    void updateSlotStates();
    void syncTileWidgets();
    void layoutTiles(bool animate);
    void updateTilePresentation(SeatTileButton* btn, const ResourceTileData& r);
    void updateSummary(bool animateChange);

    QList<ResourceTileData> m_resources;
    QList<TimeSlotData> m_slots;
    QString m_filterType = "ALL";
    QString m_keyword;
    QString m_selectedSlot = "14:00-16:00";
    QString m_selectedCode;

    QWidget* m_filterWrap = nullptr;
    QWidget* m_filterIndicator = nullptr;
    QList<QPushButton*> m_filterButtons;
    QButtonGroup* m_filterGroup = nullptr;
    int m_activeFilterIdx = 0;
    QPropertyAnimation* m_indicatorAnim = nullptr;

    QWidget* m_slotCanvas = nullptr;
    QGridLayout* m_slotGrid = nullptr;
    QList<SlotTileButton*> m_slotButtons;
    SlotSelectionOverlay* m_slotOverlay = nullptr;

    QWidget* m_seatCanvas = nullptr;
    QLabel* m_emptyLabel = nullptr;
    QMap<QString, SeatTileButton*> m_tileButtons;
    ElasticSelectionOverlay* m_seatOverlay = nullptr;
    QParallelAnimationGroup* m_filterAnim = nullptr;

    AccentCardFrame* m_actionCard = nullptr;
    QWidget* m_summaryBox = nullptr;
    AnimatedVenuePill* m_selectedVenuePill = nullptr;
    QWidget* m_selectedTimePill = nullptr;
    RollingNumberWidget* m_timeRoller = nullptr;
    RollingNumberWidget* m_remainRoller = nullptr;
    QLabel* m_summaryMetaLabel = nullptr;
    QPushButton* m_bookButton = nullptr;
    QString m_lastSummaryKey;
};
