// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/media/frame.hpp"

#include <QOpenGLWidget>
#include <QImage>

class QOpenGLShaderProgram;
class QOpenGLTexture;
class QOpenGLBuffer;
class QOpenGLVertexArrayObject;

namespace vier {

// GPU preview: uploads the composited Frame as a texture and draws a
// fullscreen textured quad (OpenGL). Falls back to QPainter drawing if the
// shader program fails to link (software GL / remote desktop).
class PreviewWidget : public QOpenGLWidget {
    Q_OBJECT
public:
    explicit PreviewWidget(QWidget* parent = nullptr);
    ~PreviewWidget() override;
    void setFrame(const Frame& frame);
    void setSafeMargins(bool on) { showSafeMargins_ = on; update(); }
    bool safeMargins() const { return showSafeMargins_; }
    void setScopesImage(const QImage& img) { scopes_ = img; }
signals:
    void clicked(double proportionX, double proportionY);
protected:
    void initializeGL() override;
    void resizeGL(int w, int h) override;
    void paintGL() override;
    void mousePressEvent(QMouseEvent* event) override;
private:
    QImage image_;
    QImage scopes_;
    bool showSafeMargins_ = true;
    bool hasFrame_ = false;
    QOpenGLShaderProgram* program_ = nullptr;
    QOpenGLTexture* texture_ = nullptr;
    QOpenGLBuffer* vbo_ = nullptr;
    QOpenGLVertexArrayObject* vao_ = nullptr;
    bool textureDirty_ = true;
};

} // namespace vier
