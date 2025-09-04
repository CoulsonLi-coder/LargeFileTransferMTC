#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QList>
#include <QPair>
#include <QTextBrowser>
#include <QPushButton>
#include <QCheckBox>
#include "filetransferlogic.h"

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
    // 新客户端连接
    void onNewClientConnected();
    // 传输进度更新
    void onTransferProgress(int clientIndex, qint64 bytesSent, qint64 totalBytes);
    // 传输完成
    void onTransferCompleted(int clientIndex);
    // 传输失败
    void onTransferFailed(int clientIndex, const QString &error);
    // 客户端断开连接
    void onClientDisconnected(int clientIndex);
    // 删除选中的客户端
    void onDeleteClicked();
    // 全选/取消全选
    void onSelectAllClicked();

private:
    Ui::MainWindow *ui;
    QWidget *centralWidget;
    QVBoxLayout *mainLayout;      // 主布局
    QHBoxLayout *buttonLayout;    // 底部按钮布局
    FileTransferLogic *transferLogic;  // 传输逻辑

    // 存储UI控件引用
    QList<QPair<QTextBrowser*, QPushButton*>> fileBrowsersAndSendButtons;
    QList<QCheckBox*> checkBoxes;

    // 添加新的客户端行
    void addClientRow();
};
#endif // MAINWINDOW_H
