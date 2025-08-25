#include "glrenderer.h"
#include <QOpenGLShader>
#include <QOpenGLTexture>
#include <QDebug>
#include <QMessageBox>

GLRenderer::GLRenderer(QWidget *parent)
    : QOpenGLWidget(parent)
{
    setMinimumSize(640, 480);
}

GLRenderer::~GLRenderer()
{
    makeCurrent();

    // 释放OpenGL资源
    if (opengl_V3_Functions_) {
        opengl_V3_Functions_->glDeleteTextures(1, &textureId_);
        opengl_V3_Functions_->glDeleteFramebuffers(1, &nativeFBO_);
        // opengl_V3_Functions_->glDeleteFramebuffers(1, &nativeFBOPreRender_);
        opengl_V3_Functions_->glDeleteVertexArrays(1, &vao_);
        opengl_V3_Functions_->glDeleteBuffers(1, &vbo_);
    }

    delete program_;
    doneCurrent();
}

void GLRenderer::setImage(const QImage& image)
{
    if (image.isNull()) return;

    // 在主线程更新图像
    QMetaObject::invokeMethod(this, [this, image]() {
        currentImage_ = image;
        update();
    }, Qt::QueuedConnection);
}

void GLRenderer::setFilter(FilterType type)
{
    currentFilter_ = type;
    update();
}

void GLRenderer::initializeGL()
{
    // 初始化OpenGL上下文
    openglContext_ = context();
    if (!openglContext_) {
        qCritical() << "无法获取OpenGL上下文";
        return;
    }

    // 初始化OpenGL函数
    // opengl_V2_Functions_ = openglContext_->functions();
    // if (!opengl_V2_Functions_) {
    //    qCritical() << "无法获取OpenGL 2.0函数";
    //    return;
    // }
    // 必须调用initializeOpenGLFunctions()激活函数
    // opengl_V2_Functions_->initializeOpenGLFunctions();


    // 初始化OpenGL 3.3核心模式扩展函数集
    opengl_V3_Functions_ = openglContext_->extraFunctions();
    if (!opengl_V3_Functions_) {
        qCritical() << "无法获取OpenGL 3.3+扩展函数";
        return;
    }
    opengl_V3_Functions_->initializeOpenGLFunctions();

    // 设置背景色
    // opengl_V2_Functions_->glClearColor(0.1f, 0.1f, 0.1f, 1.0f);

    // 启用纹理
    // opengl_V2_Functions_->glEnable(GL_TEXTURE_2D);

    // 初始化着色器
    if (!initShaders()) {
        QMessageBox::critical(this, "着色器错误", "无法初始化着色器程序");
        return;
    }

    // 初始化缓冲区
    initBuffers();

    // 初始化FBO
    initFBO();

    // 创建纹理
    opengl_V3_Functions_->glGenTextures(1, &textureId_);
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, textureId_);
    opengl_V3_Functions_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    opengl_V3_Functions_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    opengl_V3_Functions_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    opengl_V3_Functions_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, 0);

    initialized_ = true;
}

void GLRenderer::resizeGL(int w, int h)
{
    // opengl_V2_Functions_->glViewport(0, 0, w, h);

    // 如果已初始化，重新创建FBO
    if (initialized_) {
        // 删除旧FBO
        if (nativeFBO_) {
            opengl_V3_Functions_->glDeleteFramebuffers(1, &nativeFBO_);
        }
        // if (nativeFBOPreRender_) {
        //     opengl_V3_Functions_->glDeleteFramebuffers(1, &nativeFBOPreRender_);
        // }
        if (nativeTexture_) {
            opengl_V3_Functions_->glDeleteTextures(1, &nativeTexture_);
        }

        // 重新初始化FBO
        initFBO();
    }
}

void GLRenderer::paintGL()
{
    if (!initialized_ || currentImage_.isNull()) return;

    // 更新纹理
    updateTexture();

    // 1. 离屏渲染到FBO (nativeFBO_)
    opengl_V3_Functions_->glBindFramebuffer(GL_FRAMEBUFFER, nativeFBO_);
    opengl_V3_Functions_->glClear(GL_COLOR_BUFFER_BIT);

    // 设置当前滤镜
    program_->bind();
    program_->setUniformValue("filterType", static_cast<int>(currentFilter_));

    // 绑定纹理
    opengl_V3_Functions_->glActiveTexture(GL_TEXTURE0);
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, textureId_);
    program_->setUniformValue("cameraTexture", 0);

    // 绘制
    opengl_V3_Functions_->glBindVertexArray(vao_);
    opengl_V3_Functions_->glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    opengl_V3_Functions_->glBindVertexArray(0);

    // 解绑
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, 0);
    program_->release();
    opengl_V3_Functions_->glBindFramebuffer(GL_FRAMEBUFFER, 0);

    // 2. 将FBO内容渲染到窗口
    opengl_V3_Functions_->glClear(GL_COLOR_BUFFER_BIT);

    program_->bind();
    program_->setUniformValue("filterType", 0); // 不应用额外滤镜

    opengl_V3_Functions_->glActiveTexture(GL_TEXTURE0);
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, nativeTexture_);
    program_->setUniformValue("cameraTexture", 0);

    opengl_V3_Functions_->glBindVertexArray(vao_);
    opengl_V3_Functions_->glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
    opengl_V3_Functions_->glBindVertexArray(0);

    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, 0);
    program_->release();
}

