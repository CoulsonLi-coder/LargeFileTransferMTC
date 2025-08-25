#ifndef FBO_RENDERER_H
#define FBO_RENDERER_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLFramebufferObject>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QImage>
#include <QMap>

class FBORenderer : public QOpenGLWidget, protected QOpenGLFunctions_3_3_Core
{
    Q_OBJECT
public:
    // 滤镜类型枚举
    enum FilterType {
        ORIGINAL,    // 原图
        GRAYSCALE,   // 灰度
        INVERT,      // 反色
        SEPIA,       // 复古褐色
        SHARPEN,     // 锐化
        BLUR         // 模糊
    };
    explicit FBORenderer(QWidget *parent = nullptr);
    ~FBORenderer() override;

    void setFilter(FilterType type);

    void setCameraImage(const QImage &image);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    // bool initShaders();
    bool initShaderProgram(FilterType type);  // 为每种滤镜创建着色器程序
    void initBuffers();
    void updateTexture();
    void updateShaderUniforms();  // 更新着色器 uniforms（如纹理尺寸）

    QOpenGLFramebufferObject *m_fbo = nullptr;
    // QOpenGLShaderProgram *m_program = nullptr;
    QOpenGLTexture *m_texture = nullptr;
    QImage m_cameraImage;

    // 多着色器程序管理：键为滤镜类型，值为对应的着色器程序
    QMap<FilterType, QOpenGLShaderProgram*> m_programs;
    FilterType m_currentFilter = ORIGINAL;  // 当前激活的滤镜

    unsigned int m_VAO, m_VBO;
    float m_vertices[20] = {
        // 位置          // 纹理坐标
        -1.0f, -1.0f,    0.0f, 1.0f,
        1.0f, -1.0f,    1.0f, 1.0f,
        1.0f,  1.0f,    1.0f, 0.0f,
        -1.0f,  1.0f,    0.0f, 0.0f
    };
};

#endif // FBO_RENDERER_H
