#include "fbo_renderer.h"
#include <QDebug>
#include <QOpenGLShader>

FBORenderer::FBORenderer(QWidget *parent) : QOpenGLWidget(parent)
{
    setMinimumSize(1920, 1080);
}

FBORenderer::~FBORenderer()
{
    makeCurrent();
    glDeleteVertexArrays(1, &m_VAO);
    glDeleteBuffers(1, &m_VBO);
    delete m_fbo;
    delete m_texture;
    // 释放所有着色器程序
    for (auto program : m_programs) {
        delete program;
    }
    m_programs.clear();
    doneCurrent();
}

void FBORenderer::setCameraImage(const QImage &image)
{
    if (image.isNull()) return;

    // 确保在主线程更新图像
    QMetaObject::invokeMethod(this, [this, image]() {
        m_cameraImage = image;
        update();
    }, Qt::QueuedConnection);
}

void FBORenderer::initializeGL()
{
    initializeOpenGLFunctions();

    // 设置清除颜色
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);

    // 初始化所有滤镜的着色器程序
    initShaderProgram(ORIGINAL);
    initShaderProgram(GRAYSCALE);
    initShaderProgram(INVERT);
    initShaderProgram(SEPIA);
    initShaderProgram(SHARPEN);
    initShaderProgram(BLUR);

    // 初始化缓冲区
    initBuffers();

    // 初始化纹理
    // m_texture = new QOpenGLTexture(QOpenGLTexture::RGB, QOpenGLTexture::UInt8, 2);
    m_texture = new QOpenGLTexture(QOpenGLTexture::Target2D);
    m_texture->setFormat(QOpenGLTexture::RGBFormat);           // 设置RGB格式
    m_texture->setSize(1920, 1080);                              // 初始尺寸
    m_texture->allocateStorage();

    m_texture->setMinificationFilter(QOpenGLTexture::Linear);
    m_texture->setMagnificationFilter(QOpenGLTexture::Linear);
    m_texture->setWrapMode(QOpenGLTexture::ClampToEdge);

    // 初始化FBO
    m_fbo = new QOpenGLFramebufferObject(size(), QOpenGLFramebufferObject::CombinedDepthStencil);
}

void FBORenderer::resizeGL(int w, int h)
{
    glViewport(0, 0, w, h);

    if (m_fbo) delete m_fbo;
    m_fbo = new QOpenGLFramebufferObject(w, h, QOpenGLFramebufferObject::CombinedDepthStencil);

    // 窗口大小变化时，更新需要纹理尺寸的着色器uniform
    updateShaderUniforms();
}

void FBORenderer::paintGL()
{
    if (!m_fbo || !m_texture || m_cameraImage.isNull() || !m_programs.contains(m_currentFilter))
        return;

    // 更新纹理（摄像头图像）
    updateTexture();

    // 获取当前激活的着色器程序
    QOpenGLShaderProgram *currentProgram = m_programs[m_currentFilter];
    if (!currentProgram) return;

    // 1. 离屏渲染到FBO（使用摄像头纹理）
    m_fbo->bind();
    glClear(GL_COLOR_BUFFER_BIT);

    currentProgram->bind();
    m_texture->bind(0);
    currentProgram->setUniformValue("cameraTexture", 0);

    glBindVertexArray(m_VAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);  // 渲染到FBO
    glBindVertexArray(0);

    m_texture->release();
    currentProgram->release();
    m_fbo->release();

    // 2. 创建FBO纹理，用于将FBO内容渲染到窗口
    static QOpenGLTexture* fboTexture = nullptr;
    if (!fboTexture) {
        fboTexture = new QOpenGLTexture(QOpenGLTexture::Target2D);
        fboTexture->setMinificationFilter(QOpenGLTexture::Linear);
        fboTexture->setMagnificationFilter(QOpenGLTexture::Linear);
    }

    // 更新FBO纹理数据
    QImage fboImage = m_fbo->toImage().convertToFormat(QImage::Format_RGB888);
    if (fboTexture->width() != fboImage.width() || fboTexture->height() != fboImage.height()) {
        fboTexture->setSize(fboImage.width(), fboImage.height());
        fboTexture->setFormat(QOpenGLTexture::RGBFormat);
        fboTexture->allocateStorage();
    }
    fboTexture->setData(fboImage);

    // 3. 将FBO纹理渲染到窗口（使用同一个着色器程序）
    glClear(GL_COLOR_BUFFER_BIT);
    currentProgram->bind();
    fboTexture->bind(0);
    currentProgram->setUniformValue("cameraTexture", 0);

    glBindVertexArray(m_VAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);  // 渲染到窗口
    glBindVertexArray(0);

    fboTexture->release();
    currentProgram->release();
}