bool GLRenderer::initShaders()
{
    // 创建着色器程序
    program_ = new QOpenGLShaderProgram(this);

    // 编译顶点着色器
    if (!program_->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/vertex.glsl")) {
        qCritical() << "顶点着色器错误:" << program_->log();
        return false;
    }

    // 编译片段着色器
    if (!program_->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/fragment.glsl")) {
        qCritical() << "片段着色器错误:" << program_->log();
        return false;
    }

    // 链接着色器程序
    if (!program_->link()) {
        qCritical() << "着色器链接错误:" << program_->log();
        return false;
    }

    // 绑定着色器程序
    if (!program_->bind()) {
        qCritical() << "着色器绑定错误:" << program_->log();
        return false;
    }

    return true;
}

void GLRenderer::initBuffers()
{
    // 创建VAO和VBO
    opengl_V3_Functions_->glGenVertexArrays(1, &vao_);
    opengl_V3_Functions_->glGenBuffers(1, &vbo_);

    // 绑定VAO
    opengl_V3_Functions_->glBindVertexArray(vao_);

    // 绑定VBO并设置数据
    opengl_V3_Functions_->glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    opengl_V3_Functions_->glBufferData(GL_ARRAY_BUFFER, sizeof(vertices_), vertices_, GL_STATIC_DRAW);

    // 设置顶点属性指针
    // 位置属性
    opengl_V3_Functions_->glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    opengl_V3_Functions_->glEnableVertexAttribArray(0);

    // 纹理坐标属性
    opengl_V3_Functions_->glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    opengl_V3_Functions_->glEnableVertexAttribArray(1);

    // 解绑
    opengl_V3_Functions_->glBindBuffer(GL_ARRAY_BUFFER, 0);
    opengl_V3_Functions_->glBindVertexArray(0);
}

void GLRenderer::initFBO()
{
    // 创建FBO纹理 生成纹理 ID
    opengl_V3_Functions_->glGenTextures(1, &nativeTexture_);
    // 绑定纹理到目标
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, nativeTexture_);
    // 分配纹理内存并设置格式
    opengl_V3_Functions_->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, width(), height(), 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr);
    // 设置纹理过滤方式 缩小过滤 放大过滤
    opengl_V3_Functions_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    opengl_V3_Functions_->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, 0);

    // 创建FBO
    opengl_V3_Functions_->glGenFramebuffers(1, &nativeFBO_);
    opengl_V3_Functions_->glBindFramebuffer(GL_FRAMEBUFFER, nativeFBO_);

    // 将纹理附加到FBO， 纹理附件 纹理附件 纹理附件 纹理附件 纹理附件 纹理附件 纹理附件 纹理附件 纹理附件///////////////////////////////////////////////////////////////////
    opengl_V3_Functions_->glFramebufferTexture2D(
        GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
        GL_TEXTURE_2D, nativeTexture_, 0
        );

    // 检查FBO状态
    checkFramebufferStatus();

    // // 创建预渲染FBO
    // opengl_V3_Functions_->glGenFramebuffers(1, &nativeFBOPreRender_);
    // opengl_V3_Functions_->glBindFramebuffer(GL_FRAMEBUFFER, nativeFBOPreRender_);
    // // 将同一纹理附加到预渲染FBO（可用于多步处理）
    // opengl_V3_Functions_->glFramebufferTexture2D(
    //     GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
    //     GL_TEXTURE_2D, nativeTexture_, 0
    //     );
    // checkFramebufferStatus();

    // 解绑FBO
    opengl_V3_Functions_->glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void GLRenderer::updateTexture()
{
    if (currentImage_.isNull()) return;

    // 绑定纹理
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, textureId_);

    // 上传图像数据
    QImage img = currentImage_.mirrored();
    opengl_V3_Functions_->glTexImage2D(
        GL_TEXTURE_2D, 0, GL_RGB,
        img.width(), img.height(), 0,
        GL_RGB, GL_UNSIGNED_BYTE, img.bits()
        );

    // 解绑纹理
    opengl_V3_Functions_->glBindTexture(GL_TEXTURE_2D, 0);
}

void GLRenderer::checkFramebufferStatus()
{
    GLenum status = opengl_V3_Functions_->glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (status != GL_FRAMEBUFFER_COMPLETE) {
        QString errorStr;
        switch (status) {
        case GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT:
            errorStr = "FRAMEBUFFER_INCOMPLETE_ATTACHMENT";
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT:
            errorStr = "FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT";
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER:
            errorStr = "FRAMEBUFFER_INCOMPLETE_DRAW_BUFFER";
            break;
        case GL_FRAMEBUFFER_INCOMPLETE_READ_BUFFER:
            errorStr = "FRAMEBUFFER_INCOMPLETE_READ_BUFFER";
            break;
        case GL_FRAMEBUFFER_UNSUPPORTED:
            errorStr = "FRAMEBUFFER_UNSUPPORTED";
            break;
        default:
            errorStr = "未知错误: " + QString::number(status);
        }
        qWarning() << "FBO初始化错误:" << errorStr;
    }
}
