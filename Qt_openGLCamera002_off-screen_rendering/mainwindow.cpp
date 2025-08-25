#include "mainwindow.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QComboBox>
#include <QCameraDevice>
#include <QMediaDevices>
#include <QMessageBox>
#include <QDebug>
#include <QImage>
#include <QLabel>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
{
    setWindowTitle("Qt 6.9.1摄像头OpenGL离屏渲染");
    setMinimumSize(800, 600);
    // setMinimumSize(1920, 1080);

    // 创建主布局
    QWidget* centralWidget = new QWidget(this);
    QVBoxLayout* mainLayout = new QVBoxLayout(centralWidget);
    setCentralWidget(centralWidget);

    // 创建控制栏
    QHBoxLayout* controlLayout = new QHBoxLayout();

    QComboBox* filterCombo = new QComboBox();
    filterCombo->addItems({"原图", "灰度", "反色", "复古"});
    connect(filterCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onFilterChanged);

    controlLayout->addWidget(new QLabel("滤镜:"));
    controlLayout->addWidget(filterCombo);
    controlLayout->addStretch();

    mainLayout->addLayout(controlLayout);

    // 创建OpenGL渲染部件
    renderer_ = new GLRenderer(this);
    mainLayout->addWidget(renderer_);

    // 初始化摄像头
    if (!initCamera()) {
        QMessageBox::critical(this, "错误", "无法初始化摄像头");
        close();
    }
}

MainWindow::~MainWindow()
{
    if (camera_) {
        camera_->stop();
        delete camera_;
    }
    delete captureSession_;
}

bool MainWindow::initCamera()
{
    // 获取可用摄像头
    const QList<QCameraDevice> cameras = QMediaDevices::videoInputs();
    if (cameras.isEmpty()) {
        qCritical() << "没有可用摄像头";
        return false;
    }

    // 创建捕获会话
    captureSession_ = new QMediaCaptureSession(this);

    // 创建摄像头对象
    camera_ = new QCamera(cameras.first());
    captureSession_->setCamera(camera_);

    // 创建视频接收器
    QVideoSink* videoSink = new QVideoSink(this);
    captureSession_->setVideoSink(videoSink);

    // 连接视频帧信号
    connect(videoSink, &QVideoSink::videoFrameChanged,
            this, &MainWindow::onVideoFrameReceived);

    // 启动摄像头
    camera_->start();
    return true;
}

void MainWindow::onVideoFrameReceived(const QVideoFrame& frame)
{
    // 转换视频帧为QImage并传递给渲染器
    QImage image = convertVideoFrameToImage(frame);
    // QVideoFrame f = frame;
    // QImage image = f.toImage();
    if (!image.isNull()) {
        renderer_->setImage(image);
    }
}

QImage MainWindow::convertVideoFrameToImage(const QVideoFrame& frame)
{
    QVideoFrame videoFrame = frame;

    // 映射视频帧到内存
    if (!videoFrame.map(QVideoFrame::ReadOnly)) {
        qWarning() << "无法映射视频帧";
        return QImage();
    }

    QImage image;
    QSize frameSize = videoFrame.size();
    int width = frameSize.width();
    int height = frameSize.height();
    int bytesPerLine = videoFrame.bytesPerLine(0);
    const uchar* data = videoFrame.bits(0);

    // 获取像素格式
    QVideoFrameFormat::PixelFormat pixelFormat = videoFrame.pixelFormat();
    //qDebug() << "pixelFormat: " << pixelFormat;

    /*// 处理不同格式
    if (pixelFormat == QVideoFrameFormat::Format_RGB32 ||
        pixelFormat == QVideoFrame::Format_ARGB32 ||
        pixelFormat == QVideoFrame::Format_ARGB32_Premultiplied) {
        QImage::Format imgFormat = QImage::Format_ARGB32;
        if (pixelFormat == QVideoFrame::Format_RGB32) {
            imgFormat = QImage::Format_RGB32;
        }
        image = QImage(data, width, height, bytesPerLine, imgFormat);
        if (pixelFormat == QVideoFrame::Format_RGB32) {
            image = image.rgbSwapped();
        }
    }
    // 处理YUV420格式
    else*/ if (pixelFormat == QVideoFrameFormat::PixelFormat::Format_YUV420P ||
             pixelFormat == QVideoFrameFormat::PixelFormat::Format_NV12) {
        image = QImage(width, height, QImage::Format_RGB32);

        const uchar* yData = data;
        const uchar* uData = data + width * height;
        const uchar* vData = (pixelFormat == QVideoFrameFormat::PixelFormat::Format_YUV420P) ?
                                 uData + (width * height) / 4 : nullptr;
        const uchar* uvData = (pixelFormat == QVideoFrameFormat::PixelFormat::Format_NV12) ? uData : nullptr;

        // YUV转RGB
        for (int y = 0; y < height; ++y) {
            QRgb* scanLine = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < width; ++x) {
                uchar yVal = yData[y * width + x];
                uchar uVal, vVal;

                if (pixelFormat == QVideoFrameFormat::PixelFormat::Format_NV12) {
                    int uvIndex = (y / 2) * (width / 2) * 2 + (x / 2) * 2;
                    uVal = uvData[uvIndex];
                    vVal = uvData[uvIndex + 1];
                } else {
                    uVal = uData[(y / 2) * (width / 2) + (x / 2)];
                    vVal = vData[(y / 2) * (width / 2) + (x / 2)];
                }

                // YUV转RGB公式
                int r = qBound(0, static_cast<int>(yVal + 1.402 * (vVal - 128)), 255);
                int g = qBound(0, static_cast<int>(yVal - 0.344 * (uVal - 128) - 0.714 * (vVal - 128)), 255);
                int b = qBound(0, static_cast<int>(yVal + 1.772 * (uVal - 128)), 255);

                scanLine[x] = qRgb(r, g, b);
            }
        }
    }
    // 通用格式处理
    else {
        image = QImage(data, width, height, bytesPerLine, QImage::Format_RGB32);
    }

    // 解除映射
    videoFrame.unmap();

    // 转换为OpenGL兼容格式
    return image.convertToFormat(QImage::Format_RGB888);
}

void MainWindow::onFilterChanged(int index)
{
    if (renderer_) {
        renderer_->setFilter(static_cast<GLRenderer::FilterType>(index));
    }
}
