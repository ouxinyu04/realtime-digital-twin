#include "upper_monitor/TcpReceiver.h"

#include "upper_monitor/DataController.h"

#include <QAbstractSocket>
#include <QDebug>
#include <QTcpServer>
#include <QTcpSocket>

#include <cstring>

TcpReceiver::TcpReceiver(QObject* parent)
    : QObject(parent),
      server_(new QTcpServer(this)),
      client_(nullptr),
      receivedFrameCount_(0),
      droppedFrameCount_(0),
      crcErrorCount_(0),
      resyncCount_(0)
{
    connect(server_, &QTcpServer::newConnection, this, &TcpReceiver::onNewConnection);
}

TcpReceiver::~TcpReceiver()
{
    stopListen();
}

bool TcpReceiver::startListen(quint16 port, const QHostAddress& address)
{
    if (server_->isListening()) {
        return true;
    }

    if (!server_->listen(address, port)) {
        emit errorOccurred(server_->errorString());
        return false;
    }

    return true;
}

void TcpReceiver::stopListen()
{
    resetClient();
    server_->close();
    buffer_.clear();
}

qulonglong TcpReceiver::receivedFrameCount() const
{
    return receivedFrameCount_;
}

qulonglong TcpReceiver::droppedFrameCount() const
{
    return droppedFrameCount_;
}

qulonglong TcpReceiver::crcErrorCount() const
{
    return crcErrorCount_;
}

qulonglong TcpReceiver::resyncCount() const
{
    return resyncCount_;
}

void TcpReceiver::onNewConnection()
{
    resetClient();

    client_ = server_->nextPendingConnection();
    if (client_ == nullptr) {
        return;
    }

    connect(client_, &QTcpSocket::readyRead, this, &TcpReceiver::onReadyRead);
    connect(client_, &QTcpSocket::disconnected, this, &TcpReceiver::onClientDisconnected);
    connect(client_, &QTcpSocket::errorOccurred, this, &TcpReceiver::onSocketError);

    const QString peer = client_->peerAddress().toString();
    qInfo() << "tcp client connected:" << peer;
    emit clientConnected(peer);
}

void TcpReceiver::onReadyRead()
{
    if (client_ == nullptr) {
        return;
    }

    buffer_.append(client_->readAll());
    parseBuffer();
}

void TcpReceiver::onClientDisconnected()
{
    resetClient();
    qInfo() << "tcp client disconnected";
    emit clientDisconnected();
}

void TcpReceiver::onSocketError(QAbstractSocket::SocketError socketError)
{
    Q_UNUSED(socketError)

    if (client_ != nullptr) {
        emit errorOccurred(client_->errorString());
    }
}

void TcpReceiver::parseBuffer()
{
    ParseState state = ParseState::FindHead;

    while (true) {
        switch (state) {
        case ParseState::FindHead: {
            // 面试考点: TCP 是字节流, 可能出现粘包和半包, 必须先在缓存中定位协议头.
            qulonglong skippedBytes = 0;
            while (buffer_.size() >= 2) {
                if (byteAt(buffer_, 0) == agv_protocol::kHeader1
                    && byteAt(buffer_, 1) == agv_protocol::kHeader2) {
                    state = ParseState::CheckLength;
                    break;
                }

                buffer_.remove(0, 1);
                ++skippedBytes;
            }

            if (skippedBytes > 0) {
                resyncCount_ += skippedBytes;
                qWarning() << "tcp parser resync skipped bytes:" << skippedBytes
                           << "total:" << resyncCount_;
                emit statsChanged();
            }

            if (state != ParseState::CheckLength) {
                return;
            }
            break;
        }
        case ParseState::CheckLength: {
            constexpr int kFixedHeaderSize = 4;
            if (buffer_.size() < kFixedHeaderSize) {
                return;
            }

            const quint8 payloadLength = byteAt(buffer_, 3);
            if (payloadLength != agv_protocol::kPayloadLength) {
                ++droppedFrameCount_;
                ++resyncCount_;
                qWarning() << "tcp parser invalid payload length:" << payloadLength
                           << "dropped:" << droppedFrameCount_
                           << "resync:" << resyncCount_;
                emit statsChanged();
                buffer_.remove(0, 2);
                state = ParseState::FindHead;
                break;
            }

            const int packetSize = kFixedHeaderSize + payloadLength + 1;
            if (buffer_.size() < packetSize) {
                return;
            }

            state = ParseState::ValidateCrc;
            break;
        }
        case ParseState::ValidateCrc: {
            const int packetSize = static_cast<int>(agv_protocol::kPacketSize);
            const QByteArray packetBytes = buffer_.left(packetSize);

            agv_protocol::AgvPacket packet{};
            // 面试考点: pragma pack(1) 保证结构体布局与二进制协议一致, memcpy 后字段偏移才可靠.
            std::memcpy(&packet, packetBytes.constData(), sizeof(packet));

            if (agv_protocol::calculate_crc8(packet) == packet.crc8) {
                // 面试考点: Qt::QueuedConnection 会把信号投递到目标线程事件队列, UI 忙碌时可能延迟处理.
                // 面试考点: 这里先入线程安全队列, 信号只作为通知, 数据完整性由 SafeQueue 保护.
                DataController::instance().pushPacket(packet);
                ++receivedFrameCount_;
                emit statsChanged();
                emit packetReceived(packet);
                buffer_.remove(0, packetSize);
            } else {
                ++droppedFrameCount_;
                ++crcErrorCount_;
                ++resyncCount_;
                qWarning() << "tcp parser crc error:"
                           << "crc_errors:" << crcErrorCount_
                           << "dropped:" << droppedFrameCount_
                           << "resync:" << resyncCount_;
                emit statsChanged();
                buffer_.remove(0, 1);
            }

            state = ParseState::FindHead;
            break;
        }
        }
    }
}

void TcpReceiver::resetClient()
{
    if (client_ == nullptr) {
        return;
    }

    QObject::disconnect(client_, nullptr, this, nullptr);
    client_->close();
    client_->deleteLater();
    client_ = nullptr;
}

quint8 TcpReceiver::byteAt(const QByteArray& buffer, qsizetype index)
{
    // 面试考点: 原始二进制数据应按 unsigned char 读取, 避免 char 有符号时发生符号扩展.
    const auto* bytes = reinterpret_cast<const unsigned char*>(buffer.constData());
    return static_cast<quint8>(bytes[index]);
}
