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
    connect(transferLogic, &FileTransferLogic::transferProgress, this, &MainWindow::onTransferProgress);  // 新增
    connect(transferLogic, &FileTransferLogic::transferFailed, this, &MainWindow::onTransferFailed);      // 新增
}

MainWindow::~MainWindow()
{
    delete ui;
    delete transferLogic;
}

void MainWindow::addClientRow()
{
    // 1. 创建行容器 Widget（所有行控件的父对象）
    QWidget* rowWidget = new QWidget(this); // 父对象设为主窗口，确保销毁时能被正确回收
    rowWidget->setObjectName("ClientRowWidget"); // 可选：方便调试

    // 2. 创建行布局，并将其设置为 rowWidget 的布局（此时 rowLayout 的父对象是 rowWidget）
    QHBoxLayout *rowLayout = new QHBoxLayout(rowWidget);
    rowLayout->setContentsMargins(0, 5, 0, 5); // 可选：调整行间距，避免拥挤

    // 3. 创建行内控件（父对象均设为 rowWidget，确保归属正确）
    QTextBrowser *fileBrowser = new QTextBrowser(rowWidget);
    fileBrowser->setFixedHeight(90);
    fileBrowser->setReadOnly(true);
    fileBrowser->setPlaceholderText("未选择文件"); // 可选：提示用户

    QPushButton *browseButton = new QPushButton("浏览", rowWidget);
    browseButton->setFixedWidth(60);

    QPushButton *sendButton = new QPushButton("发送", rowWidget);
    sendButton->setFixedWidth(60);

    QCheckBox *checkBox = new QCheckBox(rowWidget);
    checkBox->setEnabled(false); // 初始禁用，传输完成后启用

    // 4. 将控件添加到行布局（rowLayout 已属于 rowWidget，无需再设置父对象）
    rowLayout->addWidget(fileBrowser);
    rowLayout->addWidget(browseButton);
    rowLayout->addWidget(sendButton);
    rowLayout->addWidget(checkBox);
    rowLayout->setStretchFactor(fileBrowser, 1); // 可选：让文本框占满剩余空间，布局更美观

    // 5. 关键修复：将 rowWidget（带布局）添加到 mainLayout，而非直接添加 rowLayout
    // 插入到 "底部按钮布局" 之前（mainLayout 最后一项是 buttonLayout）
    mainLayout->insertWidget(mainLayout->count() - 1, rowWidget);

    // 6. 存储控件引用（用于后续删除、状态更新）
    fileBrowsersAndSendButtons.append(qMakePair(fileBrowser, sendButton));
    checkBoxes.append(checkBox);

    // 7. 绑定浏览按钮点击事件（逻辑不变）
    connect(browseButton, &QPushButton::clicked, [=]() {
        QString filePath = QFileDialog::getOpenFileName(this, "选择文件");
        if (!filePath.isEmpty()) {
            fileBrowser->setText(filePath);
        }
    });

    // 8. 绑定发送按钮点击事件（逻辑不变）
    connect(sendButton, &QPushButton::clicked, [=]() {
        int rowIndex = fileBrowsersAndSendButtons.indexOf(qMakePair(fileBrowser, sendButton));
        if (rowIndex != -1) {
            transferLogic->sendFile(rowIndex, fileBrowser->toPlainText());
        }
    });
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
    // 步骤1：收集所有需要删除的行索引（从后往前删，避免索引偏移）
    // QList<int> rowsToRemove;
    // for (int i = 0; i < checkBoxes.count(); ++i) {
    //     if (checkBoxes[i] && checkBoxes[i]->isChecked() && checkBoxes[i]->isEnabled()) {
    //         rowsToRemove.append(i);
    //     }
    // }

    QList<int> rowsToRemove;
    for (int i = checkBoxes.count() - 1; i >= 0; --i) {
        if (checkBoxes[i] && checkBoxes[i]->isChecked() && checkBoxes[i]->isEnabled()) {
            rowsToRemove.append(i);
        }
    }

    // 从大到小删除（确保前面的删除不影响后面的索引）
    std::sort(rowsToRemove.begin(), rowsToRemove.end(), std::greater<int>());

    // 步骤2：逐个删除选中的行
    foreach (int deleteIndex, rowsToRemove) {
        // 安全检查：索引是否有效
        if (deleteIndex < 0 || deleteIndex >= checkBoxes.count()
            || deleteIndex >= fileBrowsersAndSendButtons.count()) {
            continue;
        }
qDebug() << "111";
        // 找到当前行的容器 Widget（checkBox 的父对象就是 rowWidget）
        QWidget* rowWidget = checkBoxes[deleteIndex]->parentWidget();
        if (!rowWidget) {
            continue;
        }
qDebug() << "222";
        // 1. 从 mainLayout 中移除 rowWidget（关键：布局只认 Widget，不认内部子布局）
        mainLayout->removeWidget(rowWidget);
    qDebug() << "333";
        // 2. 通知逻辑层删除对应的客户端连接和发送线程
        transferLogic->removeClient(deleteIndex);
qDebug() << "444";
        // 3. 从数据列表中移除记录（避免后续操作索引混乱）
        fileBrowsersAndSendButtons.removeAt(deleteIndex);
        checkBoxes.removeAt(deleteIndex);
qDebug() << "555";
        // 4. 彻底销毁 rowWidget（及其内部所有控件和布局）
        rowWidget->deleteLater(); // 延迟销毁，确保 UI 线程安全
    }
    // 步骤3：强制刷新界面，确保删除后布局立即更新
    mainLayout->update();
    this->update();
}

// 新增：处理传输进度
void MainWindow::onTransferProgress(int rowIndex, qint64 bytesSent, qint64 totalBytes)
{
    if (rowIndex >= 0 && rowIndex < fileBrowsersAndSendButtons.count()) {
        QTextBrowser *fileBrowser = fileBrowsersAndSendButtons[rowIndex].first;
        QPushButton *sendButton = fileBrowsersAndSendButtons[rowIndex].second;

        // 在文件浏览器中显示进度
        QString originalText = fileBrowser->toPlainText();
        int progress = totalBytes > 0 ? (int)((double)bytesSent / totalBytes * 100) : 0;
        fileBrowser->setText(QString("%1 (%2%)").arg(originalText).arg(progress));

        // 禁用发送按钮，防止重复发送
        sendButton->setEnabled(false);
    }
}

// 新增：处理传输失败
void MainWindow::onTransferFailed(int rowIndex, const QString &error)
{
    if (rowIndex >= 0 && rowIndex < fileBrowsersAndSendButtons.count()) {
        QTextBrowser *fileBrowser = fileBrowsersAndSendButtons[rowIndex].first;
        QPushButton *sendButton = fileBrowsersAndSendButtons[rowIndex].second;

        // 显示错误信息
        fileBrowser->setText(QString("%1\n错误: %2").arg(fileBrowser->toPlainText()).arg(error));

        // 重新启用发送按钮，允许重试
        sendButton->setEnabled(true);
    }
}

// 修改onTransferCompleted，重新启用发送按钮
void MainWindow::onTransferCompleted(int rowIndex)
{
    if (rowIndex >= 0 && rowIndex < checkBoxes.count()) {
        checkBoxes[rowIndex]->setEnabled(true);
        checkBoxes[rowIndex]->setChecked(true);

        // 重新启用发送按钮，允许发送新文件
        if (rowIndex < fileBrowsersAndSendButtons.count()) {
            fileBrowsersAndSendButtons[rowIndex].second->setEnabled(true);
        }
    }
}
