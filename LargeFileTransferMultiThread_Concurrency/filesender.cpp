#include "filesender.h"
#include <QTcpSocket>
#include <QFile>
#include <QFileInfo>
#include <QDebug>
#include <QtEndian>
#include <QEventLoop>

FileSender::FileSender(int clientIndex, const QString &filePath, QObject *parent)
    : QThread(parent), m_clientIndex(clientIndex), m_filePath(filePath)
{
    // 线程退出时自动释放资源
    setTerminationEnabled(true);
}

FileSender::~FileSender()
{
    // 析构时停止线程，避免内存泄漏
    stop();
    wait(); // 等待线程完全退出
}

// 线程核心逻辑：读取文件并请求主线程发送
void FileSender::run()
{
    // 第一步：向主线程请求获取对应的套接字
    emit requestSocket(m_clientIndex);

    // 等待主线程传递套接字（最多等5秒，超时则失败）
    int waitCount = 0;
    while (!m_socket && !m_stopRequested && waitCount < 50) {
        msleep(100);  // 每100ms检查一次，避免CPU空转
        waitCount++;
    }

    // 检查套接字是否获取成功
    if (!m_socket || m_stopRequested) {
        emit transferFailed(m_clientIndex, m_stopRequested ? "传输已取消" : "获取套接字失败");
        return;
    }

    // 第二步：打开文件（子线程中仅操作文件，不操作套接字）
    QFile file(m_filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        emit transferFailed(m_clientIndex, "无法打开文件: " + file.errorString());
        return;
    }

    // 获取文件元信息（文件名、文件大小）
    QFileInfo fileInfo(m_filePath);
    QString fileName = fileInfo.fileName();
    m_totalBytes = file.size();
    m_bytesSent = 0;

    // 第三步：构建文件信息包（格式：文件名长度 + 文件名 + 文件大小）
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
    qint64 netFileSize = qToBigEndian<quint64>(m_totalBytes);
    fileInfoData.append(reinterpret_cast<const char*>(&netFileSize), sizeof(qint64));
    // 第四步：请求主线程发送文件信息包
    QList<QByteArray> initialBatch;
    initialBatch.append(fileInfoData);
    emit sendBatchesToSocket(m_socket, initialBatch);

    // 等待文件信息发送完成（避免直接发送文件内容导致顺序混乱）
    QEventLoop loop;
    connect(this, &FileSender::batchesSent, &loop, &QEventLoop::quit);
    loop.exec();

    // 检查是否被取消
    if (m_stopRequested) {
        file.close();
        emit transferFailed(m_clientIndex, "传输已取消");
        return;
    }

    // 批量读取并发送文件内容（核心优化）
    while (!m_stopRequested && m_bytesSent < m_totalBytes) {
        QList<QByteArray> batches;
        qint64 totalRead = 0;

        // 一次读取多块数据（最多16块，共1MB）
        for (int i = 0; i < m_maxBatchesPerSend; ++i) {
            if (m_bytesSent + totalRead >= m_totalBytes) break;

            QByteArray batch = file.read(m_batchSize);
            if (batch.isEmpty()) break;

            batches.append(batch);
            totalRead += batch.size();
        }

        if (batches.isEmpty()) break;

        // 发送批量数据
        emit sendBatchesToSocket(m_socket, batches);

        // 等待当前批次发送完成（避免发送速度超过网络承载）
        loop.exec();

        if (m_stopRequested) break;
    }

    // 第六步：清理资源并通知结果
    file.close();
    if (m_stopRequested) {
        emit transferFailed(m_clientIndex, "传输已取消");
    } else if (m_bytesSent >= m_totalBytes) {
        emit transferCompleted(m_clientIndex);
    } else {
        emit transferFailed(m_clientIndex, "文件读取错误或发送中断");
    }
}

// 停止线程（设置标志，不直接终止）
void FileSender::stop()
{
    m_stopRequested = true;
}

// 接收主线程传递的套接字（主线程调用，线程安全）
void FileSender::setSocket(QTcpSocket *socket)
{
    m_socket = socket;
}

void FileSender::onBatchesSent(qint64 bytes)
{
    if (bytes > 0) {
        m_bytesSent += bytes;
        emit transferProgress(m_clientIndex, m_bytesSent, m_totalBytes);
    }
    // 触发信号，通知事件循环可以退出了
    emit batchesSent();
}

// 接收主线程的发送结果（主线程调用，更新进度）
void FileSender::onDataSent(qint64 bytes)
{
    if (bytes > 0) {
        m_bytesSent += bytes;
        emit transferProgress(m_clientIndex, m_bytesSent, m_totalBytes);
    }
}
