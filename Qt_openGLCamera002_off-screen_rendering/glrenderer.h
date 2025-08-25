#ifndef GLRENDERER_H
#define GLRENDERER_H

#include <QOpenGLWidget>
#include <QOpenGLShaderProgram>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QOpenGLExtraFunctions>
#include <QImage>

class GLRenderer : public QOpenGLWidget
{
    Q_OBJECT
public:
    enum FilterType {
        FILTER_ORIGINAL,
        FILTER_GRAYSCALE,
        FILTER_INVERT,
        FILTER_SEPIA
    };

    explicit GLRenderer(QWidget *parent = nullptr);
    ~GLRenderer() override;

    void setImage(const QImage& image);
    void setFilter(FilterType type);

protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;

private:
    bool initShaders();
    void initBuffers();
    void initFBO();
    void updateTexture();
    void checkFramebufferStatus();

    // 指定的成员变量
    QOpenGLShaderProgram *program_ = nullptr;
    QOpenGLContext *openglContext_ = nullptr;
    // QOpenGLFunctions *opengl_V2_Functions_ = nullptr;
    QOpenGLExtraFunctions *opengl_V3_Functions_ = nullptr;
    GLuint nativeFBO_ = 0;           // 使用GLuint更合适，原GLenum可能笔误
    GLuint nativeFBOPreRender_ = 0;
    GLuint nativeTexture_ = 0;       // 使用GLuint更合适，原GLenum可能笔误

    // 其他成员变量
    QImage currentImage_;
    GLuint textureId_ = 0;
    GLuint vao_ = 0;
    GLuint vbo_ = 0;
    FilterType currentFilter_ = FILTER_ORIGINAL;
    bool initialized_ = false;

    // 顶点数据
    const float vertices_[20] = {
        // 位置          // 纹理坐标
        -1.0f, -1.0f,    0.0f, 1.0f,
        1.0f, -1.0f,    1.0f, 1.0f,
        1.0f,  1.0f,    1.0f, 0.0f,
        -1.0f,  1.0f,    0.0f, 0.0f
    };
};

#endif // GLRENDERER_H
