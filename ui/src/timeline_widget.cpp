// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/ui/timeline_widget.hpp"

#include "vier/core/timeline.hpp"
#include "vier/media/wav.hpp"

#include <QColor>
#include <QKeyEvent>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QWheelEvent>
#include <algorithm>
#include <cmath>

namespace vier {
namespace {
QColor clipColor(const Clip& clip, const Track& track) {
    if (track.kind == TrackKind::Audio) return QColor(70, 130, 90);
    if (track.kind == TrackKind::Subtitle) return QColor(110, 90, 60);
    if (clip.nestedSequenceId.size()) return QColor(90, 70, 150);
    return QColor(70, 110, 170);
}
Us clampUs(Us v) { return std::max<Us>(0, v); }
}

TimelineWidget::TimelineWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setFocusPolicy(Qt::StrongFocus);
    setMinimumHeight(180);
}

void TimelineWidget::attach(Project* project, History* history, IDecoder* decoder) {
    project_ = project;
    history_ = history;
    decoder_ = decoder;
    update();
}

void TimelineWidget::setPixelsPerSecond(double p) {
    pxPerSecond_ = std::max(2.0, p);
    update();
}
void TimelineWidget::fitToWidth() {
    const Sequence* seq = sequence();
    if (!seq || seq->durationUs() == 0) return;
    double avail = std::max(50, width() - headerWidth_);
    pxPerSecond_ = std::max(2.0, avail / usToSeconds(seq->durationUs()));
    update();
}

int TimelineWidget::trackRowHeight(const Track& track) const {
    if (track.heightPx > 0) return track.heightPx;
    switch (track.kind) {
        case TrackKind::Video: return 44;
        case TrackKind::Audio: return 36;
        case TrackKind::Subtitle: return 28;
    }
    return 36;
}
int TimelineWidget::trackRowY(int trackIndex) const {
    const Sequence* seq = sequence();
    int y = rulerHeight_;
    if (!seq) return y;
    for (int i = 0; i < trackIndex && i < static_cast<int>(seq->tracks.size()); ++i)
        y += trackRowHeight(seq->tracks[static_cast<std::size_t>(i)]);
    return y - scrollY_;
}
int TimelineWidget::timeToX(Us us) const { return headerWidth_ + static_cast<int>(usToSeconds(us) * pxPerSecond_); }
Us TimelineWidget::xToTime(int x) const {
    return secondsToUs(std::max(0.0, (x - headerWidth_) / pxPerSecond_));
}

int TimelineWidget::trackAtPoint(const QPoint& pos, int* trackIndexOut) const {
    const Sequence* seq = sequence();
    if (!seq) return -1;
    int y = rulerHeight_ - scrollY_;
    for (int i = 0; i < static_cast<int>(seq->tracks.size()); ++i) {
        int h = trackRowHeight(seq->tracks[static_cast<std::size_t>(i)]);
        if (pos.y() >= y && pos.y() < y + h) {
            if (trackIndexOut) *trackIndexOut = i;
            return i;
        }
        y += h;
    }
    return -1;
}

void TimelineWidget::beginEdit(const QString&) {}
void TimelineWidget::endEdit() {}
void TimelineWidget::pushUndo(const std::string&) {}

namespace {
QRect headerButtonRect(int x, int y) { return QRect(x, y + 5, 18, 18); }
}

