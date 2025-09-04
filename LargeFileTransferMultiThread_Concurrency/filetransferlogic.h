#ifndef FILETRANSFERLOGIC_H
#define FILETRANSFERLOGIC_H

#include <QObject>
#include <QUdpSocket>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>
#include <QList>
#include "filesender.h" // 包含文件发送线程类

class FileTransferLogic : public QObject
{
    Q_OBJECT
public:
    explicit FileTransferLogic(QObject *parent = nullptr);
    ~FileTransferLogic() override;

    // 对外接口：向指定客户端发送文件（客户端索引、文件路径）
    void sendFile(int clientIndex, const QString &filePath);

    // 对外接口：移除指定客户端的连接和线程（客户端索引）
    void removeClient(int clientIndex);

signals:
    // 1. 通知UI：新客户端连接（触发UI添加一行控件）
    void newClientConnected();

    // 2. 通知UI：传输完成（客户端索引，用于启用复选框）
    void transferCompleted(int clientIndex);

    // 3. 通知UI：传输进度（客户端索引、已发字节、总字节，用于更新文本框）
    void transferProgress(int clientIndex, qint64 bytesSent, qint64 totalBytes);

    // 4. 通知UI：传输失败（客户端索引、错误信息，用于显示错误）
    void transferFailed(int clientIndex, const QString &error);

private slots:
    // 1. UDP广播：定期发送服务端IP（每5秒一次）
    void broadcastUdp();

    // 2. TCP服务器：处理新的客户端连接
    void onNewTcpConnection();

    // 3. TCP客户端：读取客户端发送的数据（预留扩展）
    void readClientData();

    // 4. TCP客户端：处理客户端断开连接
    void onClientDisconnected();

    // 5. 处理子线程的套接字请求（子线程触发，主线程执行）
    void onSocketRequested(int clientIndex);

    // 6. 处理子线程的数据发送请求（子线程触发，主线程执行）
    void onSendBatchesRequested(QTcpSocket *socket, const QList<QByteArray> &batches);

private:
    QUdpSocket *udpSocket;      // UDP套接字（用于广播服务端IP）
    QTcpServer *tcpServer;      // TCP服务器（用于监听客户端连接）
    QTimer *broadcastTimer;     // UDP广播定时器（控制广播频率）

    QList<QTcpSocket*> clientSockets;  // 存储所有客户端的TCP套接字（主线程创建/操作）
    QList<FileSender*> fileSenders;    // 存储所有文件发送线程（与客户端套接字一一对应）
};

#endif // FILETRANSFERLOGIC_H
