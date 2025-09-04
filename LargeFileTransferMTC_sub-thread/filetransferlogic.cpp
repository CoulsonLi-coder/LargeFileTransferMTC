#include "filetransferlogic.h"
#include <QDebug>
#include <QHostAddress>
#include <QNetworkInterface>

FileTransferLogic::FileTransferLogic(QObject *parent) : QObject(parent)
{
    // 初始化TCP服务器（被动接受连接）
    m_tcpServer = new QTcpServer(this);

    // 监听所有地址的指定端口
    if (!m_tcpServer->listen(QHostAddress::Any, m_serverPort)) {
        qWarning() << "服务端启动失败: " << m_tcpServer->errorString();
    } else {
        connect(m_tcpServer, &QTcpServer::newConnection, this, &FileTransferLogic::onNewConnection);
        qDebug() << "服务端启动成功，监听端口: " << m_serverPort;
        qDebug() << "等待客户端连接...";
    }

    // 第一步：初始化UDP广播（用于客户端自动发现服务端）
    udpSocket = new QUdpSocket(this);

    // 第三步：初始化UDP广播定时器（每5秒广播一次服务端IP）
    broadcastTimer = new QTimer(this);
    connect(broadcastTimer, &QTimer::timeout, this, &FileTransferLogic::broadcastUdp);
    broadcastTimer->start(5000);
}

FileTransferLogic::~FileTransferLogic()
{
    // 停止所有发送线程
    foreach (FileSender *sender, m_fileSenders) {
        if (sender) {
            sender->stop();
            sender->wait();
            delete sender;
        }
    }

    // 断开所有客户端连接
    foreach (QTcpSocket *socket, m_clientSockets) {
        if (socket) {
            socket->disconnectFromHost();
            socket->deleteLater();
        }
    }

    delete m_tcpServer;
}

// 处理新客户端连接（被动接受，服务端核心逻辑）
void FileTransferLogic::onNewConnection()
{
    while (m_tcpServer->hasPendingConnections()) {
        QTcpSocket *clientSocket = m_tcpServer->nextPendingConnection();
        if (!clientSocket) continue;
        int bufferSize = 4 * 1024 * 1024;  // 4MB
        clientSocket->setSocketOption(QAbstractSocket::SendBufferSizeSocketOption, bufferSize);
        qDebug() << "新客户端连接: " << clientSocket->peerAddress().toString()
                 << ":" << clientSocket->peerPort();

        // 连接客户端信号
        connect(clientSocket, &QTcpSocket::disconnected, this, &FileTransferLogic::onDisconnected);
        // connect(clientSocket, &QTcpSocket::errorOccurred, this, &FileTransferLogic::onSocketError);

        // 添加到客户端列表
        m_clientSockets.append(clientSocket);
        m_fileSenders.append(nullptr); // 预留发送线程位置

        // 通知UI有新客户端连接
        emit newClientConnected();
    }
}

// 客户端断开连接处理
void FileTransferLogic::onDisconnected()
{
    QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
    if (!socket) return;

    int index = m_clientSockets.indexOf(socket);
    if (index == -1) return;

    qDebug() << "客户端断开连接: " << socket->peerAddress().toString();

    // 停止对应的发送线程
    if (index < m_fileSenders.count() && m_fileSenders[index]) {
        m_fileSenders[index]->stop();
        m_fileSenders[index]->wait();
        delete m_fileSenders[index];
        m_fileSenders.removeAt(index);
    }

    // 移除套接字
    m_clientSockets.removeAt(index);
    socket->deleteLater();

    // 通知UI
    emit clientDisconnected(index);
}

// 处理套接字错误
// void FileTransferLogic::onSocketError(QAbstractSocket::SocketError error)
// {
//     QTcpSocket *socket = qobject_cast<QTcpSocket*>(sender());
//     if (!socket) return;