// Paint ---------------------------------------------------------------------
void TimelineWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(30, 30, 34));
    const Sequence* seq = sequence();
    if (!seq) {
        p.setPen(QColor(140, 140, 150));
        p.drawText(rect(), Qt::AlignCenter, tr("No sequence"));
        return;
    }
    // Ruler.
    p.fillRect(0, 0, width(), rulerHeight_, QColor(42, 42, 48));
    p.setPen(QColor(170, 170, 180));
    p.setFont(QFont("monospace", 8));
    double stepSec = pxPerSecond_ > 200 ? 0.25 : (pxPerSecond_ > 80 ? 1.0 : (pxPerSecond_ > 30 ? 5.0 : 10.0));
    for (double t = 0; t < usToSeconds(seq->durationUs()) + stepSec; t += stepSec) {
        int x = timeToX(secondsToUs(t));
        if (x > width()) break;
        p.drawLine(x, rulerHeight_ - 6, x, rulerHeight_);
        if (pxPerSecond_ > 40)
            p.drawText(x + 3, rulerHeight_ - 9, formatTimecode(secondsToUs(t), seq->fps).c_str());
    }
    // In/out shading.
    if (seq->inPoint && seq->outPoint) {
        p.fillRect(timeToX(*seq->inPoint), 0, timeToX(*seq->outPoint) - timeToX(*seq->inPoint), rulerHeight_, QColor(70, 120, 200, 90));
    }
    // Markers.
    for (const auto& m : seq->markers) {
        int x = timeToX(m.timeUs);
        p.setPen(QColor(m.color.c_str()));
        p.setBrush(QColor(m.color.c_str()));
        QPolygon tri;
        tri << QPoint(x, rulerHeight_ - 12) << QPoint(x - 5, rulerHeight_ - 2) << QPoint(x + 5, rulerHeight_ - 2);
        p.drawPolygon(tri);
    }

    // Track headers + lanes.
    seq = sequence();
    int y = trackRowY(0);
    for (int ti = 0; ti < static_cast<int>(seq->tracks.size()); ++ti) {
        const Track& track = seq->tracks[static_cast<std::size_t>(ti)];
        int h = trackRowHeight(track);
        if (y + h < rulerHeight_ || y > height()) { y += h; continue; }
        p.fillRect(0, y, headerWidth_, h, ti % 2 ? QColor(38, 38, 44) : QColor(44, 44, 52));
        p.fillRect(headerWidth_, y, width() - headerWidth_, h, QColor(36, 36, 40));
        p.setPen(QColor(210, 210, 220));
        p.drawText(8, y + h / 2 - 2, QString::fromStdString(track.name));
        // Buttons: L M S H
        const char* labels[4] = {"L", "M", "S", "H"};
        bool state[4] = {track.locked, track.muted, track.solo, track.hidden};
        for (int b = 0; b < 4; ++b) {
            QRect r = headerButtonRect(headerWidth_ - 84 + b * 20, y);
            p.setBrush(state[b] ? QColor(200, 90, 60) : QColor(70, 70, 80));
            p.setPen(QColor(200, 200, 200));
            p.drawRoundedRect(r, 3, 3);
            p.setPen(Qt::white);
            p.drawText(r, Qt::AlignCenter, labels[b]);
        }
        p.setPen(QColor(90, 90, 100));
        p.drawLine(0, y + h, width(), y + h);
        y += h;
    }

    // Clips.
    y = trackRowY(0);
    for (int ti = 0; ti < static_cast<int>(seq->tracks.size()); ++ti) {
        const Track& track = seq->tracks[static_cast<std::size_t>(ti)];
        int h = trackRowHeight(track);
        auto clips = seq->clipsOnTrack(track.id);
        for (const Clip* clip : clips) {
            int x0 = timeToX(clip->startUs);
            int x1 = timeToX(clip->endUs());
            if (x1 < headerWidth_ || x0 > width()) continue;
            QRect r(x0, y + 3, std::max(2, x1 - x0), h - 6);
            bool selected = std::find(selected_.begin(), selected_.end(), clip->id) != selected_.end();
            QColor base = track.locked ? QColor(80, 80, 85) : clipColor(*clip, track);
            p.setBrush(base);
            p.setPen(selected ? QPen(Qt::yellow, 2) : QPen(QColor(20, 20, 24), 1));
            p.drawRoundedRect(r, 4, 4);
            p.setPen(QColor(255, 255, 255));
            QString label = QString::fromStdString(clip->name);
            if (label.isEmpty() && !clip->assetId.empty()) {
                if (const MediaAsset* a = project_->findAsset(clip->assetId)) label = QString::fromStdString(a->name);
            }
            if (r.width() > 40) p.drawText(r.adjusted(6, 0, -4, 0), Qt::AlignLeft | Qt::AlignVCenter, label);
            // Audio waveform overlay.
            if (track.kind == TrackKind::Audio && decoder_ && !clip->assetId.empty()) {
                auto it = waveformCache_.find(clip->assetId);
                if (it == waveformCache_.end()) {
                    const MediaAsset* asset = project_->findAsset(clip->assetId);
                    std::vector<Peak> peaks;
                    if (asset) peaks = waveformForAsset(*asset, *decoder_, 256);
                    it = waveformCache_.emplace(clip->assetId, std::move(peaks)).first;
                }
                if (!it->second.empty()) {
                    p.setPen(QColor(180, 255, 200, 200));
                    double srcStart = usToSeconds(clip->sourceInUs);
                    double srcDur = usToSeconds(clip->sourceDurationUs());
                    int midY = r.center().y();
                    for (int x = x0; x < x1 && x < width(); ++x) {
                        double frac = srcDur > 0 ? (x - x0) / static_cast<double>(std::max(1, x1 - x0)) : 0;
                        double srcT = srcStart + frac * srcDur;
                        double assetDur = 0;
                        if (const MediaAsset* a = project_->findAsset(clip->assetId)) assetDur = usToSeconds(a->durationUs);
                        std::size_t idx = 0;
                        if (assetDur > 0) idx = static_cast<std::size_t>(srcT / assetDur * static_cast<double>(it->second.size()));
                        if (idx >= it->second.size()) idx = it->second.size() - 1;
                        const Peak& pk = it->second[idx];
                        int yTop = midY - static_cast<int>(pk.max * (h / 2 - 6));
                        int yBot = midY - static_cast<int>(pk.min * (h / 2 - 6));
                        p.drawLine(x, yTop, x, std::max(yTop, yBot));
                    }
                }
            }
            // Trim handles.
            p.fillRect(r.left(), r.top(), 5, r.height(), QColor(255, 255, 255, 90));
            p.fillRect(r.right() - 5, r.top(), 5, r.height(), QColor(255, 255, 255, 90));
        }
        y += h;
    }

    // Playhead.
    int px = timeToX(playheadUs_);
    p.setPen(QPen(QColor(230, 60, 60), 2));
    p.drawLine(px, 0, px, height());
    p.setBrush(QColor(230, 60, 60));
    QPolygon head;
    head << QPoint(px - 6, 0) << QPoint(px + 6, 0) << QPoint(px, 10);
    p.drawPolygon(head);
}

