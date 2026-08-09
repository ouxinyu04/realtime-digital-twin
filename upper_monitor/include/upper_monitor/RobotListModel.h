#ifndef UPPER_MONITOR_ROBOT_LIST_MODEL_H
#define UPPER_MONITOR_ROBOT_LIST_MODEL_H

#include "telemetry_core/telemetry_data.h"

#include <QAbstractListModel>
#include <vector>

class RobotListModel : public QAbstractListModel {
    Q_OBJECT
public:
    enum Role {
        RobotIdRole = Qt::UserRole + 1, OnlineRole, SequenceRole,
        SceneXRole, SceneZRole, YawRole, BatteryRole, StatusRole,
        WheelFlRole, WheelFrRole, WheelRlRole, WheelRrRole
    };

    explicit RobotListModel(QObject* parent = nullptr);
    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

public slots:
    void setRobotOnline(quint8 robotId);
    void updateTelemetry(const telemetry::TelemetryData& telemetry);
    void setRobotOffline(quint8 robotId);
    void setAllOffline();

private:
    struct Entry { telemetry::TelemetryData telemetry{}; bool online{false}; };
    int findRow(quint8 robotId) const;
    int ensureRow(quint8 robotId);
    std::vector<Entry> robots_;
};

#endif
