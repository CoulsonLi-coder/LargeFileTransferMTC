#include "glwidget.h"
#include <QDebug>
#include <QMessageBox>

// 场景顶点数据（三角形：位置坐标 + 颜色值）
const float sceneVertices[] = {
    // 位置 (x, y, z)         颜色 (r, g, b)
    -0.5f, -0.5f, 0.0f,     1.0f, 0.0f, 0.0f,  // 左下顶点（红色）
    0.5f, -0.5f, 0.0f,     0.0f, 1.0f, 0.0f,  // 右下顶点（绿色）
    0.0f,  0.5f, 0.0f,     0.0f, 0.0f, 1.0f   // 上顶点（蓝色）
};

// 屏幕四边形顶点数据（用于显示 FBO 纹理：位置坐标 + 纹理坐标）
const float screenVertices[] = {
    // 位置 (x, y, z)         纹理坐标 (s, t)
    -1.0f,  1.0f, 0.0f,     0.0f, 1.0f,  // 左上
    -1.0f, -1.0f, 0.0f,     0.0f, 0.0f,  // 左下
    1.0f, -1.0f, 0.0f,     1.0f, 0.0f,  // 右下
    1.0f,  1.0f, 0.0f,     1.0f, 1.0f   // 右上
};

GLWidget::GLWidget(QWidget *parent)
    : QOpenGLWidget(parent),
    m_sceneShader(nullptr),
    m_postShader(nullptr),
    m_fbo(0),
    m_colorTexture(0),
    m_depthRBO(0),
    m_sceneVAO(0),
    m_sceneVBO(0),
    m_screenVAO(0),
    m_screenVBO(0),
    m_useGrayscale(false)
{
    // 配置 OpenGL 上下文（使用 3.3 核心模式）
    QSurfaceFormat format;
    format.setVersion(3, 3);          // OpenGL 版本 3.3
    format.setProfile(QSurfaceFormat::CoreProfile);  // 核心模式
    format.setSamples(4);             // 启用 4x 抗锯齿
    setFormat(format);

    // 设置窗口属性
    setWindowTitle("Qt FBO 教程 - 按 G 键切换灰度效果");
    resize(800, 600);  // 初始窗口大小
}

GLWidget::~GLWidget()
{
    // 释放 OpenGL 资源（必须在当前上下文激活时）
    makeCurrent();

    // 删除 FBO 相关资源
    if (m_fbo != 0) glDeleteFramebuffers(1, &m_fbo);
    if (m_colorTexture != 0) glDeleteTextures(1, &m_colorTexture);
    if (m_depthRBO != 0) glDeleteRenderbuffers(1, &m_depthRBO);

    // 删除几何资源（VAO/VBO）
    glDeleteVertexArrays(1, &m_sceneVAO);
    glDeleteBuffers(1, &m_sceneVBO);
    glDeleteVertexArrays(1, &m_screenVAO);
    glDeleteBuffers(1, &m_screenVBO);

    // 删除着色器程序
    delete m_sceneShader;
    delete m_postShader;

    doneCurrent();  // 释放上下文
}

// 在每次调用glBindFramebuffer前，先打印当前状态和即将绑定的ID
void GLWidget::debugBindFramebuffer(GLenum target, GLuint fboID, const char* caller) {
    GLint current;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &current);
    qDebug() << caller << "：绑定前当前FBO=" << current
             << "，即将绑定FBO=" << fboID;

    glBindFramebuffer(target, fboID);
}

