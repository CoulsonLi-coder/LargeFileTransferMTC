#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "filetransferlogic.h"

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , isSelectAll(false)
{
    ui->setupUi(this);

    // 设置窗口为竖条样式
    setFixedWidth(400);
    setMinimumHeight(300);

    // 创建中心部件和布局
    centralWidget = new QWidget(this);
    setCentralWidget(centralWidget);

    mainLayout = new QVBoxLayout(centralWidget);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(10, 10, 10, 10);

    // 创建底部按钮布局
    buttonLayout = new QHBoxLayout();

    selectAllButton = new QPushButton("全选", this);
    connect(selectAllButton, &QPushButton::clicked, this, &MainWindow::onSelectAllClicked);

    deleteButton = new QPushButton("删除", this);
    connect(deleteButton, &QPushButton::clicked, this, &MainWindow::onDeleteClicked);

    buttonLayout->addWidget(selectAllButton);
    buttonLayout->addWidget(deleteButton);

    // 添加一个初始行
    // addClientRow();

    // 添加底部按钮到主布局
    mainLayout->addLayout(buttonLayout);

    // 初始化传输逻辑
    transferLogic = new FileTransferLogic(this);
    connect(transferLogic, &FileTransferLogic::newClientConnected, this, &MainWindow::addClientRow);
    connect(transferLogic, &FileTransferLogic::transferCompleted, this, &MainWindow::onTransferCompleted);
}

MainWindow::~MainWindow()
{
    delete ui;
    delete transferLogic;
}

void MainWindow::addClientRow()
{
    // 创建一行控件
    QHBoxLayout *rowLayout = new QHBoxLayout();

    QTextBrowser *fileBrowser = new QTextBrowser(this);
    fileBrowser->setFixedHeight(30);
    fileBrowser->setReadOnly(true);

    QPushButton *browseButton = new QPushButton("浏览", this);
    browseButton->setFixedWidth(60);

    QPushButton *sendButton = new QPushButton("发送", this);
    sendButton->setFixedWidth(60);

    QCheckBox *checkBox = new QCheckBox(this);
    checkBox->setEnabled(false); // 初始禁用

    // 存储控件引用
    fileBrowsersAndSendButtons.append(qMakePair(fileBrowser, sendButton));
    checkBoxes.append(checkBox);

    // 连接按钮信号槽
    connect(browseButton, &QPushButton::clicked, [=]() {
        QString filePath = QFileDialog::getOpenFileName(this, "选择文件");
        if (!filePath.isEmpty()) {
            fileBrowser->setText(filePath);
        }
    });

    connect(sendButton, &QPushButton::clicked, [=]() {
        int rowIndex = fileBrowsersAndSendButtons.indexOf(qMakePair(fileBrowser, sendButton));
        if (rowIndex != -1) {
            qDebug() << "开始发送文件...";
            transferLogic->sendFile(rowIndex, fileBrowser->toPlainText());
        }
    });

    // 添加控件到行布局
    rowLayout->addWidget(fileBrowser);
    rowLayout->addWidget(browseButton);
    rowLayout->addWidget(sendButton);
    rowLayout->addWidget(checkBox);

    // 将行布局添加到主布局（在底部按钮之前）
    mainLayout->insertLayout(mainLayout->count() - 1, rowLayout);
}

void MainWindow::onSelectAllClicked()
{
    isSelectAll = !isSelectAll;
    selectAllButton->setText(isSelectAll ? "取消全选" : "全选");

    foreach (QCheckBox *checkBox, checkBoxes) {
        if (checkBox->isEnabled()) {
            checkBox->setChecked(isSelectAll);
        }
    }
}

void MainWindow::onDeleteClicked()
{
    // 从后往前删除，避免索引问题
    for (int i = checkBoxes.count() - 1; i >= 0; --i) {
        if (checkBoxes[i]->isChecked() && checkBoxes[i]->isEnabled()) {
            // 获取行布局并删除所有控件
            QLayout *rowLayout = checkBoxes[i]->parentWidget()->layout();
            if (rowLayout) {
                QLayoutItem *item;
                while ((item = rowLayout->takeAt(0)) != nullptr) {
                    if (item->widget()) {
                        item->widget()->deleteLater();
                    }
                    delete item;
                }
                delete rowLayout;
            }

            // 从列表中移除
            fileBrowsersAndSendButtons.removeAt(i);
            checkBoxes.removeAt(i);

            // 通知逻辑层删除对应的连接
            transferLogic->removeClient(i);
        }
    }
}

void MainWindow::onTransferCompleted(int rowIndex)
{
    if (rowIndex >= 0 && rowIndex < checkBoxes.count()) {
        checkBoxes[rowIndex]->setEnabled(true);
        checkBoxes[rowIndex]->setChecked(true);
    }
}
