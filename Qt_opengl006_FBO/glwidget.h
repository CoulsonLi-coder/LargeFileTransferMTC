#ifndef GLWIDGET_H
#define GLWIDGET_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QKeyEvent>

// 自定义 OpenGL 部件，继承自 QOpenGLWidget 和 OpenGL 3.3 核心功能
class GLWidget : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT  // 启用 Qt 元对象系统（信号槽等）

public:
    explicit GLWidget(QWidget *parent = nullptr);
    ~GLWidget() override;

    void debugBindFramebuffer(GLenum target, GLuint fboID, const char* caller);

protected:
    // 初始化 OpenGL 资源（仅调用一次）
    void initializeGL() override;
    // 窗口尺寸变化时调用
    void resizeGL(int w, int h) override;
    // 渲染函数（每次重绘调用）
    void paintGL() override;
    // 键盘事件处理（用于交互）
    void keyPressEvent(QKeyEvent *event) override;

private:
    // 初始化着色器程序
    bool initShaders();
    // 初始化几何数据（VAO/VBO）
    void initGeometry();
    // 初始化 FBO 及其附件
    bool initFBO(int width, int height);
    // 将场景渲染到 FBO
    void renderToFBO();
    // 将 FBO 内容渲染到屏幕（带后期处理）
    void renderToScreen();

private:
    // 着色器程序
    QOpenGLShaderProgram *m_sceneShader;  // 渲染场景到 FBO 的着色器
    QOpenGLShaderProgram *m_postShader;   // 后期处理着色器（显示 FBO 内容）

    // FBO 相关资源
    unsigned int m_fbo;           // FBO 对象 ID
    unsigned int m_colorTexture;  // 颜色附件（存储渲染结果的纹理）
    unsigned int m_depthRBO;      // 深度缓冲区（渲染缓冲对象）
    int m_fboWidth;               // FBO 宽度（与窗口宽度一致）
    int m_fboHeight;              // FBO 高度（与窗口高度一致）

    // 几何数据（VAO/VBO）
    unsigned int m_sceneVAO;      // 场景（三角形）的 VAO
    unsigned int m_sceneVBO;      // 场景（三角形）的 VBO
    unsigned int m_screenVAO;     // 屏幕四边形的 VAO（用于显示 FBO 纹理）
    unsigned int m_screenVBO;     // 屏幕四边形的 VBO

    // 后期处理控制
    bool m_useGrayscale;          // 灰度效果开关（按 G 键切换）
};

#endif // GLWIDGET_H
