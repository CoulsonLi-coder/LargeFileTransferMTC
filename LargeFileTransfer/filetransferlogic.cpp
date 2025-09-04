#include "filetransferlogic.h"
#include <QHostAddress>
#include <QNetworkInterface>
#include <QFileInfo>
#include <QtEndian>

FileTransferLogic::FileTransferLogic(QObject *parent) : QObject(parent)
{
    // 初始化UDP广播
    udpSocket = new QUdpSocket(this);

    // 初始化TCP服务器
    tcpServer = new QTcpServer(this);
    if (!tcpServer->listen(QHostAddress::Any, 45329)) {
        qWarning() << "无法启动TCP服务器:" << tcpServer->errorString();
    } else {
        connect(tcpServer, &QTcpServer::newConnection, this, &FileTransferLogic::onNewTcpConnection);
    }

    // 设置UDP广播定时器（每5秒广播一次）
    broadcastTimer = new QTimer(this);
    connect(broadcastTimer, &QTimer::timeout, this, &FileTransferLogic::broadcastUdp);
    broadcastTimer->start(5000);

    sendingFile = nullptr;
    currentClientIndex = -1;
}

FileTransferLogic::~FileTransferLogic()
{
    delete udpSocket;
    delete tcpServer;
    delete broadcastTimer;
    if (sendingFile) {
        delete sendingFile;
    }
}

void FileTransferLogic::broadcastUdp()
{
    // 获取本机IP地址
    QString ipAddress;
    QList<QHostAddress> ipAddressesList = QNetworkInterface::allAddresses();

    for (int i = 0; i < ipAddressesList.size(); ++i) {
        if (ipAddressesList[i] != QHostAddress::LocalHost &&
            ipAddressesList[i].toIPv4Address()) {
            ipAddress = ipAddressesList[i].toString();
            break;
        }
    }

    // 如果没有找到，则使用本地主机地址
    if (ipAddress.isEmpty()) {
        ipAddress = QHostAddress(QHostAddress::LocalHost).toString();
    }

    // 发送广播消息（包含IP和端口）
    QByteArray datagram = QString("LargeFileTransferServer:%1:45329").arg(ipAddress).toUtf8();
    qDebug() << "datagram: " << datagram;
    udpSocket->writeDatagram(datagram, QHostAddress::Broadcast, 43547);
}

void FileTransferLogic::onNewTcpConnection()
{
    qDebug() << "discove new connection";
    QTcpSocket *clientSocket = tcpServer->nextPendingConnection();
    if (clientSocket) {
        connect(clientSocket, &QTcpSocket::readyRead, this, &FileTransferLogic::readClientData);
        connect(clientSocket, &QTcpSocket::disconnected, this, &FileTransferLogic::onClientDisconnected);

        clientSockets.append(clientSocket);
        emit newClientConnected();
    }
}

void FileTransferLogic::readClientData()
{
    QTcpSocket *clientSocket = qobject_cast<QTcpSocket*>(sender());
    if (!clientSocket) return;

    // 处理客户端数据（这里可以根据需要扩展）
    QByteArray data = clientSocket->readAll();
    qDebug() << "收到客户端数据:" << data;
}

void FileTransferLogic::onClientDisconnected()
{
    QTcpSocket *clientSocket = qobject_cast<QTcpSocket*>(sender());
    if (clientSocket) {
        int index = clientSockets.indexOf(clientSocket);
        if (index != -1) {
            clientSockets.removeAt(index);
            // 可以在这里添加UI更新逻辑
        }
        clientSocket->deleteLater();
    }
}

