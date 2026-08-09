#include "upper_monitor/RobotListModel.h"

RobotListModel::RobotListModel(QObject* parent) : QAbstractListModel(parent) {}

int RobotListModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(robots_.size());
}

QVariant RobotListModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) return {};
    const auto& entry = robots_[static_cast<std::size_t>(index.row())];
    const auto& value = entry.telemetry;
    switch (role) {
    case RobotIdRole: return value.robot_id;
    case OnlineRole: return entry.online;
    case SequenceRole: return value.sequence;
    case SceneXRole: return value.x;
    case SceneZRole: return -value.y;
    case YawRole: return value.heading_degrees;
    case BatteryRole: return value.battery_percent;
    case StatusRole: return static_cast<int>(value.status);
    case WheelFlRole: return value.wheel_speeds[0];
    case WheelFrRole: return value.wheel_speeds[1];
    case WheelRlRole: return value.wheel_speeds[2];
    case WheelRrRole: return value.wheel_speeds[3];
    default: return {};
    }
}

QHash<int, QByteArray> RobotListModel::roleNames() const {
    return {{RobotIdRole,"robotId"},{OnlineRole,"online"},{SequenceRole,"sequence"},
            {SceneXRole,"sceneX"},{SceneZRole,"sceneZ"},{YawRole,"yaw"},
            {BatteryRole,"battery"},{StatusRole,"robotStatus"},
            {WheelFlRole,"wheelFl"},{WheelFrRole,"wheelFr"},
            {WheelRlRole,"wheelRl"},{WheelRrRole,"wheelRr"}};
}

int RobotListModel::findRow(quint8 robotId) const {
    for (std::size_t i = 0; i < robots_.size(); ++i)
        if (robots_[i].telemetry.robot_id == robotId) return static_cast<int>(i);
    return -1;
}

int RobotListModel::ensureRow(quint8 robotId) {
    const int existing = findRow(robotId);
    if (existing >= 0) return existing;
    const int row = rowCount();
    beginInsertRows({}, row, row);
    Entry entry; entry.telemetry.robot_id = robotId; robots_.push_back(entry);
    endInsertRows();
    return row;
}

void RobotListModel::setRobotOnline(quint8 robotId) {
    const int row = ensureRow(robotId); robots_[row].online = true;
    emit dataChanged(index(row), index(row), {OnlineRole});
}

void RobotListModel::updateTelemetry(const telemetry::TelemetryData& telemetry) {
    const int row = ensureRow(telemetry.robot_id); robots_[row].telemetry = telemetry;
    emit dataChanged(index(row), index(row));
}

void RobotListModel::setRobotOffline(quint8 robotId) {
    const int row = findRow(robotId); if (row < 0) return;
    robots_[row].online = false; emit dataChanged(index(row), index(row), {OnlineRole});
}

void RobotListModel::setAllOffline() {
    for (int row = 0; row < rowCount(); ++row) robots_[row].online = false;
    if (rowCount() > 0) emit dataChanged(index(0), index(rowCount()-1), {OnlineRole});
}
