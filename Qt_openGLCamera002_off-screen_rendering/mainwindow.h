#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QMediaCaptureSession>
#include <QCamera>
#include <QVideoSink>
#include "glrenderer.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

private slots:
    void onVideoFrameReceived(const QVideoFrame& frame);
    void onFilterChanged(int index);

private:
    bool initCamera();
    QImage convertVideoFrameToImage(const QVideoFrame& frame);

    QMediaCaptureSession* captureSession_ = nullptr;
    QCamera* camera_ = nullptr;
    GLRenderer* renderer_ = nullptr;
};
#endif // MAINWINDOW_H