void FileTransferLogic::sendFile(int clientIndex, const QString &filePath)
{
    if (clientIndex < 0 || clientIndex >= clientSockets.count()) {
        return;
    }

    QTcpSocket *clientSocket = clientSockets[clientIndex];
    if (!clientSocket || clientSocket->state() != QAbstractSocket::ConnectedState) {
        return;
    }

    // 打开文件
    if (sendingFile) {
        delete sendingFile;
    }

    sendingFile = new QFile(filePath);
    if (!sendingFile->open(QIODevice::ReadOnly)) {
        qWarning() << "无法打开文件:" << sendingFile->errorString();
        delete sendingFile;
        sendingFile = nullptr;
        return;
    }
qDebug() << "send file 111";
    currentClientIndex = clientIndex;

    // 先发送文件名和文件大小
    QFileInfo fileInfo(filePath);
    QString fileName = fileInfo.fileName();
    qint64 fileSize = sendingFile->size();

    /*
    ntohl是处理网络字节序与主机字节序之间的转换，是跨网络通信中保证数据一致性的重要操作。
    字节序：指多字节数据（如 32 位整数、64 位整数）在内存中的存储顺序。
    小端序（Little-Endian）：低位字节存放在低地址（如 x86 架构的 PC，Windows/Linux 常用）。
    大端序（Big-Endian）：高位字节存放在低地址（网络协议规定的标准字节序，也称 “网络字节序”）
    qToBigEndian<quint32>(fileNameLen)/htonl ：本地主机字节序转换为网络字节序
    ntohl： 网络字节序转换回本地主机字节序
    网络字节序固定是大端序（Big-Endian）
    */
    // 构建文件信息包 (文件名长度 + 文件名 + 文件大小)
    QByteArray fileInfoData;
    qint32 fileNameLen = fileName.toUtf8().size();
    qint32 netFileNameLen = qToBigEndian<quint32>(fileNameLen);
    fileInfoData.append(reinterpret_cast<const char*>(&netFileNameLen), sizeof(qint32));
    fileInfoData.append(fileName.toUtf8());
    qint64 netFileSize = qToBigEndian<quint64>(fileSize);
    fileInfoData.append(reinterpret_cast<const char*>(&netFileSize), sizeof(qint64));

    // 发送文件信息
    clientSocket->write(fileInfoData);

    // 连接发送进度信号
    connect(clientSocket, &QTcpSocket::bytesWritten, this, &FileTransferLogic::onFileSendProgress);

    // 开始发送文件数据
    const qint64 chunkSize = 4096;
    QByteArray chunk = sendingFile->read(chunkSize);
    clientSocket->write(chunk);
}

void FileTransferLogic::onFileSendProgress(qint64 bytesSent)
{
    Q_UNUSED(bytesSent);

    if (!sendingFile || currentClientIndex < 0 || currentClientIndex >= clientSockets.count()) {
        return;
    }

    QTcpSocket *clientSocket = clientSockets[currentClientIndex];
    if (!clientSocket) {
        return;
    }

    // 继续发送文件数据
    const qint64 chunkSize = 4096;
    QByteArray chunk = sendingFile->read(chunkSize);

    if (chunk.isEmpty()) {
        // 文件发送完成
        sendingFile->close();
        delete sendingFile;
        sendingFile = nullptr;

        disconnect(clientSocket, &QTcpSocket::bytesWritten, this, &FileTransferLogic::onFileSendProgress);

        emit transferCompleted(currentClientIndex);
        currentClientIndex = -1;
        return;
    }

    clientSocket->write(chunk);
}

void FileTransferLogic::removeClient(int clientIndex)
{
    if (clientIndex >= 0 && clientIndex < clientSockets.count()) {
        // 停止并释放发送线程
        if (clientIndex < fileSenders.count() && fileSenders[clientIndex]) {
            fileSenders[clientIndex]->stop();
            fileSenders[clientIndex]->wait();
            delete fileSenders[clientIndex];
            fileSenders.removeAt(clientIndex);
        }

        // 断开客户端连接
        QTcpSocket *clientSocket = clientSockets[clientIndex];
        if (clientSocket) {
            clientSocket->disconnectFromHost();
            clientSocket->deleteLater();
        }
        clientSockets.removeAt(clientIndex);

        // 关键：删除后需要重新同步所有发送线程的客户端索引
        for (int i = clientIndex; i < fileSenders.count(); ++i) {
            // 这里需要FileSender类增加setClientIndex方法
            if (fileSenders[i]) {
                fileSenders[i]->setClientIndex(i);
            }
        }
    }
}
