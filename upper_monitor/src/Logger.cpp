#include "upper_monitor/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMetaObject>
#include <QMutex>
#include <QMutexLocker>
#include <QTextStream>
#include <QVariantMap>

namespace {

constexpr int kMaxRecentWarningErrorLogs = 100;

QFile* g_logFile = nullptr;
QMutex g_logMutex;
QVariantList g_recentWarningErrorLogs;

QString levelToString(QtMsgType type)
{
    switch (type) {
    case QtDebugMsg:
        return QStringLiteral("DEBUG");
    case QtInfoMsg:
        return QStringLiteral("INFO");
    case QtWarningMsg:
        return QStringLiteral("WARN");
    case QtCriticalMsg:
        return QStringLiteral("ERROR");
    case QtFatalMsg:
        return QStringLiteral("FATAL");
    }

    return QStringLiteral("UNKNOWN");
}

bool shouldCache(QtMsgType type)
{
    return type == QtWarningMsg
        || type == QtCriticalMsg
        || type == QtFatalMsg;
}

void notifyRecentLogsChanged()
{
    QMetaObject::invokeMethod(
        Logger::logCenter(),
        &LogCenter::recentLogsChanged,
        Qt::QueuedConnection);
}

void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss.zzz"));
    const QString level = levelToString(type);
    QString text = QStringLiteral("[%1] [%2] %3")
                       .arg(timestamp)
                       .arg(level, message);

    if (context.file != nullptr && context.line > 0) {
        text.append(QStringLiteral(" (%1:%2)")
                        .arg(QString::fromUtf8(context.file))
                        .arg(context.line));
    }

    bool recentLogsChanged = false;
    {
        QMutexLocker locker(&g_logMutex);
        if (g_logFile != nullptr && g_logFile->isOpen()) {
            QTextStream stream(g_logFile);
            stream << text << Qt::endl;
            g_logFile->flush();
        }

        if (shouldCache(type)) {
            QVariantMap item;
            item.insert(QStringLiteral("level"), level);
            item.insert(QStringLiteral("message"), message);
            item.insert(QStringLiteral("timestamp"), timestamp);
            g_recentWarningErrorLogs.push_back(item);
            while (g_recentWarningErrorLogs.size() > kMaxRecentWarningErrorLogs) {
                g_recentWarningErrorLogs.removeFirst();
            }
            recentLogsChanged = true;
        }
    }

    if (recentLogsChanged) {
        notifyRecentLogsChanged();
    }

    fprintf(stderr, "%s\n", text.toLocal8Bit().constData());
    fflush(stderr);

    if (type == QtFatalMsg) {
        abort();
    }
}

} // namespace

LogCenter::LogCenter(QObject* parent)
    : QObject(parent)
{
}

QVariantList LogCenter::recentLogs() const
{
    return Logger::recentWarningErrorLogs();
}

int LogCenter::recentLogCount() const
{
    return Logger::recentWarningErrorLogs().size();
}

bool Logger::initialize(const QString& logDirectory)
{
    QDir dir(logDirectory);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        return false;
    }

    const QString filePath = dir.filePath(
        QStringLiteral("upper_monitor_%1.log")
            .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_hhmmss"))));

    QFile* file = new QFile(filePath);
    if (!file->open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        delete file;
        return false;
    }

    {
        QMutexLocker locker(&g_logMutex);
        delete g_logFile;
        g_logFile = file;
    }

    qInstallMessageHandler(messageHandler);
    qInfo().noquote() << "logger initialized:" << QFileInfo(filePath).absoluteFilePath();
    return true;
}

void Logger::shutdown()
{
    qInstallMessageHandler(nullptr);

    QMutexLocker locker(&g_logMutex);
    if (g_logFile != nullptr) {
        if (g_logFile->isOpen()) {
            g_logFile->flush();
            g_logFile->close();
        }
        delete g_logFile;
        g_logFile = nullptr;
    }
}

LogCenter* Logger::logCenter()
{
    static LogCenter center;
    return &center;
}

QVariantList Logger::recentWarningErrorLogs()
{
    QMutexLocker locker(&g_logMutex);
    return g_recentWarningErrorLogs;
}

void Logger::clearRecentWarningErrorLogs()
{
    {
        QMutexLocker locker(&g_logMutex);
        g_recentWarningErrorLogs.clear();
    }

    notifyRecentLogsChanged();
}