void GLWidget::initializeGL()
{
    // 初始化 OpenGL 函数指针（必须第一步调用）
    if (!initializeOpenGLFunctions()) {
        QMessageBox::critical(this, "初始化失败", "无法加载 OpenGL 函数！");
        close();
        return;
    }

    // 打印 OpenGL 信息（验证环境）
    qDebug() << "OpenGL 版本：" << (const char*)glGetString(GL_VERSION);
    qDebug() << "渲染器：" << (const char*)glGetString(GL_RENDERER);
    qDebug() << "GLSL 版本：" << (const char*)glGetString(GL_SHADING_LANGUAGE_VERSION);

    // 初始化着色器（失败则退出）
    if (!initShaders()) {
        QMessageBox::critical(this, "着色器错误", "着色器初始化失败！");
        close();
        return;
    }

    // 初始化几何数据（三角形和屏幕四边形）
    initGeometry();

    // 初始化 FBO（失败则退出）
    if (!initFBO(width(), height())) {
        QMessageBox::critical(this, "FBO 错误", "FBO 初始化失败！");
        close();
        return;
    }

    // 设置全局渲染状态
    glClearColor(0.1f, 0.1f, 0.1f, 1.0f);  // 清屏颜色（深灰色）
    glEnable(GL_DEPTH_TEST);               // 启用深度测试（处理 3D 遮挡）
}

void GLWidget::resizeGL(int w, int h)
{
    // 更新视口（匹配窗口尺寸）
    glViewport(0, 0, w, h);
    // 重新初始化 FBO（确保尺寸与窗口一致）
    initFBO(w, h);
}

void GLWidget::paintGL()
{
    // 渲染流程：先渲染到 FBO，再将 FBO 内容显示到屏幕
    renderToFBO();    // 步骤1：渲染场景到 FBO
    renderToScreen(); // 步骤2：显示 FBO 内容（带后期处理）
    // // 直接渲染到屏幕（临时测试）
    // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // m_sceneShader->bind();
    // glBindVertexArray(m_sceneVAO);
    // glDrawArrays(GL_TRIANGLES, 0, 3);
}

void GLWidget::keyPressEvent(QKeyEvent *event)
{
    // 按 G 键切换灰度效果
    if (event->key() == Qt::Key_G) {
        m_useGrayscale = !m_useGrayscale;
        update();  // 触发重绘
    }
}

// 初始化着色器程序
bool GLWidget::initShaders()
{
    // 1. 场景渲染着色器（用于将三角形渲染到 FBO）
    m_sceneShader = new QOpenGLShaderProgram();

    // vertex shader
    if (!m_sceneShader->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/vertex.vsh")) {
        qDebug() << "场景顶点着色器错误：" << m_sceneShader->log();
        return false;
    }
    // fragment shader
    if (!m_sceneShader->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/fragment.fsh")) {
        qDebug() << "场景片段着色器错误：" << m_sceneShader->log();
        return false;
    }
    // link
    if (!m_sceneShader->link()) {
        qDebug() << "场景着色器链接错误：" << m_sceneShader->log();
        return false;
    }

    // 2. 后期处理着色器（用于将 FBO 纹理显示到屏幕）
    m_postShader = new QOpenGLShaderProgram();

    // FBO->screen vertex shader
    if (!m_postShader->addShaderFromSourceFile(QOpenGLShader::Vertex, ":/shaders/FBOToScreen.vsh")) {
        qDebug() << "后期顶点着色器错误：" << m_postShader->log();
        return false;
    }
    // FBO->screen vertex shader
    if (!m_postShader->addShaderFromSourceFile(QOpenGLShader::Fragment, ":/shaders/FBOToScreen.fsh")) {
        qDebug() << "后期片段着色器错误：" << m_postShader->log();
        return false;
    }
    // FBO->screen link
    if (!m_postShader->link()) {
        qDebug() << "后期着色器链接错误：" << m_postShader->log();
        return false;
    }

    return true;
}

