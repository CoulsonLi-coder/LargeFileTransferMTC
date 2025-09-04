#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QWidget>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QTextBrowser>
#include <QPushButton>
#include <QCheckBox>
#include <QFileDialog>
#include <QList>
#include <QPair>

class FileTransferLogic;

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

    // 添加新的客户端连接行
    void addClientRow();

private slots:
    // 浏览文件按钮点击事件
    // void onBrowseClicked();
    // 发送文件按钮点击事件
    // void onSendClicked();
    // 全选/取消全选按钮点击事件
    void onSelectAllClicked();
    // 删除按钮点击事件
    void onDeleteClicked();
    // 文件传输完成
    void onTransferCompleted(int rowIndex);

    // 新增：处理传输进度
    void onTransferProgress(int rowIndex, qint64 bytesSent, qint64 totalBytes);
    // 新增：处理传输失败
    void onTransferFailed(int rowIndex, const QString &error);

private:
    Ui::MainWindow *ui;
    QWidget *centralWidget;
    QVBoxLayout *mainLayout;
    QHBoxLayout *buttonLayout;
    QPushButton *selectAllButton;
    QPushButton *deleteButton;
    bool isSelectAll;

    // 存储每行的控件
    QList<QPair<QTextBrowser*, QPushButton*>> fileBrowsersAndSendButtons;
    QList<QCheckBox*> checkBoxes;

    FileTransferLogic *transferLogic;
};
#endif // MAINWINDOW_H