// Mouse ---------------------------------------------------------------------
void TimelineWidget::mousePressEvent(QMouseEvent* event) {
    const Sequence* cseq = sequence();
    if (!project_ || !cseq) return;
    setFocus();
    shiftHeld_ = event->modifiers() & Qt::ShiftModifier;
    // Header buttons.
    int ti = -1;
    int trackIdx = trackAtPoint(event->pos(), &ti);
    Sequence* seq = sequence();
    if (trackIdx >= 0 && event->pos().x() < headerWidth_ && seq) {
        Track& track = seq->tracks[static_cast<std::size_t>(trackIdx)];
        int y = trackRowY(trackIdx);
        for (int b = 0; b < 4; ++b) {
            if (headerButtonRect(headerWidth_ - 84 + b * 20, y).contains(event->pos())) {
                Sequence before = *seq;
                if (b == 0) track.locked = !track.locked;
                else if (b == 1) track.muted = !track.muted;
                else if (b == 2) track.solo = !track.solo;
                else track.hidden = !track.hidden;
                Sequence after = *seq;
                if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "track toggle", before, after));
                emit sequenceEdited();
                update();
                return;
            }
        }
    }
    // Ruler scrub.
    if (event->pos().y() < rulerHeight_) {
        dragKind_ = DragKind::Scrub;
        dragging_ = true;
        Us t = xToTime(event->pos().x());
        playheadUs_ = t;
        emit seekRequested(static_cast<qint64>(t));
        update();
        return;
    }
    if (trackIdx < 0 || !seq) return;
    const Track& track = seq->tracks[static_cast<std::size_t>(trackIdx)];
    Us t = xToTime(event->pos().x());
    const Clip* hit = seq->clipAt(track.id, t);
    if (!hit) {
        if (!(event->modifiers() & Qt::ControlModifier)) { selected_.clear(); emit selectionChanged(); }
        playheadUs_ = t;
        emit seekRequested(static_cast<qint64>(t));
        update();
        return;
    }
    std::string clipId = hit->id;
    if (toolMode_ == ToolMode::Razor) {
        Sequence before = *seq;
        std::string right = timeline::splitClip(*seq, clipId, t, *project_);
        if (!right.empty()) {
            Sequence after = *seq;
            if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "split clip", before, after));
            selected_ = {clipId, right};
            emit selectionChanged();
            emit sequenceEdited();
        }
        update();
        return;
    }
    bool alreadySelected = std::find(selected_.begin(), selected_.end(), clipId) != selected_.end();
    if (!alreadySelected) {
        if (!(event->modifiers() & Qt::ControlModifier)) selected_.clear();
        selected_.push_back(clipId);
        emit selectionChanged();
    }
    // Determine drag kind by edge proximity + tool mode.
    int x0 = timeToX(hit->startUs);
    int x1 = timeToX(hit->endUs());
    if (toolMode_ == ToolMode::RippleTrim || event->pos().x() - x0 < 8) dragKind_ = DragKind::TrimHead;
    else if (event->pos().x() - x0 < 8) dragKind_ = DragKind::TrimHead;
    else if (x1 - event->pos().x() < 8) dragKind_ = DragKind::TrimTail;
    else dragKind_ = DragKind::Move;
    if (toolMode_ == ToolMode::Roll) dragKind_ = (event->pos().x() - x0 < (x1 - x0) / 2) ? DragKind::TrimHead : DragKind::TrimTail;
    beforeDrag_ = *seq;
    editActive_ = true;
    dragging_ = true;
    dragClipId_ = clipId;
    dragStartX_ = event->pos().x();
    dragStartUs_ = t;
    update();
}

