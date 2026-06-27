#ifndef UPPER_MONITOR_TCP_RECEIVER_H
#define UPPER_MONITOR_TCP_RECEIVER_H

#include "protocol.h"

#include <QString>
#include <QObject>
#include <QHostAddress>
#include <QByteArray>
#include <QAbstractSocket>

class QTcpServer;
class QTcpSocket;

class TcpReceiver : public QObject {
    Q_OBJECT
    Q_PROPERTY(qulonglong receivedFrameCount READ receivedFrameCount NOTIFY statsChanged)
    Q_PROPERTY(qulonglong droppedFrameCount READ droppedFrameCount NOTIFY statsChanged)
    Q_PROPERTY(qulonglong crcErrorCount READ crcErrorCount NOTIFY statsChanged)
    Q_PROPERTY(qulonglong resyncCount READ resyncCount NOTIFY statsChanged)

public:
    explicit TcpReceiver(QObject* parent = nullptr);
    ~TcpReceiver() override;

    bool startListen(quint16 port, const QHostAddress& address = QHostAddress::Any);
    void stopListen();
    qulonglong receivedFrameCount() const;
    qulonglong droppedFrameCount() const;
    qulonglong crcErrorCount() const;
    qulonglong resyncCount() const;

signals:
    void packetReceived(const agv_protocol::AgvPacket& packet);
    void clientConnected(const QString& peer);
    void clientDisconnected();
    void errorOccurred(const QString& message);
    void statsChanged();

private slots:
    void onNewConnection();
    void onReadyRead();
    void onClientDisconnected();
    void onSocketError(QAbstractSocket::SocketError socketError);

private:
    enum class ParseState {
        FindHead,
        CheckLength,
        ValidateCrc
    };

    void parseBuffer();
    void resetClient();
    static quint8 byteAt(const QByteArray& buffer, qsizetype index);

    QTcpServer* server_;
    QTcpSocket* client_;
    QByteArray buffer_;
    qulonglong receivedFrameCount_;
    qulonglong droppedFrameCount_;
    qulonglong crcErrorCount_;
    qulonglong resyncCount_;
};

#endif // UPPER_MONITOR_TCP_RECEIVER_H
