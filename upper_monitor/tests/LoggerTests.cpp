#include "upper_monitor/Logger.h"

#include <QDebug>
#include <QTemporaryDir>
#include <QTest>
#include <QVariantMap>

namespace {

QVariantMap logAt(const QVariantList& logs, int index)
{
    return logs[index].toMap();
}

} // namespace

class LoggerTests : public QObject {
    Q_OBJECT

private slots:
    void warnAndErrorAreCached();
    void infoDoesNotEnterRecentLogCache();
    void recentLogCacheKeepsLastHundredEntries();
};

void LoggerTests::warnAndErrorAreCached()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(Logger::initialize(dir.path()));
    Logger::clearRecentWarningErrorLogs();

    qWarning().noquote() << "logger-test-warn";
    qCritical().noquote() << "logger-test-error";

    const QVariantList logs = Logger::recentWarningErrorLogs();
    QCOMPARE(logs.size(), 2);
    QCOMPARE(logAt(logs, 0).value(QStringLiteral("level")).toString(), QStringLiteral("WARN"));
    QCOMPARE(logAt(logs, 0).value(QStringLiteral("message")).toString(), QStringLiteral("logger-test-warn"));
    QVERIFY(!logAt(logs, 0).value(QStringLiteral("timestamp")).toString().isEmpty());
    QCOMPARE(logAt(logs, 1).value(QStringLiteral("level")).toString(), QStringLiteral("ERROR"));
    QCOMPARE(logAt(logs, 1).value(QStringLiteral("message")).toString(), QStringLiteral("logger-test-error"));

    Logger::shutdown();
    Logger::clearRecentWarningErrorLogs();
}

void LoggerTests::infoDoesNotEnterRecentLogCache()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(Logger::initialize(dir.path()));
    Logger::clearRecentWarningErrorLogs();

    qInfo().noquote() << "logger-test-info";

    QCOMPARE(Logger::recentWarningErrorLogs().size(), 0);

    Logger::shutdown();
    Logger::clearRecentWarningErrorLogs();
}

void LoggerTests::recentLogCacheKeepsLastHundredEntries()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(Logger::initialize(dir.path()));
    Logger::clearRecentWarningErrorLogs();

    for (int i = 0; i < 105; ++i) {
        qWarning().noquote() << QStringLiteral("logger-test-warn-%1").arg(i);
    }

    const QVariantList logs = Logger::recentWarningErrorLogs();
    QCOMPARE(logs.size(), 100);
    QCOMPARE(logAt(logs, 0).value(QStringLiteral("message")).toString(), QStringLiteral("logger-test-warn-5"));
    QCOMPARE(logAt(logs, 99).value(QStringLiteral("message")).toString(), QStringLiteral("logger-test-warn-104"));

    Logger::shutdown();
    Logger::clearRecentWarningErrorLogs();
}

QTEST_MAIN(LoggerTests)

#include "LoggerTests.moc"