void TimelineWidget::mouseMoveEvent(QMouseEvent* event) {
    Sequence* seq = sequence();
    if (!seq || !dragging_) return;
    if (dragKind_ == DragKind::Scrub) {
        Us t = xToTime(event->pos().x());
        playheadUs_ = t;
        emit seekRequested(static_cast<qint64>(t));
        return;
    }
    // Live edit on a copy restored from beforeDrag_ each move (idempotent drags).
    *seq = beforeDrag_;
    Us t = xToTime(event->pos().x());
    Us delta = t - dragStartUs_;
    Rational fps = seq->fps;
    (void)fps;
    const MediaAsset* asset = nullptr;
    const Clip* clip = seq->findClip(dragClipId_);
    if (clip && !clip->assetId.empty()) asset = project_->findAsset(clip->assetId);
    Us srcDur = asset ? asset->durationUs : 0;
    switch (toolMode_) {
        case ToolMode::Slip:
            timeline::trimClip(*seq, dragClipId_, timeline::TrimEdge::Tail, delta, timeline::TrimMode::Slip, srcDur, seq->fps);
            break;
        case ToolMode::Slide:
            timeline::slideClip(*seq, dragClipId_, delta, srcDur);
            break;
        case ToolMode::Roll:
            if (dragKind_ == DragKind::TrimHead) timeline::trimClip(*seq, dragClipId_, timeline::TrimEdge::Head, delta, timeline::TrimMode::Roll, srcDur, seq->fps);
            else timeline::rollEdit(*seq, dragClipId_, delta, srcDur);
            break;
        case ToolMode::RippleTrim: {
            auto edge = dragKind_ == DragKind::TrimHead ? timeline::TrimEdge::Head : timeline::TrimEdge::Tail;
            timeline::trimClip(*seq, dragClipId_, edge, delta, timeline::TrimMode::Ripple, srcDur, seq->fps);
            break;
        }
        default:
            if (dragKind_ == DragKind::TrimHead)
                timeline::trimClip(*seq, dragClipId_, timeline::TrimEdge::Head, delta, timeline::TrimMode::Overwrite, srcDur, seq->fps);
            else if (dragKind_ == DragKind::TrimTail)
                timeline::trimClip(*seq, dragClipId_, timeline::TrimEdge::Tail, delta, timeline::TrimMode::Overwrite, srcDur, seq->fps);
            else {
                const Clip* cur = seq->findClip(dragClipId_);
                if (cur) {
                    Us newStart = clampUs(cur->startUs + delta);
                    if (snapEnabled_) newStart = timeline::snappedTime(*seq, newStart, dragClipId_, 150000);
                    timeline::moveClip(*seq, dragClipId_, newStart);
                }
            }
            break;
    }
    update();
}

