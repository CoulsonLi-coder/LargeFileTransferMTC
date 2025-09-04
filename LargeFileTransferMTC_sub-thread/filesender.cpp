#include "filesender.h"
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QtEndian>
#include <QEventLoop>

FileSender::FileSender(int clientIndex, const QString &filePath, QTcpSocket *socket, QObject *parent)
    : QThread(parent),
    m_clientIndex(clientIndex),
    m_filePath(filePath),
    m_socket(socket),
    m_stopRequested(false),
    m_batchSize(65536),      // 64KB/块
    m_maxBatches(16)         // 每次批量发送16块（1MB）
{
    setTerminationEnabled(true);
    // 确保套接字信号在当前线程处理
    if (m_socket) {
        m_socket->setParent(nullptr);
        m_socket->moveToThread(this);
    }
}

FileSender::~FileSender()
{
    stop();
    wait();
    // 套接字归还给主线程销毁
    if (m_socket) {
        m_socket->moveToThread(parent()->thread());
        m_socket->setParent(parent());
    }
}

bool FileSender::isStopRequested() const
{
    QMutexLocker locker(&m_mutex);
    return m_stopRequested;
}

void FileSender::setStopRequested(bool value)
{
    QMutexLocker locker(&m_mutex);
    m_stopRequested = value;
}

void FileSender::stop()
{
    setStopRequested(true);
    // 中断可能的阻塞操作
    if (m_socket) {
        QMetaObject::invokeMethod(m_socket, &QTcpSocket::abort, Qt::QueuedConnection);
    }
}

void FileSender::run()
{
    // 检查套接字状态
    if (!m_socket || m_socket->state() != QAbstractSocket::ConnectedState) {
        emit transferFailed(m_clientIndex, "无效的套接字连接");
        return;
    }

    // 连接套接字错误信号
    connect(m_socket, &QTcpSocket::errorOccurred,
            this, &FileSender::socketErrorOccurred, Qt::DirectConnection);

    // 打开文件
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit transferFailed(m_clientIndex, "无法打开文件: " + file.errorString());
        return;
    }

    QFileInfo fileInfo(file);
    QString fileName = fileInfo.fileName();
    m_totalBytes = file.size();


    // 发送文件信息头部（网络字节序）
    QByteArray header;
    // 文件名长度（4字节）
    qint32 nameLen = qToBigEndian(static_cast<qint32>(fileName.toUtf8().size()));
    header.append(reinterpret_cast<const char*>(&nameLen), sizeof(qint32));
    // 文件名
    header.append(fileName.toUtf8());
    // 文件大小（8字节）
    qint64 fileSize = qToBigEndian(m_totalBytes);
    header.append(reinterpret_cast<const char*>(&fileSize), sizeof(qint64));

    // 发送头部信息
    qint64 sent = m_socket->write(header);
    if (sent != header.size()) {
        emit transferFailed(m_clientIndex, "发送文件头部失败");
        file.close();
        return;
    }

    // 等待头部发送完成
    if (!m_socket->waitForBytesWritten(3000) || isStopRequested()) {
        emit transferFailed(m_clientIndex, "发送头部超时或被取消");
        file.close();
        return;
    }

    // 等待文件信息发送完成（避免直接发送文件内容导致顺序混乱）
    // QEventLoop loop;
    // connect(this, &FileSender::batchesSent, &loop, &QEventLoop::quit);
    // loop.exec();

    // 配置分块参数
    // qint64 totalSize = file.size();
    // int totalBlocks = (totalSize + m_blockSize - 1) / m_blockSize;
    qint64 currentBlock = 0;             // 文件当前块数
    int refreshProgressBar = 0;

    // 批量发送文件内容
    while (!isStopRequested() && m_bytesSent < m_totalBytes) {
        // 读取当前块数据
        QByteArray blockData = file.read(m_blockSize);
        QByteArray packet;

        qint32 netCurrentBlock = qToBigEndian(static_cast<qint32>(currentBlock));
        packet.append(reinterpret_cast<const char*>(&netCurrentBlock), sizeof(qint32));
        qint32 netCurrentBlockSize = qToBigEndian(static_cast<qint32>(blockData.size()));
        packet.append(reinterpret_cast<const char*>(&netCurrentBlockSize), sizeof(qint32));
        packet.append(blockData);

        // qint32 netCurrentBlock = qToBigEndian<qint32>(currentBlock);
        // packet.append(reinterpret_cast<const char*>(&netCurrentBlock), sizeof(qint32));
        // qint32 netCurrentBlockSize = qToBigEndian<qint32>(blockData.size());
        // packet.append(reinterpret_cast<const char*>(&netCurrentBlockSize), sizeof(qint32));
        // packet.append(blockData);

        qDebug() << "currentBlock: " << currentBlock << "netCurrentBlock: " << netCurrentBlock;
        qDebug() << "blockData.size: " << blockData.size() << "netCurrentBlockSize: " << netCurrentBlockSize;
        sent = m_socket->write(packet);
        qDebug() << "sent: " << sent;
        if (!waitForAcknowledgment(currentBlock, 5000)) {
            qDebug() << "waitFor 111";
            // 超时重传当前块
            continue;
        }
        qDebug() << "waitFor 222";
        currentBlock++;

        // 更新进度

        refreshProgressBar ++;
        m_bytesSent += sent;
        if(10 <= refreshProgressBar || m_bytesSent == m_totalBytes) {
            emit transferProgress(m_clientIndex, m_bytesSent, m_totalBytes);
            refreshProgressBar = 0;
        }
        qDebug() << "";
        qDebug() << "";
        // 等待数据发送（非阻塞，允许响应停止请求）
        m_socket->waitForBytesWritten(100);
        // loop.exec();
    }

    // 清理资源
    file.close();

    // 发送结果
    if (isStopRequested()) {
        emit transferFailed(m_clientIndex, "传输已取消");
    } else if (m_bytesSent >= m_totalBytes) {
        emit transferCompleted(m_clientIndex);
    } else {
        emit transferFailed(m_clientIndex, "传输不完整: " + QString::number(m_bytesSent) + "/" + QString::number(m_totalBytes));
    }
}

bool FileSender::waitForAcknowledgment(int expectedBlock, int timeout) {
    QElapsedTimer timer;
    timer.start();

    while (timer.elapsed() < timeout) {
        if (m_socket->waitForReadyRead(100)) {
            // 读取网络字节序的int
            int networkData;
            m_socket->read((char*)&networkData, sizeof(int));
            // 转换为主机字节序
            int receivedBlock = qFromBigEndian<quint32>(networkData);
            qDebug() << "expectedBlock: " << expectedBlock;
            qDebug() << "receivedBlock: " << receivedBlock;

            if (receivedBlock == expectedBlock) {
                return true; // 收到正确的块确认
            }
        }
    }
    return false; // 超时未收到确认
}
