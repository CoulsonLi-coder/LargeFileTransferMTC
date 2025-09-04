#include "filetransferlogic.h"
#include <QHostAddress>
#include <QNetworkInterface>
#include <QFileInfo>
#include <QDebug>

FileTransferLogic::FileTransferLogic(QObject *parent) : QObject(parent)
{
    // 第一步：初始化UDP广播（用于客户端自动发现服务端）
    udpSocket = new QUdpSocket(this);

    // 第二步：初始化TCP服务器（监听6666端口，用于文件传输）
    tcpServer = new QTcpServer(this);
    if (!tcpServer->listen(QHostAddress::Any, 45329)) {
        qWarning() << "无法启动TCP服务器:" << tcpServer->errorString();
    } else {
        // 连接“新连接”信号到处理槽函数
        connect(tcpServer, &QTcpServer::newConnection, this, &FileTransferLogic::onNewTcpConnection);
    }

    // 第三步：初始化UDP广播定时器（每5秒广播一次服务端IP）
    broadcastTimer = new QTimer(this);
    connect(broadcastTimer, &QTimer::timeout, this, &FileTransferLogic::broadcastUdp);
    broadcastTimer->start(5000);
}

FileTransferLogic::~FileTransferLogic()
{
    // 第一步：停止所有文件发送线程（避免线程泄漏）
    foreach (FileSender *sender, fileSenders) {
        if (sender) {
            sender->stop();
            sender->wait(); // 等待线程完全退出
            delete sender;
        }
    }

    // 第二步：关闭所有客户端连接（避免套接字泄漏）
    foreach (QTcpSocket *socket, clientSockets) {
        if (socket) {
            socket->disconnectFromHost();
            socket->deleteLater(); // 延迟删除，确保数据发送完成
        }
    }

    // 第三步：释放其他资源
    delete udpSocket;
    delete tcpServer;
    delete broadcastTimer;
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

// TCP服务器：处理新的客户端连接
void FileTransferLogic::onNewTcpConnection()
{
    // 获取新连接的套接字
    QTcpSocket *clientSocket = tcpServer->nextPendingConnection();
    if (clientSocket) {
        // 连接套接字的信号（读取数据、断开连接）
        connect(clientSocket, &QTcpSocket::readyRead, this, &FileTransferLogic::readClientData);
        connect(clientSocket, &QTcpSocket::disconnected, this, &FileTransferLogic::onClientDisconnected);

        // 将套接字加入列表，通知UI添加一行控件
        clientSockets.append(clientSocket);
        emit newClientConnected();
    }
}

// TCP客户端：读取客户端数据（预留扩展，如客户端确认消息）
void FileTransferLogic::readClientData()
{
    QTcpSocket *clientSocket = qobject_cast<QTcpSocket*>(sender());
    if (!clientSocket) return;

    // 读取客户端发送的所有数据（此处可扩展为“接收客户端确认”等逻辑）
    QByteArray data = clientSocket->readAll();
    qDebug() << "收到客户端" << clientSocket->peerAddress().toString() << "的数据:" << data;
}

// TCP客户端：处理客户端断开连接（清理资源）
void FileTransferLogic::onClientDisconnected()
{
    QTcpSocket *clientSocket = qobject_cast<QTcpSocket*>(sender());
    if (clientSocket) {
        // 找到断开连接的客户端索引
        int index = clientSockets.indexOf(clientSocket);
        if (index != -1) {
            // 停止对应的文件发送线程
            if (index < fileSenders.count() && fileSenders[index]) {
                fileSenders[index]->stop();
                fileSenders[index]->wait();
                delete fileSenders[index];
                fileSenders.removeAt(index);
            }

            // 从列表中移除套接字
            clientSockets.removeAt(index);
        }

        // 延迟删除套接字（确保资源释放）
        clientSocket->deleteLater();
    }
}

// 对外接口：向指定客户端发送文件
void FileTransferLogic::sendFile(int clientIndex, const QString &filePath)
{
    // 检查客户端索引是否有效
    if (clientIndex < 0 || clientIndex >= clientSockets.count()) {
        emit transferFailed(clientIndex, "无效的客户端索引");
        return;
    }

    // 检查客户端连接状态
    QTcpSocket *clientSocket = clientSockets[clientIndex];
    if (!clientSocket || clientSocket->state() != QAbstractSocket::ConnectedState) {
        emit transferFailed(clientIndex, "客户端连接已断开");
        return;
    }

    // 若该客户端已有发送线程，先停止并释放（避免重复发送）
    if (clientIndex < fileSenders.count() && fileSenders[clientIndex]) {
        fileSenders[clientIndex]->stop();
        fileSenders[clientIndex]->wait();
        delete fileSenders[clientIndex];
        fileSenders[clientIndex] = nullptr;
    }

    // 确保fileSenders列表长度足够（与clientSockets对应）
    while (fileSenders.count() <= clientIndex) {
        fileSenders.append(nullptr);
    }

    // 创建新的文件发送线程，连接信号与槽
    FileSender *sender = new FileSender(clientIndex, filePath, this);
    fileSenders[clientIndex] = sender;

    // 连接子线程的信号到主线程的处理槽函数
    connect(sender, &FileSender::requestSocket, this, &FileTransferLogic::onSocketRequested);
    // 连接批量发送信号
    connect(sender, &FileSender::sendBatchesToSocket, this, &FileTransferLogic::onSendBatchesRequested);
    // 连接子线程的结果信号到对外信号（转发给UI）
    connect(sender, &FileSender::transferCompleted, this, &FileTransferLogic::transferCompleted);
    connect(sender, &FileSender::transferProgress, this, &FileTransferLogic::transferProgress);
    connect(sender, &FileSender::transferFailed, this, &FileTransferLogic::transferFailed);

    // 启动线程（开始读取文件并请求发送）
    sender->start();
}

// 对外接口：移除指定客户端（UI删除行时调用）
void FileTransferLogic::removeClient(int clientIndex)
{
    qDebug() << "clientIndex: " << clientIndex;
    qDebug() << "clientSockets.size: " << clientSockets.size();
    for (int var = 0; var < clientSockets.size(); ++var) {
        qDebug() << clientSockets[var];
    }

    if (clientIndex >= 0 && clientIndex < clientSockets.count()) {
        // 停止并释放发送线程
        if (clientIndex < fileSenders.count() && fileSenders[clientIndex]) {
            fileSenders[clientIndex]->stop();
            fileSenders[clientIndex]->wait();
            delete fileSenders[clientIndex];
            fileSenders.removeAt(clientIndex);
        }
        qDebug() << "removeClient 111";
        // 断开客户端连接
        QTcpSocket *clientSocket = clientSockets[clientIndex];

        qDebug() << "removeClient 222";
        clientSockets.removeAt(clientIndex);
        if (clientSocket) {
            clientSocket->disconnectFromHost();
            clientSocket->deleteLater();
        }

qDebug() << "removeClient 333";
        // 关键：删除后需要重新同步所有发送线程的客户端索引
        for (int i = clientIndex; i < fileSenders.count(); ++i) {
            // 这里需要FileSender类增加setClientIndex方法
            if (fileSenders[i]) {
                fileSenders[i]->setClientIndex(i);
            }
        }
    }
}

// 处理子线程的套接字请求（主线程执行，传递套接字指针）
void FileTransferLogic::onSocketRequested(int clientIndex)
{
    if (clientIndex >= 0 && clientIndex < clientSockets.count() && clientIndex < fileSenders.count()) {
        // 向子线程传递套接字指针（所有权仍在主线程）
        fileSenders[clientIndex]->setSocket(clientSockets[clientIndex]);
    }
}

void FileTransferLogic::onSendBatchesRequested(QTcpSocket *socket, const QList<QByteArray> &batches)
{
    if (!socket || socket->state() != QAbstractSocket::ConnectedState) {
        FileSender *sender = qobject_cast<FileSender*>(QObject::sender());
        if (sender) sender->onBatchesSent(-1);
        return;
    }

    // 合并批量数据并一次性发送（减少write调用次数）
    qint64 totalBytes = 0;
    QByteArray allData;
    foreach (const QByteArray &batch, batches) {
        allData.append(batch);
        totalBytes += batch.size();
    }

    // 单次write发送所有批量数据
    qint64 bytesSent = socket->write(allData);

    // 通知子线程发送结果
    FileSender *sender = qobject_cast<FileSender*>(QObject::sender());
    if (sender) {
        sender->onBatchesSent(bytesSent);
    }
}
