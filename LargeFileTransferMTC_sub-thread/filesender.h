#ifndef FILESENDER_H
#define FILESENDER_H

#include <QThread>
#include <QString>
#include <QTcpSocket>
#include <QMutex>

// 负责在子线程中发送文件的类
class FileSender : public QThread
{
    Q_OBJECT
public:
    // 构造函数：接收已连接的套接字（由主线程传递）
    FileSender(int clientIndex, const QString &filePath, QTcpSocket *socket, QObject *parent = nullptr);
    ~FileSender() override;

    void run() override;  // 线程入口
    void stop();          // 停止传输
    void setClientIndex(int index){m_clientIndex = index;}
    bool waitForAcknowledgment(int expectedBlock, int timeout);

signals:
    void transferProgress(int clientIndex, qint64 bytesSent, qint64 totalBytes);
    void transferCompleted(int clientIndex);
    void transferFailed(int clientIndex, const QString &error);
    void socketErrorOccurred(QAbstractSocket::SocketError error);
    void batchesSent();

private:
    int m_clientIndex;                      // 客户端索引
    QString m_filePath;                     // 文件路径
    QTcpSocket *m_socket;                   // 已连接的套接字（归主线程所有）
    mutable QMutex m_mutex;                 // 线程安全锁
    qint64 m_totalBytes = 0;                // 文件总大小（用于计算进度）
    qint64 m_bytesSent = 0;                 // 已发送字节数（用于计算进度）
    const qint64 m_blockSize = 1024 * 1024; // 1MB/块
    qint64 m_totalBlocks = 0;               // 文件总块数
    bool m_stopRequested;                   // 停止标志
    const qint64 m_batchSize;               // 单次发送块大小
    const int m_maxBatches;                 // 最大批量发送数

    // 线程安全的标志操作
    bool isStopRequested() const;
    void setStopRequested(bool value);
};

#endif // FILESENDER_H