// 初始化几何数据（VAO 和 VBO）
void GLWidget::initGeometry()
{
    // 1. 初始化场景（三角形）的 VAO 和 VBO
    glGenVertexArrays(1, &m_sceneVAO);  // 生成 VAO
    glGenBuffers(1, &m_sceneVBO);       // 生成 VBO

    glBindVertexArray(m_sceneVAO);      // 绑定 VAO（核心模式必须）
    glBindBuffer(GL_ARRAY_BUFFER, m_sceneVBO);  // 绑定 VBO

    // 上传顶点数据到 VBO（自动计算数据大小）
    glBufferData(GL_ARRAY_BUFFER, sizeof(sceneVertices), sceneVertices, GL_STATIC_DRAW);

    // 配置位置属性（layout 0）
    // 参数：属性位置、分量数、类型、是否归一化、步长（顶点数据总字节数）、偏移量
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);  // 启用属性

    // 配置颜色属性（layout 1）
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);  // 启用属性

    // 2. 初始化屏幕四边形的 VAO 和 VBO（用于显示 FBO 纹理）
    glGenVertexArrays(1, &m_screenVAO);
    glGenBuffers(1, &m_screenVBO);

    glBindVertexArray(m_screenVAO);
    glBindBuffer(GL_ARRAY_BUFFER, m_screenVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(screenVertices), screenVertices, GL_STATIC_DRAW);

    // 配置位置属性（layout 0）
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // 配置纹理坐标属性（layout 1）
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // 解绑 VAO（避免后续操作污染）
    glBindVertexArray(0);
}

// 初始化 FBO 及其附件（颜色纹理和深度缓冲区）
bool GLWidget::initFBO(int width, int height)
{
    m_fboWidth = width;
    m_fboHeight = height;

    // 如果 FBO 已存在，先删除旧资源
    if (m_fbo != 0) {
        glDeleteFramebuffers(1, &m_fbo);
        glDeleteTextures(1, &m_colorTexture);
        glDeleteRenderbuffers(1, &m_depthRBO);
        m_fbo = 0;
        m_colorTexture = 0;
        m_depthRBO = 0;
    }

    // 1. 创建 FBO 对象
    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);  // 绑定 FBO（后续操作针对此 FBO）
    // debugBindFramebuffer(GL_FRAMEBUFFER, m_fbo, "initFBO");

    // 2. 创建颜色附件（纹理，用于存储渲染结果）
    glGenTextures(1, &m_colorTexture);
    glBindTexture(GL_TEXTURE_2D, m_colorTexture);

    // 分配纹理内存（RGBA8 格式，初始数据为 nullptr）
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_fboWidth, m_fboHeight, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, nullptr);

    // 设置纹理参数（过滤方式和环绕方式）
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    // 将纹理附加到 FBO 的颜色附件点 0
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                           GL_TEXTURE_2D, m_colorTexture, 0);

    // 3. 创建深度 + 模板附件（渲染缓冲对象，用于深度测试）
    glGenRenderbuffers(1, &m_depthRBO);
    glBindRenderbuffer(GL_RENDERBUFFER, m_depthRBO);

    // 分配渲染缓冲区内存（深度 24 位 + 模板 8 位）
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8,
                          m_fboWidth, m_fboHeight);

    // 将渲染缓冲区附加到 FBO 的深度 + 模板附件点
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT,
                              GL_RENDERBUFFER, m_depthRBO);

    // 4. 检查 FBO 是否完整（关键步骤）
    GLenum fboStatus = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (fboStatus != GL_FRAMEBUFFER_COMPLETE) {
        qDebug() << "FBO 不完整！错误码：" << fboStatus;
        // 常见错误码含义：
        // GL_FRAMEBUFFER_INCOMPLETE_ATTACHMENT：附件未正确关联
        // GL_FRAMEBUFFER_INCOMPLETE_MISSING_ATTACHMENT：缺少颜色附件
        // GL_FRAMEBUFFER_INCOMPLETE_DIMENSIONS：附件尺寸不匹配
        return false;
    }

    // 解绑 FBO，恢复默认帧缓冲（屏幕）
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    return true;
}