//     int index = m_clientSockets.indexOf(socket);
//     if (index != -1) {
//         emit transferFailed(index, "套接字错误: " + socket->errorString());
//     }
// }

// 发送文件到指定客户端
void FileTransferLogic::sendFile(int clientIndex, const QString &filePath)
{
    // 检查索引有效性
    if (clientIndex < 0 || clientIndex >= m_clientSockets.count()) {
        emit transferFailed(clientIndex, "无效的客户端索引");
        return;
    }

    QTcpSocket *socket = m_clientSockets[clientIndex];
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) {
        emit transferFailed(clientIndex, "客户端连接已断开");
        return;
    }

    // 停止已有发送线程
    if (clientIndex < m_fileSenders.count() && m_fileSenders[clientIndex]) {
        m_fileSenders[clientIndex]->stop();
        m_fileSenders[clientIndex]->wait();
        delete m_fileSenders[clientIndex];
        m_fileSenders[clientIndex] = nullptr;
    }

    // 创建新的发送线程（传入已连接的套接字）
    FileSender *sender = new FileSender(clientIndex, filePath, socket, this);
    m_fileSenders[clientIndex] = sender;

    // 连接线程信号
    connect(sender, &FileSender::transferProgress, this, &FileTransferLogic::transferProgress);
    connect(sender, &FileSender::transferCompleted, this, &FileTransferLogic::transferCompleted);
    connect(sender, &FileSender::transferFailed, this, &FileTransferLogic::transferFailed);
    // connect(sender, &FileSender::socketErrorOccurred, this, &FileTransferLogic::onSocketError);

    // 启动线程
    sender->start();
}

// 移除指定客户端
void FileTransferLogic::removeClient(int clientIndex)
{
    if (clientIndex < 0 || clientIndex >= m_clientSockets.count())
        return;

    // 停止发送线程
    if (clientIndex < m_fileSenders.count() && m_fileSenders[clientIndex]) {
        m_fileSenders[clientIndex]->stop();
        if (!m_fileSenders[clientIndex]->wait(3000)) {
            m_fileSenders[clientIndex]->terminate();
        }
        delete m_fileSenders[clientIndex];
        m_fileSenders.removeAt(clientIndex);
    }

    // 断开客户端连接
    QTcpSocket *socket = m_clientSockets[clientIndex];
    m_clientSockets.removeAt(clientIndex);
    if (socket) {
        socket->disconnectFromHost();
        socket->deleteLater();
    }

    // 调整剩余客户端的索引
    for (int i = clientIndex; i < m_fileSenders.count(); ++i) {
        if (m_fileSenders[i]) {
            // 需要在FileSender中添加setClientIndex方法
            m_fileSenders[i]->setClientIndex(i);
        }
    }

    // 通知UI
    emit clientDisconnected(clientIndex);
}

// UDP广播：发送服务端IP和端口（格式：LargeFileTransferServer:IP:45329）
void FileTransferLogic::broadcastUdp()
{
    // 获取本机IPv4地址（排除localhost）
    QString ipAddress;
    QList<QHostAddress> ipAddressesList = QNetworkInterface::allAddresses();
    for (int i = 0; i < ipAddressesList.size(); ++i) {
        if (ipAddressesList[i] != QHostAddress::LocalHost &&
            ipAddressesList[i].toIPv4Address()) { // 仅保留IPv4地址
            ipAddress = ipAddressesList[i].toString();
            break;
        }
    }

    // 若未找到有效IP，使用localhost
    if (ipAddress.isEmpty()) {
        ipAddress = QHostAddress(QHostAddress::LocalHost).toString();
    }

    // 构建广播数据（服务端标识 + IP + 端口）
    QByteArray datagram = QString("LargeFileTransferServer:%1:45329").arg(ipAddress).toUtf8();
    // 发送广播（目标端口43547，与客户端监听端口一致）
    udpSocket->writeDatagram(datagram, QHostAddress::Broadcast, 43547);
}
