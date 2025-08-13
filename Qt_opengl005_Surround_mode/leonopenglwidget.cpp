#include "leonopenglwidget.h"
#include <QTime>
#include <QDebug>

// 顶点数据
float vertices[] = {
    // 0.9f, 0.9f, 0.0f,   1.0, 0.0, 0.0,  2.0f, 2.0f,
    // 0.9f, -0.9f, 0.0f,   0.0, 1.0, 0.0,  2.0f, -1.0f,
    // -0.9f, -0.9f, 0.0f,  0.0, 0.0, 1.0,  -1.0f, -1.0f,
    // -0.9f,  0.9f, 0.0f,   1.0, 1.0, 0.0,  -1.0f, 2.0f

    0.9f, 0.9f, 0.0f,   1.0, 0.0, 0.0,  1.0f, 1.0f,
    0.9f, -0.9f, 0.0f,   0.0, 1.0, 0.0,  1.0f, 0.0f,
    -0.9f, -0.9f, 0.0f,  0.0, 0.0, 1.0,  0.0f, 0.0f,
    -0.9f,  0.9f, 0.0f,   1.0, 1.0, 0.0,  0.0f, 1.0f
};

// 索引数据（两个三角形组成矩形）
unsigned int indices[] = {
    0, 1, 3,  // 第一个三角形
    1, 2, 3   // 第二个三角形
};

LeonOpenGlWidget::LeonOpenGlWidget(QWidget *parent)
    : QOpenGLWidget{parent}
{
    timer.start();
    connect(&timer, &QTimer::timeout, this, &LeonOpenGlWidget::on_time);
}

void LeonOpenGlWidget::initializeGL()
{
    initializeOpenGLFunctions();

    qOpenGLShaderProgram.addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/shape.vsh");
    qOpenGLShaderProgram.addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/shape.fsh");
    qOpenGLShaderProgram.link();

    // 创建VBO和VAO，并赋予ID
    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    // 绑定VAO和VBO对象
    glBindVertexArray(VAO);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    // 为当前绑定到target的缓冲区对象创建一个新的数据存储
    // 如果data不是NULL，则使用来自此指针的数据初始化数据存储
    glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices, GL_STATIC_DRAW);

    // 创建EBO
    glGenBuffers(1, &EBO);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(indices), indices, GL_STATIC_DRAW);


    qOpenGLTexture01 = new QOpenGLTexture(QImage(":/images/images/wall02.jpg").mirrored());
    qOpenGLTexture02 = new QOpenGLTexture(QImage(":/images/images/wall01.jpg").mirrored());
    textureEmoticon = new QOpenGLTexture(QImage(":/images/images/emoticon01.png").mirrored());
    qOpenGLShaderProgram.bind();
    qOpenGLShaderProgram.setUniformValue("xOffset", 0.2f);
    qOpenGLShaderProgram.setUniformValue("texture0", 0);
    qOpenGLShaderProgram.setUniformValue("texture1", 1);
    qOpenGLShaderProgram.setUniformValue("texture3", 2);
    GLint posLocation1 = qOpenGLShaderProgram.attributeLocation("aPos");
    // GLint posLocation = 2;
    // qOpenGLShaderProgram.bindAttributeLocation("aPos", posLocation);
    // 告知显卡如何解析缓冲里的属性值
    glVertexAttribPointer(posLocation1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    // 开启VAO管理的第一个属性值
    glEnableVertexAttribArray(posLocation1);

    GLint posLocation2 = qOpenGLShaderProgram.attributeLocation("aColor");
    // 告知显卡如何解析缓冲里的属性值
    glVertexAttribPointer(posLocation2, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    // 开启VAO管理的第一个属性值
    glEnableVertexAttribArray(posLocation2);    

    // 着色器链接后可以删除
    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    GLint posLocation3 = qOpenGLShaderProgram.attributeLocation("aTexture");
    // 告知显卡如何解析缓冲里的属性值
    glVertexAttribPointer(posLocation3, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    // 开启VAO管理的第san个属性值
    glEnableVertexAttribArray(2);

    QImage imageWall = QImage(":/images/images/emoticon.png").mirrored();
    if (imageWall.isNull()) {
        qDebug() << "图像加载失败！路径：";
    }

    if (qOpenGLTexture01) {
        qDebug()<< "create success";
    }

    // 解绑VAO和VBO
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
    // 设置清屏颜色
    glClearColor(0.2f, 0.3f, 0.3f, 1.0f);

    textureEmoticon->generateMipMaps();
    textureEmoticon->bind(2);
    //glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_MIRRORED_REPEAT);
    //glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
    //glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_NEAREST);// GL_NEAREST
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);// GL_LINEAR
}

void LeonOpenGlWidget::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);
}

void LeonOpenGlWidget::paintGL()
{
    // 清除颜色缓冲
    glClear(GL_COLOR_BUFFER_BIT);

    float borderColor[] = {1.0f, 1.0f, 0.0f, 1.0f};
    glTexParameterfv(GL_TEXTURE_2D, GL_TEXTURE_BORDER_COLOR, borderColor);

    // glUseProgram(shaderProgram);
    qOpenGLShaderProgram.bind();
    glBindVertexArray(VAO);

    qOpenGLTexture01->bind(0);
    qOpenGLTexture02->bind(1);
    textureEmoticon->bind(2);
    // glDrawArrays(GL_TRIANGLES, 0, 3);

    glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

    glBindVertexArray(0);
}

void LeonOpenGlWidget::on_time()
{
    makeCurrent();
    int currentTime = QTime::currentTime().second();
    float greenColor = (sin(currentTime) / 2.0) + 0.5;
    qOpenGLShaderProgram.setUniformValue("ourColor", 0.0, greenColor, 0.0, 1.0);

    doneCurrent();
    update();
}
