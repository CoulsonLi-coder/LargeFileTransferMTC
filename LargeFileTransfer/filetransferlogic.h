#ifndef FILETRANSFERLOGIC_H
#define FILETRANSFERLOGIC_H

#include <QObject>
#include <QUdpSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QList>
#include <QFile>

class FileTransferLogic : public QObject
{
    Q_OBJECT
public:
    explicit FileTransferLogic(QObject *parent = nullptr);
    ~FileTransferLogic();

    // 发送文件
    void sendFile(int clientIndex, const QString &filePath);

    // 移除客户端
    void removeClient(int clientIndex);

signals:
    // 新客户端连接信号
    void newClientConnected();

    // 传输完成信号
    void transferCompleted(int clientIndex);

private slots:
    // 发送UDP广播
    void broadcastUdp();

    // 新的TCP连接
    void onNewTcpConnection();

    // 读取客户端数据
    void readClientData();

    // 客户端断开连接
    void onClientDisconnected();

    // 文件发送进度
    void onFileSendProgress(qint64 bytesSent);

private:
    QUdpSocket *udpSocket;
    QTcpServer *tcpServer;
    QTimer *broadcastTimer;

    // 存储客户端连接
    QList<QTcpSocket*> clientSockets;

    // 正在发送的文件
    QFile *sendingFile;
    int currentClientIndex;
};

#endif // FILETRANSFERLOGIC_H
