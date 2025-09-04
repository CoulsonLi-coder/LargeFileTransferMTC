#include "mainwindow.h"
#include "ui_mainwindow.h"
#include <QFileDialog>
#include <QMessageBox>
#include <algorithm>
#include <QThread>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);
    setWindowTitle("大文件传输服务端");
    setMinimumSize(800, 500);

    // 创建中心部件和布局
    centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);
    mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setSpacing(10);

    // 创建底部按钮
    buttonLayout = new QHBoxLayout();
    QPushButton *selectAllButton = new QPushButton("全选", this);
    QPushButton *deleteButton = new QPushButton("删除选中", this);
    buttonLayout->addWidget(selectAllButton);
    buttonLayout->addWidget(deleteButton);
    mainLayout->addLayout(buttonLayout);

    // 初始化传输逻辑
    transferLogic = new FileTransferLogic(this);

    // 连接信号槽
    connect(transferLogic, &FileTransferLogic::newClientConnected,
            this, &MainWindow::onNewClientConnected);
    connect(transferLogic, &FileTransferLogic::transferProgress,
            this, &MainWindow::onTransferProgress);
    connect(transferLogic, &FileTransferLogic::transferCompleted,
            this, &MainWindow::onTransferCompleted);
    connect(transferLogic, &FileTransferLogic::transferFailed,
            this, &MainWindow::onTransferFailed);
    connect(transferLogic, &FileTransferLogic::clientDisconnected,
            this, &MainWindow::onClientDisconnected);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::onDeleteClicked);
    connect(selectAllButton, &QPushButton::clicked, this, &MainWindow::onSelectAllClicked);
}

MainWindow::~MainWindow()
{
    delete transferLogic;
    delete ui;
}

// 添加新的客户端行
void MainWindow::addClientRow()
{
    // 创建行容器
    QWidget *rowWidget = new QWidget(centralWidget);
    QHBoxLayout *rowLayout = new QHBoxLayout(rowWidget);
    rowLayout->setContentsMargins(0, 5, 0, 5);

    // 创建控件
    QTextBrowser *fileBrowser = new QTextBrowser(rowWidget);
    fileBrowser->setFixedHeight(90);
    fileBrowser->setReadOnly(true);
    fileBrowser->setPlaceholderText("未选择文件");

    QPushButton *browseButton = new QPushButton("浏览", rowWidget);
    browseButton->setFixedWidth(60);

    QPushButton *sendButton = new QPushButton("发送", rowWidget);
    sendButton->setFixedWidth(60);

    QCheckBox *checkBox = new QCheckBox(rowWidget);
    checkBox->setEnabled(false);  // 初始禁用

    // 添加到布局
    rowLayout->addWidget(fileBrowser);
    rowLayout->addWidget(browseButton);
    rowLayout->addWidget(sendButton);
    rowLayout->addWidget(checkBox);
    rowLayout->setStretchFactor(fileBrowser, 1);

    // 插入到主布局（底部按钮上方）
    mainLayout->insertWidget(mainLayout->count() - 1, rowWidget);

    // 存储控件引用
    fileBrowsersAndSendButtons.append(qMakePair(fileBrowser, sendButton));
    checkBoxes.append(checkBox);

    // 绑定浏览按钮事件
    connect(browseButton, &QPushButton::clicked, [=]() {
        QString filePath = QFileDialog::getOpenFileName(this, "选择文件");
        if (!filePath.isEmpty()) {
            fileBrowser->setText(filePath);
        }
    });

    // 绑定发送按钮事件
    connect(sendButton, &QPushButton::clicked, [=]() {
        int index = fileBrowsersAndSendButtons.indexOf(qMakePair(fileBrowser, sendButton));
        if (index != -1) {
            QString filePath = fileBrowser->toPlainText();
            if (filePath.isEmpty()) {
                QMessageBox::warning(this, "警告", "请先选择文件");
                return;
            }
            sendButton->setEnabled(false);
            transferLogic->sendFile(index, filePath);
        }
    });
}

// 新客户端连接
void MainWindow::onNewClientConnected()
{
    addClientRow();
}

// 更新传输进度
void MainWindow::onTransferProgress(int clientIndex, qint64 bytesSent, qint64 totalBytes)
{
    if (clientIndex < 0 || clientIndex >= fileBrowsersAndSendButtons.count())
        return;

    QTextBrowser *browser = fileBrowsersAndSendButtons[clientIndex].first;
    int progress = static_cast<int>((bytesSent * 100.0) / totalBytes);
    // browser->setText(QString("%1 (传输中: %2%)")
    //                      .arg(browser->toPlainText())
    //                      .arg(progress));
    browser->setText(QString("(传输中: %2%)")
                         .arg(progress));
}

// 传输完成
void MainWindow::onTransferCompleted(int clientIndex)
{
    if (clientIndex < 0 || clientIndex >= fileBrowsersAndSendButtons.count())
        return;

    QTextBrowser *browser = fileBrowsersAndSendButtons[clientIndex].first;
    QPushButton *sendButton = fileBrowsersAndSendButtons[clientIndex].second;
    QCheckBox *checkBox = checkBoxes[clientIndex];

    browser->setText(QString("(传输完成)"));
    sendButton->setEnabled(true);
    checkBox->setEnabled(true);
}

// 传输失败
void MainWindow::onTransferFailed(int clientIndex, const QString &error)
{
    if (clientIndex < 0 || clientIndex >= fileBrowsersAndSendButtons.count())
        return;

    QTextBrowser *browser = fileBrowsersAndSendButtons[clientIndex].first;
    QPushButton *sendButton = fileBrowsersAndSendButtons[clientIndex].second;

    browser->setText(QString("%1 (失败: %2)").arg(browser->toPlainText()).arg(error));
    sendButton->setEnabled(true);
}

// 客户端断开连接
void MainWindow::onClientDisconnected(int clientIndex)
{
    if (clientIndex < 0 || clientIndex >= fileBrowsersAndSendButtons.count())
        return;

    // 移除UI控件
    QWidget *rowWidget = checkBoxes[clientIndex]->parentWidget();
    if (rowWidget) {
        mainLayout->removeWidget(rowWidget);
        rowWidget->deleteLater();
    }

    // 更新数据结构
    fileBrowsersAndSendButtons.removeAt(clientIndex);
    checkBoxes.removeAt(clientIndex);
}

// 删除选中的客户端
void MainWindow::onDeleteClicked()
{
    QList<int> rowsToRemove;
    for (int i = 0; i < checkBoxes.count(); ++i) {
        if (checkBoxes[i] && checkBoxes[i]->isChecked() && checkBoxes[i]->isEnabled()) {
            rowsToRemove.append(i);
        }
    }

    // 从后往前删除，避免索引混乱
    std::sort(rowsToRemove.begin(), rowsToRemove.end(), std::greater<int>());

    foreach (int i, rowsToRemove) {
        transferLogic->removeClient(i);
    }
}

// 全选/取消全选
void MainWindow::onSelectAllClicked()
{
    bool allChecked = true;
    // 检查当前是否全选
    foreach (QCheckBox *checkBox, checkBoxes) {
        if (checkBox->isEnabled() && !checkBox->isChecked()) {
            allChecked = false;
            break;
        }
    }

    // 切换选择状态
    foreach (QCheckBox *checkBox, checkBoxes) {
        if (checkBox->isEnabled()) {
            checkBox->setChecked(!allChecked);
        }
    }
}
