#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QCamera>
#include <QMediaCaptureSession>
#include <QVideoSink>
#include <QTimer>
#include "fbo_renderer.h"
#include <QPushButton>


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
    void onVideoFrameChanged(const QVideoFrame &frame);

private:
    bool initCamera();

    QMediaCaptureSession *m_captureSession = nullptr;
    QCamera *m_camera = nullptr;
    FBORenderer *m_renderer = nullptr;
};

#endif // MAINWINDOW_H
