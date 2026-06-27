#ifndef UPPER_MONITOR_LOGGER_H
#define UPPER_MONITOR_LOGGER_H

#include <QObject>
#include <QString>
#include <QVariantList>

class LogCenter : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList recentLogs READ recentLogs NOTIFY recentLogsChanged)
    Q_PROPERTY(int recentLogCount READ recentLogCount NOTIFY recentLogsChanged)

public:
    explicit LogCenter(QObject* parent = nullptr);

    QVariantList recentLogs() const;
    int recentLogCount() const;

signals:
    void recentLogsChanged();
};

class Logger {
public:
    static bool initialize(const QString& logDirectory);
    static void shutdown();
    static LogCenter* logCenter();
    static QVariantList recentWarningErrorLogs();
    static void clearRecentWarningErrorLogs();

private:
    Logger() = delete;
};

#endif // UPPER_MONITOR_LOGGER_H