void FBORenderer::initBuffers()
{
    glGenVertexArrays(1, &m_VAO);
    glGenBuffers(1, &m_VBO);

    glBindVertexArray(m_VAO);

    glBindBuffer(GL_ARRAY_BUFFER, m_VBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(m_vertices), m_vertices, GL_STATIC_DRAW);

    // 位置属性
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // 纹理坐标属性
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindVertexArray(0);
}

// 为每种滤镜创建独立的着色器程序
bool FBORenderer::initShaderProgram(FilterType type)
{
    QOpenGLShaderProgram *program = new QOpenGLShaderProgram(this);

    // 顶点着色器通用（所有滤镜共享）
    if (!program->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/vertexShader.vsh")) {
        qDebug() << "顶点着色器错误:" << program->log();
        delete program;
        return false;
    }

    // 根据滤镜类型加载对应的片段着色器
    QString fragmentShaderPath;
    switch (type) {
    case ORIGINAL:    fragmentShaderPath = ":/shaders/fragmentShader.fsh"; break;
    case GRAYSCALE:   fragmentShaderPath = ":/shaders/gray_fragment.glsl"; break;
    case INVERT:      fragmentShaderPath = ":/shaders/invert_fragment.glsl"; break;
    case SEPIA:       fragmentShaderPath = ":/shaders/sepia_fragment.glsl"; break;
    case SHARPEN:     fragmentShaderPath = ":/shaders/sharpen_fragment.glsl"; break;
    case BLUR:        fragmentShaderPath = ":/shaders/blur_fragment.glsl"; break;
    }

    if (!program->addShaderFromSourceFile(QOpenGLShader::Fragment, fragmentShaderPath)) {
        qDebug() << "片段着色器错误(" << fragmentShaderPath << "):" << program->log();
        delete program;
        return false;
    }

    if (!program->link()) {
        qDebug() << "着色器链接错误:" << program->log();
        delete program;
        return false;
    }

    m_programs[type] = program;
    return true;
}

void FBORenderer::updateTexture()
{
    // QImage img = m_cameraImage.convertToFormat(QImage::Format_RGB888).mirrored();

    // if (m_texture->width() != img.width() || m_texture->height() != img.height()) {
    //     m_texture->setSize(img.width(), img.height());
    //     m_texture->allocateStorage();
    // }

    // m_texture->setData(img);
    // QImage img = m_cameraImage.convertToFormat(QImage::Format_RGB888).mirrored();
    QImage img = m_cameraImage.convertToFormat(QImage::Format_RGB888).flipped(Qt::Horizontal);

    if (m_texture->width() != img.width() || m_texture->height() != img.height()) {
        m_texture->setSize(img.width(), img.height());  // 动态调整大小
        m_texture->allocateStorage();  // 重新分配存储
    }

    m_texture->setData(img);  // 上传图像数据
}

// 实现
void FBORenderer::setFilter(FilterType type)
{
    if (m_programs.contains(type)) {
        m_currentFilter = type;
        update();  // 触发重绘
    }
}

// 更新需要纹理尺寸的着色器uniform（如锐化、模糊）
void FBORenderer::updateShaderUniforms()
{
    makeCurrent();
    // 锐化滤镜需要纹理尺寸
    if (m_programs.contains(SHARPEN)) {
        QOpenGLShaderProgram *sharpenProgram = m_programs[SHARPEN];
        sharpenProgram->bind();
        sharpenProgram->setUniformValue("texSize", QVector2D(width(), height()));
        sharpenProgram->release();
    }
    // 模糊滤镜需要纹理尺寸
    if (m_programs.contains(BLUR)) {
        QOpenGLShaderProgram *blurProgram = m_programs[BLUR];
        blurProgram->bind();
        blurProgram->setUniformValue("texSize", QVector2D(width(), height()));
        blurProgram->release();
    }
    doneCurrent();
}
