#ifndef LEONOPENGLWIDGET_H
#define LEONOPENGLWIDGET_H

#include <QOpenGLWidget>
#include <QOpenGLFunctions_3_3_Core>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QTimer>

class LeonOpenGlWidget : public QOpenGLWidget, QOpenGLFunctions_3_3_Core
{
    Q_OBJECT
public:
    explicit LeonOpenGlWidget(QWidget *parent = nullptr);

protected:
    virtual void initializeGL();
    virtual void resizeGL(int w, int h);
    virtual void paintGL();

public Q_SLOTS:
    void on_time();
private:
    // GLuint shaderProgram;
    GLuint vertexShader;
    GLuint fragmentShader;
    GLuint VAO, VBO, EBO;
    QOpenGLShaderProgram qOpenGLShaderProgram;

    QOpenGLTexture* qOpenGLTexture01 = nullptr;
    QOpenGLTexture* qOpenGLTexture02 = nullptr;
    QOpenGLTexture* textureEmoticon = nullptr;

    QTimer timer;
};

#endif // LEONOPENGLWIDGET_H
