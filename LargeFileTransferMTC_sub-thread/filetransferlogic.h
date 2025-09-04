#ifndef FILETRANSFERLOGIC_H
#define FILETRANSFERLOGIC_H

#include <QObject>
#include <QUdpSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QList>
#include <QTimer>
#include "filesender.h"

// 控制文件传输逻辑的核心类
class FileTransferLogic : public QObject
{
    Q_OBJECT
public:
    explicit FileTransferLogic(QObject *parent = nullptr);
    ~FileTransferLogic() override;

    // 发送文件到指定客户端
    void sendFile(int clientIndex, const QString &filePath);
    // 移除指定客户端
    void removeClient(int clientIndex);
    // 获取客户端连接数
    int getClientCount() const { return m_clientSockets.count(); }
    void broadcastUdp();
signals:
    // 新客户端连接
    void newClientConnected();
    // 传输进度更新
    void transferProgress(int clientIndex, qint64 bytesSent, qint64 totalBytes);
    // 传输完成
    void transferCompleted(int clientIndex);
    // 传输失败
    void transferFailed(int clientIndex, const QString &error);
    // 客户端断开连接
    void clientDisconnected(int clientIndex);

private slots:
    // 处理新的TCP连接（服务端核心：被动接受）
    void onNewConnection();
    // 客户端断开连接
    void onDisconnected();
    // 处理套接字错误
    // void onSocketError(QAbstractSocket::SocketError error);

private:
    QUdpSocket *udpSocket;      // UDP套接字（用于广播服务端IP）
    QTcpServer *m_tcpServer;                // TCP服务器
    QList<QTcpSocket*> m_clientSockets;     // 客户端套接字列表
    QList<FileSender*> m_fileSenders;       // 文件发送线程列表
    const quint16 m_serverPort = 45329;     // 服务端监听端口
    QTimer *broadcastTimer;     // UDP广播定时器（控制广播频率）
};

#endif // FILETRANSFERLOGIC_H