void TimelineWidget::mouseReleaseEvent(QMouseEvent* event) {
    (void)event;
    if (!dragging_) return;
    dragging_ = false;
    if (editActive_ && dragKind_ != DragKind::Scrub && dragKind_ != DragKind::None) {
        Sequence* seq = sequence();
        if (seq && history_) {
            Sequence after = *seq;
            // Skip no-op drags.
            bool changed = after.clips.size() != beforeDrag_.clips.size();
            if (!changed) {
                for (std::size_t i = 0; i < after.clips.size(); ++i) {
                    if (after.clips[i].startUs != beforeDrag_.clips[i].startUs ||
                        after.clips[i].durationUs != beforeDrag_.clips[i].durationUs ||
                        after.clips[i].sourceInUs != beforeDrag_.clips[i].sourceInUs) { changed = true; break; }
                }
            }
            const char* names[] = {"edit", "move clip", "trim head", "trim tail", "scrub"};
            if (changed)
                history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, names[static_cast<int>(dragKind_)], beforeDrag_, after));
            emit sequenceEdited();
        }
    }
    editActive_ = false;
    dragKind_ = DragKind::None;
    update();
}

void TimelineWidget::wheelEvent(QWheelEvent* event) {
    if (event->modifiers() & Qt::ControlModifier) {
        double factor = event->angleDelta().y() > 0 ? 1.2 : 0.8333;
        setPixelsPerSecond(pxPerSecond_ * factor);
    } else {
        scrollY_ = std::max(0, scrollY_ - event->angleDelta().y() / 4);
        update();
    }
    event->accept();
}

void TimelineWidget::keyPressEvent(QKeyEvent* event) { QWidget::keyPressEvent(event); }

// Actions -------------------------------------------------------------------
void TimelineWidget::splitSelectedAtPlayhead() {
    Sequence* seq = sequence();
    if (!seq || !project_) return;
    Sequence before = *seq;
    bool any = false;
    for (const auto& id : selected_)
        if (!timeline::splitClip(*seq, id, playheadUs_, *project_).empty()) any = true;
    if (any) {
        Sequence after = *seq;
        if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "split clip", before, after));
        emit sequenceEdited();
    }
    update();
}

void TimelineWidget::deleteSelectedRipple() {
    Sequence* seq = sequence();
    if (!seq || !project_) return;
    Sequence before = *seq;
    bool any = false;
    // Delete right-to-left so offsets stay valid.
    std::vector<std::string> ids = selected_;
    std::sort(ids.begin(), ids.end(), [&](const std::string& a, const std::string& b) {
        const Clip* ca = seq->findClip(a);
        const Clip* cb = seq->findClip(b);
        return (ca ? ca->startUs : 0) > (cb ? cb->startUs : 0);
    });
    for (const auto& id : ids) any = timeline::rippleDelete(*seq, id) || any;
    if (any) {
        selected_.clear();
        Sequence after = *seq;
        if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "ripple delete", before, after));
        emit selectionChanged();
        emit sequenceEdited();
    }
    update();
}

void TimelineWidget::duplicateSelected() {
    Sequence* seq = sequence();
    if (!seq || !project_) return;
    Sequence before = *seq;
    auto copies = copySelected();
    auto ids = timeline::pasteClips(*seq, copies, playheadUs_, *project_);
    if (!ids.empty()) {
        selected_ = ids;
        Sequence after = *seq;
        if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "duplicate clips", before, after));
        emit selectionChanged();
        emit sequenceEdited();
    }
    update();
}

std::vector<Clip> TimelineWidget::copySelected() const {
    const Sequence* seq = sequence();
    if (!seq) return {};
    return timeline::copyClips(*seq, selected_);
}

void TimelineWidget::pasteClips(const std::vector<Clip>& clips, Us atUs) {
    Sequence* seq = sequence();
    if (!seq || !project_) return;
    Sequence before = *seq;
    auto ids = timeline::pasteClips(*seq, clips, atUs, *project_);
    if (!ids.empty()) {
        selected_ = ids;
        Sequence after = *seq;
        if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "paste clips", before, after));
        emit selectionChanged();
        emit sequenceEdited();
    }
    update();
}

void TimelineWidget::addMarkerAtPlayhead() {
    Sequence* seq = sequence();
    if (!seq || !project_) return;
    Sequence before = *seq;
    if (!timeline::addMarker(*seq, playheadUs_, "Marker", *project_).empty()) {
        Sequence after = *seq;
        if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "add marker", before, after));
        emit sequenceEdited();
    }
    update();
}

} // namespace vier
