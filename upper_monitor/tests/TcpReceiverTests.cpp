#include "protocol.h"
#include "upper_monitor/DataController.h"
#include "upper_monitor/TcpReceiver.h"

#include <QElapsedTimer>
#include <QSignalSpy>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTest>

namespace {

constexpr int kWaitMs = 1000;

float wheelSpeedAt(std::size_t index)
{
    return static_cast<float>(index + 1) * 10.0F;
}

agv_protocol::AgvPacket makePacket(std::uint8_t deviceId = 1)
{
    float wheelSpeeds[agv_protocol::kWheelCount] = {};
    for (std::size_t i = 0; i < agv_protocol::kWheelCount; ++i) {
        wheelSpeeds[i] = wheelSpeedAt(i);
    }

    return agv_protocol::make_packet(deviceId, 1.0F, 2.0F, 30.0F, 90.0F, wheelSpeeds);
}

QByteArray packetBytes(const agv_protocol::AgvPacket& packet)
{
    return QByteArray(reinterpret_cast<const char*>(&packet), static_cast<int>(sizeof(packet)));
}

bool waitForCount(QSignalSpy& spy, int count)
{
    QElapsedTimer timer;
    timer.start();

    while (spy.count() < count && timer.elapsed() < kWaitMs) {
        spy.wait(kWaitMs - static_cast<int>(timer.elapsed()));
    }

    return spy.count() >= count;
}

class TcpReceiverHarness {
public:
    TcpReceiverHarness()
    {
        DataController::instance().clearPackets();
    }

    bool start()
    {
        if (!receiver.startListen(0, QHostAddress::LocalHost)) {
            return false;
        }

        const auto servers = receiver.findChildren<QTcpServer*>();
        if (servers.isEmpty()) {
            return false;
        }

        port = servers.front()->serverPort();
        socket.connectToHost(QHostAddress::LocalHost, port);
        return socket.waitForConnected(kWaitMs);
    }

    void write(const QByteArray& data)
    {
        QCOMPARE(socket.write(data), static_cast<qint64>(data.size()));
        QVERIFY(socket.waitForBytesWritten(kWaitMs));
    }

    TcpReceiver receiver;
    QTcpSocket socket;
    quint16 port = 0;
};

} // namespace

class TcpReceiverTests : public QObject {
    Q_OBJECT

private slots:
    void normalPacketAccepted();
    void stickyPacketsAccepted();
    void halfPacketAccepted();
    void crcErrorDroppedAndResynced();
    void cameraFrameEncodedIntoNetworkQueue();
};

void TcpReceiverTests::normalPacketAccepted()
{
    TcpReceiverHarness harness;
    QVERIFY(harness.start());

    QSignalSpy packetSpy(&harness.receiver, &TcpReceiver::packetReceived);
    harness.write(packetBytes(makePacket()));

    QVERIFY(waitForCount(packetSpy, 1));
    QCOMPARE(harness.receiver.receivedFrameCount(), 1ULL);
    QCOMPARE(harness.receiver.droppedFrameCount(), 0ULL);
    QCOMPARE(harness.receiver.crcErrorCount(), 0ULL);
}

void TcpReceiverTests::stickyPacketsAccepted()
{
    TcpReceiverHarness harness;
    QVERIFY(harness.start());

    QSignalSpy packetSpy(&harness.receiver, &TcpReceiver::packetReceived);
    QByteArray bytes;
    bytes.append(packetBytes(makePacket(1)));
    bytes.append(packetBytes(makePacket(2)));
    harness.write(bytes);

    QVERIFY(waitForCount(packetSpy, 2));
    QCOMPARE(harness.receiver.receivedFrameCount(), 2ULL);
    QCOMPARE(harness.receiver.droppedFrameCount(), 0ULL);
}

void TcpReceiverTests::halfPacketAccepted()
{
    TcpReceiverHarness harness;
    QVERIFY(harness.start());

    QSignalSpy packetSpy(&harness.receiver, &TcpReceiver::packetReceived);
    const QByteArray bytes = packetBytes(makePacket());
    const int splitIndex = bytes.size() / 2;
    harness.write(bytes.left(splitIndex));
    QTest::qWait(20);
    QCOMPARE(packetSpy.count(), 0);

    harness.write(bytes.mid(splitIndex));

    QVERIFY(waitForCount(packetSpy, 1));
    QCOMPARE(harness.receiver.receivedFrameCount(), 1ULL);
    QCOMPARE(harness.receiver.droppedFrameCount(), 0ULL);
}

void TcpReceiverTests::crcErrorDroppedAndResynced()
{
    TcpReceiverHarness harness;
    QVERIFY(harness.start());

    QSignalSpy packetSpy(&harness.receiver, &TcpReceiver::packetReceived);
    auto badPacket = makePacket(1);
    badPacket.crc8 ^= 0xFF;

    QByteArray bytes;
    bytes.append(packetBytes(badPacket));
    bytes.append(packetBytes(makePacket(2)));
    harness.write(bytes);

    QVERIFY(waitForCount(packetSpy, 1));
    QCOMPARE(harness.receiver.receivedFrameCount(), 1ULL);
    QCOMPARE(harness.receiver.droppedFrameCount(), 1ULL);
    QCOMPARE(harness.receiver.crcErrorCount(), 1ULL);
    QVERIFY(harness.receiver.resyncCount() > 0);
}

void TcpReceiverTests::cameraFrameEncodedIntoNetworkQueue()
{
    DataController::instance().clearVideoPackets();

    CameraFrame frame{};
    frame.frameId = 7;
    frame.timestampMs = 1000;
    frame.width = 4;
    frame.height = 4;
    frame.keyFrameHint = true;
    frame.pixels.assign(static_cast<std::size_t>(frame.width) * frame.height * 3, 128);

    DataController::instance().enqueueCameraFrame(frame);

    EncodedVideoPacket packet{};
    QVERIFY(DataController::instance().tryPopVideoPacket(packet));
    QCOMPARE(packet.frameId, frame.frameId);
    QCOMPARE(packet.width, frame.width);
    QCOMPARE(packet.height, frame.height);
    QVERIFY(packet.keyFrame);
    QVERIFY(!packet.payload.empty());
    QCOMPARE(DataController::instance().pendingVideoPacketCount(), std::size_t{0});
}

QTEST_MAIN(TcpReceiverTests)

#include "TcpReceiverTests.moc"
