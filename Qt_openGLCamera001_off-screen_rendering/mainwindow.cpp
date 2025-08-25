#include "mainwindow.h"
#include <QVBoxLayout>
#include <QWidget>
#include <QCameraDevice>
#include <QMediaDevices>
#include <QDebug>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Qt 6 Camera FBO Renderer");
    setMinimumSize(800, 600);

    // 创建主布局
    QWidget *centralWidget = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(centralWidget);
    setCentralWidget(centralWidget);

    // 创建并添加渲染部件
    m_renderer = new FBORenderer(this);
    layout->addWidget(m_renderer);

    // 初始化摄像头
    if (!initCamera()) {
        qCritical() << "Failed to initialize camera";
        close();
    }


    // 在MainWindow构造函数中添加
    QHBoxLayout *filterLayout = new QHBoxLayout();
    QPushButton *grayBtn = new QPushButton("灰度");
    QPushButton *invertBtn = new QPushButton("反色");
    QPushButton *sepiaBtn = new QPushButton("复古");
    filterLayout->addWidget(grayBtn);
    filterLayout->addWidget(invertBtn);
    filterLayout->addWidget(sepiaBtn);
    layout->addLayout(filterLayout);

    // 连接信号槽
    connect(grayBtn, &QPushButton::clicked, [this]() { m_renderer->setFilter(FBORenderer::GRAYSCALE); });
    connect(invertBtn, &QPushButton::clicked, [this]() { m_renderer->setFilter(FBORenderer::INVERT); });
    connect(sepiaBtn, &QPushButton::clicked, [this]() { m_renderer->setFilter(FBORenderer::SEPIA); });
}

MainWindow::~MainWindow()
{
    if (m_camera) {
        m_camera->stop();
        delete m_camera;
    }
    delete m_captureSession;
}

void MainWindow::onVideoFrameChanged(const QVideoFrame &frame)
{
    // // 将视频帧转换为QImage并传递给渲染器
    // QVideoFrame f = frame;
    // if (f.map(QVideoFrame::ReadOnly)) {
    //     // bitsForPlane
    //     QImage image(f.bits(0), f.width(), f.height(), QVideoFrame::imageFormatFromPixelFormat(f.pixelFormat()));
    //     m_renderer->setCameraImage(image);
    //     f.unmap();
    // }

    if (!frame.isValid())
        return;

    QVideoFrame f = frame;
    if (f.map(QVideoFrame::ReadOnly)) {
        QImage image = f.toImage();
        if (!image.isNull()) {
            m_renderer->setCameraImage(image);
        }
        f.unmap();
    }
}

bool MainWindow::initCamera()
{
    // 获取默认摄像头
    const QList<QCameraDevice> cameras = QMediaDevices::videoInputs();
    if (cameras.isEmpty()) {
        qCritical() << "No cameras available";
        return false;
    }

    // 创建捕获会话
    m_captureSession = new QMediaCaptureSession(this);

    // 创建摄像头对象
    m_camera = new QCamera(cameras.first());
    m_captureSession->setCamera(m_camera);

    // 创建视频接收器
    QVideoSink *videoSink = new QVideoSink(this);
    m_captureSession->setVideoSink(videoSink);

    // 连接视频帧更新信号
    connect(videoSink, &QVideoSink::videoFrameChanged,
            this, &MainWindow::onVideoFrameChanged);

    // 启动摄像头
    m_camera->start();
    return true;
}