// 将场景渲染到 FBO
void GLWidget::renderToFBO()
{
    // 绑定FBO前，先记录当前绑定的帧缓冲（调试用）
    GLint currentFBO;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &currentFBO);
    qDebug() << "绑定FBO前，当前帧缓冲：" << currentFBO; // 应输出0（默认帧缓冲）

    // 绑定 FBO（后续渲染操作输出到 FBO）
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);
    // debugBindFramebuffer(GL_FRAMEBUFFER, m_fbo, "renderToFBO绑定FBO");

    // 验证绑定是否成功
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &currentFBO);
    if (currentFBO != m_fbo) {
        qDebug() << "FBO绑定失败！当前绑定的是：" << currentFBO;
        return; // 绑定失败，直接返回
    }

    // 设置视口为 FBO 尺寸（确保渲染内容与纹理匹配）
    glViewport(0, 0, m_fboWidth, m_fboHeight);
    // 清除 FBO 的颜色缓冲和深度缓冲
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // 使用场景着色器
    m_sceneShader->bind();
    // 绑定三角形 VAO 并绘制（3 个顶点组成三角形）
    glBindVertexArray(m_sceneVAO);
    glActiveTexture(GL_TEXTURE0);
    // 绑定纹理（确保绑定正确）
    glBindTexture(GL_TEXTURE_2D, m_colorTexture);
    // 检查绑定是否成功（通过获取当前绑定的纹理验证）
    GLint currentTex;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &currentTex);
    if (currentTex != m_colorTexture) {
        qDebug() << "错误：纹理绑定失败，当前绑定的是" << currentTex;
        return;
    }
    glDrawArrays(GL_TRIANGLES, 0, 3);

    // 解绑资源（避免影响后续操作）
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    m_sceneShader->release();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);  // 切换回默认帧缓冲


    // 检查纹理ID是否有效
    if (m_colorTexture == 0) {
        qDebug() << "错误：m_colorTexture 是无效纹理ID（0）";
        return;
    }

    // GLint texWidth, texHeight;
    // glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &texWidth);
    // glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &texHeight);

    // qDebug() << "texWidth: " << texWidth << "texHeight: " << texHeight;

    // // 分配缓冲区来存储像素数据
    // GLubyte* pixels = new GLubyte[texWidth * texHeight * 4]; // 假设纹理格式为GL_RGBA
    //  qDebug() << "111";
    // glGetTexImage(GL_TEXTURE_2D, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    // qDebug() << "FBO纹理像素值：" << (int)pixels[0] << (int)pixels[1] << (int)pixels[2];

    // // 释放缓冲区
    // delete[] pixels;
}

// 将 FBO 内容渲染到屏幕（带后期处理）
void GLWidget::renderToScreen()
{
    // 如果是用glfw或glut，绑定默认Framebuffer时，通常是用：
    // glBindFramebuffer(GL_FRAMEBUFFER, 0);	但在Qt中，当前Framebuffer的id不一定是0，而很多博客或代码中都是直接绑定0，往往就是因为绑定的id不对，导致渲染失败。楼主就是在这里耽误了好久，以为是FBO初始化过程有错误，于是不停的改，但就是不能解决问题。
    // 正确方式如下：
    // GLuint fb = context()->defaultFramebufferObject();
    // glBindFramebuffer(GL_FRAMEBUFFER, fb);

    GLuint fb = context()->defaultFramebufferObject();
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    // 绑定默认帧缓冲（屏幕）
    // glBindFramebuffer(GL_FRAMEBUFFER, 0);
    // debugBindFramebuffer(GL_FRAMEBUFFER, 0, "renderToScreen绑定默认帧缓冲");

    // 设置视口为窗口尺寸
    glViewport(0, 0, width(), height());
    // 清除屏幕颜色缓冲
    glClearColor(0.2f, 0.2f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);

    // 禁用深度测试（绘制全屏四边形不需要深度）
    glDisable(GL_DEPTH_TEST);

    // 使用后期处理着色器
    m_postShader->bind();
    // 设置着色器 uniform 变量
    m_postShader->setUniformValue("screenTexture", 0);  // 纹理单元 0
    m_postShader->setUniformValue("useGrayscale", m_useGrayscale);  // 灰度开关
    // m_postShader->setUniformValue("useGrayscale", false); // 先禁用灰度

    // 激活纹理单元 0，绑定 FBO 的颜色纹理
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, m_colorTexture);

    // 绑定屏幕四边形 VAO 并绘制（4 个顶点组成四边形）
    glBindVertexArray(m_screenVAO);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);

    // 恢复状态
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST);
    glBindVertexArray(0);
}
