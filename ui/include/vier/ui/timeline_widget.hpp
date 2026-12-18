// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/commands.hpp"
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"

#include <QWidget>
#include <map>
#include <vector>

namespace vier {

enum class ToolMode { Select, RippleTrim, Roll, Slip, Slide, Razor };

class TimelineWidget : public QWidget {
    Q_OBJECT
public:
    explicit TimelineWidget(QWidget* parent = nullptr);
    void attach(Project* project, History* history, IDecoder* decoder);
    void setPlayheadUs(Us us) { playheadUs_ = us; update(); }
    Us playheadUs() const { return playheadUs_; }
    void setToolMode(ToolMode mode) { toolMode_ = mode; update(); }
    ToolMode toolMode() const { return toolMode_; }
    void setSnapEnabled(bool on) { snapEnabled_ = on; }
    bool snapEnabled() const { return snapEnabled_; }
    std::vector<std::string> selectedClipIds() const { return selected_; }
    void clearSelection() { selected_.clear(); update(); }
    double pixelsPerSecond() const { return pxPerSecond_; }
    void setPixelsPerSecond(double p);
    void fitToWidth();
    // Editing actions used by shortcuts/menus (all routed through History).
    void splitSelectedAtPlayhead();
    void deleteSelectedRipple();
    void duplicateSelected();
    std::vector<Clip> copySelected() const;
    void pasteClips(const std::vector<Clip>& clips, Us atUs);
    void addMarkerAtPlayhead();
signals:
    void seekRequested(qint64 us);
    void selectionChanged();
    void sequenceEdited();
protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    QSize sizeHint() const override { return QSize(900, 260); }
private:
    Sequence* sequence() { return project_ ? project_->activeSequence() : nullptr; }
    const Sequence* sequence() const { return project_ ? project_->activeSequence() : nullptr; }
    int trackRowY(int trackIndex) const;
    int trackRowHeight(const Track& track) const;
    int trackAtPoint(const QPoint& pos, int* trackIndexOut) const;
    Us xToTime(int x) const;
    int timeToX(Us us) const;
    void beginEdit(const QString& name);
    void endEdit();
    void pushUndo(const std::string& name);
    template <typename Fn> void applyEdit(const std::string& name, Fn&& fn) {
        (void)fn;
    }
    Project* project_ = nullptr;
    History* history_ = nullptr;
    IDecoder* decoder_ = nullptr;
    Us playheadUs_ = 0;
    ToolMode toolMode_ = ToolMode::Select;
    bool snapEnabled_ = true;
    double pxPerSecond_ = 120.0;
    int headerWidth_ = 190;
    int rulerHeight_ = 28;
    int scrollY_ = 0;
    std::vector<std::string> selected_;
    // Drag state.
    bool dragging_ = false;
    enum class DragKind { None, Move, TrimHead, TrimTail, Scrub } dragKind_ = DragKind::None;
    std::string dragClipId_;
    int dragStartX_ = 0;
    Us dragStartUs_ = 0;
    Sequence beforeDrag_;
    bool editActive_ = false;
    std::string editName_;
    // Waveform cache per asset id.
    std::map<std::string, std::vector<Peak>> waveformCache_;
    bool shiftHeld_ = false;
};

} // namespace vier
