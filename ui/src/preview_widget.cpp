// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/ui/preview_widget.hpp"

#include <QMouseEvent>
#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QOpenGLTexture>
#include <QOpenGLVertexArrayObject>
#include <QPainter>

namespace vier {

PreviewWidget::PreviewWidget(QWidget* parent) : QOpenGLWidget(parent) {
    setMinimumSize(320, 180);
    setFocusPolicy(Qt::StrongFocus);
}

PreviewWidget::~PreviewWidget() = default;

void PreviewWidget::setFrame(const Frame& frame) {
    if (frame.empty()) {
        hasFrame_ = false;
        update();
        return;
    }
    image_ = QImage(frame.rgba.data(), frame.width, frame.height, frame.width * 4, QImage::Format_RGBA8888).copy();
    hasFrame_ = true;
    textureDirty_ = true;
    update();
}

void PreviewWidget::initializeGL() {
    program_ = new QOpenGLShaderProgram(this);
    const char* vert = R"(#version 330 core
layout(location = 0) in vec2 pos;
layout(location = 1) in vec2 uvIn;
out vec2 uv;
void main() { uv = uvIn; gl_Position = vec4(pos, 0.0, 1.0); })";
    const char* frag = R"(#version 330 core
uniform sampler2D tex;
in vec2 uv;
out vec4 color;
void main() { color = texture(tex, uv); })";
    bool ok = program_->addShaderFromSourceCode(QOpenGLShader::Vertex, vert) &&
              program_->addShaderFromSourceCode(QOpenGLShader::Fragment, frag) &&
              program_->link();
    if (!ok) {
        // Software/legacy GL: paintGL falls back to QPainter.
        delete program_;
        program_ = nullptr;
        return;
    }
    texture_ = new QOpenGLTexture(QOpenGLTexture::Target2D);
    texture_->setMinificationFilter(QOpenGLTexture::Linear);
    texture_->setMagnificationFilter(QOpenGLTexture::Linear);
    texture_->setWrapMode(QOpenGLTexture::ClampToEdge);
    vbo_ = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
    vao_ = new QOpenGLVertexArrayObject(this);
    vao_->bind();
    vbo_->create();
    vbo_->bind();
    // Two triangles covering the screen, uv origin bottom-left (GL convention).
    const float verts[] = {
        -1.f, -1.f, 0.f, 0.f,
        1.f, -1.f, 1.f, 0.f,
        -1.f, 1.f, 0.f, 1.f,
        1.f, -1.f, 1.f, 0.f,
        1.f, 1.f, 1.f, 1.f,
        -1.f, 1.f, 0.f, 1.f,
    };
    vbo_->allocate(verts, sizeof(verts));
    program_->enableAttributeArray(0);
    program_->setAttributeBuffer(0, GL_FLOAT, 0, 2, 4 * sizeof(float));
    program_->enableAttributeArray(1);
    program_->setAttributeBuffer(1, GL_FLOAT, 2 * sizeof(float), 2, 4 * sizeof(float));
    vbo_->release();
    vao_->release();
}

void PreviewWidget::resizeGL(int w, int h) { QOpenGLWidget::resizeGL(w, h); }

void PreviewWidget::paintGL() {
    if (!hasFrame_) {
        QPainter p(this);
        p.fillRect(rect(), QColor(18, 18, 22));
        p.setPen(QColor(120, 120, 130));
        p.drawText(rect(), Qt::AlignCenter, tr("No frame — import media and press Play"));
        return;
    }
    if (program_ && texture_) {
        // Flip vertically: QImage rows are top-down, GL uv origin is bottom-left.
        QImage flipped = image_.flipped(Qt::Vertical);
        if (textureDirty_) {
            texture_->setData(flipped);
            textureDirty_ = false;
        }
        program_->bind();
        texture_->bind();
        vao_->bind();
        glDrawArrays(GL_TRIANGLES, 0, 6);
        vao_->release();
        texture_->release();
        program_->release();
    } else {
        QPainter p(this);
        p.fillRect(rect(), QColor(0, 0, 0));
        QRect target = rect();
        // Letterbox-fit preserving aspect.
        double scale = std::min(static_cast<double>(target.width()) / image_.width(),
                                static_cast<double>(target.height()) / image_.height());
        int dw = static_cast<int>(image_.width() * scale);
        int dh = static_cast<int>(image_.height() * scale);
        QRect fit((target.width() - dw) / 2, (target.height() - dh) / 2, dw, dh);
        p.drawImage(fit, image_);
    }
    if (showSafeMargins_) {
        QPainter p(this);
        p.setPen(QPen(QColor(255, 255, 0, 160), 1, Qt::DashLine));
        // Action-safe (93.5%) and title-safe (90% / 80% conventions simplified).
        p.drawRect(rect().adjusted(width() * 0.032, height() * 0.032, -width() * 0.032, -height() * 0.032));
        p.setPen(QPen(QColor(0, 255, 255, 120), 1, Qt::DashLine));
        p.drawRect(rect().adjusted(width() * 0.05, height() * 0.05, -width() * 0.05, -height() * 0.05));
        p.setPen(QColor(255, 255, 255, 80));
        p.drawLine(width() / 2 - 8, height() / 2, width() / 2 + 8, height() / 2);
        p.drawLine(width() / 2, height() / 2 - 8, width() / 2, height() / 2 + 8);
    }
}

void PreviewWidget::mousePressEvent(QMouseEvent* event) {
    double px = rect().width() > 0 ? static_cast<double>(event->pos().x()) / rect().width() : 0;
    double py = rect().height() > 0 ? static_cast<double>(event->pos().y()) / rect().height() : 0;
    emit clicked(px, py);
    QWidget::mousePressEvent(event);
}

} // namespace vier
