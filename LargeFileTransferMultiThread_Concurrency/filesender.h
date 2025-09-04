#ifndef FILESENDER_H
#define FILESENDER_H

#include <QThread>
#include <QString>
#include <QByteArray>

// 前向声明（避免循环引用）
class QTcpSocket;

class FileSender : public QThread
{
    Q_OBJECT
public:
    // 构造函数：接收客户端索引、文件路径和父对象
    FileSender(int clientIndex, const QString &filePath, QObject *parent = nullptr);
    ~FileSender() override;

    // 线程入口函数
    void run() override;
    // 停止线程（线程安全）
    void stop();

public:
    // filesender.h中添加
    void setClientIndex(int index) { m_clientIndex = index; }

signals:
    // 1. 向主线程请求发送数据（携带套接字指针和数据）
    void sendBatchesToSocket(QTcpSocket *socket, const QList<QByteArray> &batches);
    // 2. 通知主线程传输进度（客户端索引、已发字节、总字节）
    void transferProgress(int clientIndex, qint64 bytesSent, qint64 totalBytes);
    // 3. 通知主线程传输完成（客户端索引）
    void transferCompleted(int clientIndex);
    // 4. 通知主线程传输失败（客户端索引、错误信息）
    void transferFailed(int clientIndex, const QString &error);
    // 5. 向主线程请求获取对应的套接字（客户端索引）
    void requestSocket(int clientIndex);
    // 新增：批量发送完成的信号（用于通知事件循环）
    void batchesSent();

public slots:
    // 1. 接收主线程传递的套接字指针
    void setSocket(QTcpSocket *socket);
    // 2. 接收主线程的发送结果（已发送字节数）
    void onDataSent(qint64 bytes);
    void onBatchesSent(qint64 bytes);

private:
    int m_clientIndex;          // 对应的客户端索引（关联UI行）
    QString m_filePath;         // 待发送的文件路径
    QTcpSocket *m_socket = nullptr;  // 套接字指针（仅存储，不直接操作）
    QByteArray m_currentData;   // 当前待发送的数据块
    qint64 m_totalBytes = 0;    // 文件总大小（用于计算进度）
    qint64 m_bytesSent = 0;     // 已发送字节数（用于计算进度）
    bool m_stopRequested = false;   // 停止请求标志（线程安全）
    const qint64 m_batchSize = 65536;      // 单块大小改为64KB（原4KB）
    const int m_maxBatchesPerSend = 16;    // 一次发送16块（共1MB）
};

#endif // FILESENDER_H
