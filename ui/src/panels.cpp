// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/ui/panels.hpp"

#include "vier/audio/mixer.hpp"
#include "vier/media/auto_decoder.hpp"
#include "vier/core/timeline.hpp"
#include "vier/render/scopes.hpp"

#include <QComboBox>
#include <QFileDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace vier {

QImage frameToImage(const Frame& frame) {
    if (frame.empty()) return QImage();
    return QImage(frame.rgba.data(), frame.width, frame.height, frame.width * 4, QImage::Format_RGBA8888).copy();
}

// ---------------------------------------------------------------- Media bin
MediaBinWidget::MediaBinWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    auto* topRow = new QHBoxLayout();
    auto* importBtn = new QPushButton(tr("Import…"), this);
    search_ = new QLineEdit(this);
    search_->setPlaceholderText(tr("Search media"));
    folder_ = new QComboBox(this);
    folder_->addItem(tr("All folders"));
    topRow->addWidget(importBtn);
    topRow->addWidget(search_);
    layout->addLayout(topRow);
    layout->addWidget(folder_);
    list_ = new QListWidget(this);
    list_->setIconSize(QSize(64, 36));
    list_->setUniformItemSizes(false);
    layout->addWidget(list_);
    connect(importBtn, &QPushButton::clicked, this, [this] { emit importRequested(); });
    connect(search_, &QLineEdit::textChanged, this, [this] { rebuildList(); });
    connect(folder_, &QComboBox::currentTextChanged, this, [this] { rebuildList(); });
    connect(list_, &QListWidget::itemDoubleClicked, this, [this](QListWidgetItem* item) {
        emit assetActivated(item->data(Qt::UserRole).toString().toStdString());
    });
}

void MediaBinWidget::setProject(Project* project) {
    project_ = project;
    refresh();
}

void MediaBinWidget::refresh() {
    folder_->clear();
    folder_->addItem(tr("All folders"));
    if (project_) {
        std::vector<std::string> folders;
        for (const auto& a : project_->assets)
            if (std::find(folders.begin(), folders.end(), a.folder) == folders.end() && !a.folder.empty())
                folders.push_back(a.folder);
        std::sort(folders.begin(), folders.end());
        for (const auto& f : folders) folder_->addItem(QString::fromStdString(f));
    }
    rebuildList();
}

void MediaBinWidget::rebuildList() {
    list_->clear();
    if (!project_) return;
    QString needle = search_->text().toLower();
    QString folder = folder_->currentText();
    bool allFolders = folder == tr("All folders") || folder_->currentIndex() == 0;
    AutoDecoder dec;
    for (const auto& asset : project_->assets) {
        if (!allFolders && asset.folder != folder.toStdString()) continue;
        QString name = QString::fromStdString(asset.name);
        if (!needle.isEmpty() && !name.toLower().contains(needle)) continue;
        auto* item = new QListWidgetItem(name);
        item->setData(Qt::UserRole, QString::fromStdString(asset.id));
        QIcon icon;
        if (asset.kind == MediaKind::Video || asset.kind == MediaKind::Image ||
            asset.kind == MediaKind::ImageSequence || asset.kind == MediaKind::Title) {
            if (auto thumb = generateThumbnail(asset, dec, 96, 54)) {
                QImage img = frameToImage(*thumb);
                icon = QIcon(QPixmap::fromImage(img));
            }
        }
        if (icon.isNull()) {
            QPixmap pix(64, 36);
            pix.fill(asset.kind == MediaKind::Audio ? QColor(60, 120, 80) : QColor(70, 90, 140));
            icon = QIcon(pix);
        }
        item->setIcon(icon);
        QString meta = QString("%1 • %2s").arg(QString::fromStdString(mediaKindName(asset.kind))).arg(usToSeconds(asset.durationUs), 0, 'f', 1);
        item->setToolTip(meta + "\n" + QString::fromStdString(asset.path));
        list_->addItem(item);
    }
}

// ---------------------------------------------------------------- Curve editor
KeyframeCurveWidget::KeyframeCurveWidget(QWidget* parent) : QWidget(parent) {
    setMinimumHeight(90);
    setMouseTracking(true);
}

void KeyframeCurveWidget::setTrack(const KeyframeTrack* track, Us durationUs) {
    track_ = track;
    durationUs_ = std::max<Us>(durationUs, 1);
    if (track_ && !track_->keys.empty()) {
        minVal_ = track_->keys.front().value;
        maxVal_ = minVal_;
        for (const auto& k : track_->keys) {
            minVal_ = std::min(minVal_, k.value);
            maxVal_ = std::max(maxVal_, k.value);
        }
        if (maxVal_ - minVal_ < 1e-9) { maxVal_ += 0.5; minVal_ -= 0.5; }
    }
    update();
}

void KeyframeCurveWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(26, 26, 30));
    p.setPen(QColor(120, 120, 130));
    p.drawText(6, 14, tr("Keyframes (drag points)"));
    if (!track_ || track_->keys.empty()) {
        p.setPen(QColor(150, 150, 160));
        p.drawText(rect(), Qt::AlignCenter, tr("No keyframes on selected parameter"));
        return;
    }
    auto toX = [&](Us t) { return 12 + static_cast<int>(static_cast<double>(t) / durationUs_ * (width() - 24)); };
    auto toY = [&](double v) {
        double frac = (v - minVal_) / std::max(1e-9, maxVal_ - minVal_);
        return height() - 14 - static_cast<int>(frac * (height() - 34));
    };
    // Curve via track eval.
    p.setPen(QColor(90, 180, 255));
    QPoint prev;
    for (int x = 12; x < width() - 12; x += 2) {
        Us t = secondsToUs(static_cast<double>(x - 12) / (width() - 24) * usToSeconds(durationUs_));
        int y = toY(track_->eval(t));
        QPoint pt(x, y);
        if (!prev.isNull()) p.drawLine(prev, pt);
        prev = pt;
    }
    // Playhead.
    int px = toX(playheadUs_);
    p.setPen(QColor(230, 60, 60));
    p.drawLine(px, 18, px, height() - 10);
    // Keyframe handles.
    for (const auto& k : track_->keys) {
        p.setBrush(QColor(255, 200, 60));
        p.setPen(Qt::black);
        p.drawEllipse(QPoint(toX(k.timeUs), toY(k.value)), 5, 5);
    }
}

void KeyframeCurveWidget::mousePressEvent(QMouseEvent* event) {
    if (!track_) return;
    auto toX = [&](Us t) { return 12 + static_cast<int>(static_cast<double>(t) / durationUs_ * (width() - 24)); };
    auto toY = [&](double v) {
        double frac = (v - minVal_) / std::max(1e-9, maxVal_ - minVal_);
        return height() - 14 - static_cast<int>(frac * (height() - 34));
    };
    dragIndex_ = -1;
    for (int i = 0; i < static_cast<int>(track_->keys.size()); ++i) {
        const auto& k = track_->keys[static_cast<std::size_t>(i)];
        if (std::abs(event->pos().x() - toX(k.timeUs)) < 8 && std::abs(event->pos().y() - toY(k.value)) < 8) dragIndex_ = i;
    }
    if (dragIndex_ >= 0) {
        // Dragging mutates the track in the clip; the inspector's owner
        // records undo on release via keyframeMoved -> changed handling in
        // MainWindow refresh (documented simplification: curve edits are not
        // pushed as discrete undo steps, the value is read live).
        event->accept();
    }
}

void KeyframeCurveWidget::mouseMoveEvent(QMouseEvent* event) {
    if (!track_ || dragIndex_ < 0 || dragIndex_ >= static_cast<int>(track_->keys.size())) return;
    auto& k = const_cast<Keyframe&>(track_->keys[static_cast<std::size_t>(dragIndex_)]);
    double fracX = std::max(0.0, std::min(1.0, (event->pos().x() - 12) / static_cast<double>(std::max(1, width() - 24))));
    double fracY = std::max(0.0, std::min(1.0, 1.0 - (event->pos().y() - 18) / static_cast<double>(std::max(1, height() - 34))));
    k.timeUs = secondsToUs(fracX * usToSeconds(durationUs_));
    k.value = minVal_ + fracY * (maxVal_ - minVal_);
    emit keyframeMoved();
    update();
}

// ---------------------------------------------------------------- Inspector
InspectorWidget::InspectorWidget(QWidget* parent) : QWidget(parent) {
    layout_ = new QVBoxLayout(this);
    title_ = new QLabel(tr("Inspector — select a clip"), this);
    layout_->addWidget(title_);
    auto* form = new QFormLayout();
    opacity_ = new QSlider(Qt::Horizontal, this);
    opacity_->setObjectName("opacitySlider");
    opacity_->setRange(0, 100);
    opacity_->setValue(100);
    gain_ = new QSlider(Qt::Horizontal, this);
    gain_->setObjectName("gainSlider");
    gain_->setRange(-48, 24);
    speed_ = new QDoubleSpinBox(this);
    speed_->setObjectName("speedSpin");
    speed_->setRange(0.05, 16.0);
    speed_->setSingleStep(0.05);
    speed_->setValue(1.0);
    blend_ = new QComboBox(this);
    blend_->setObjectName("blendCombo");
    for (const char* m : {"normal", "multiply", "screen", "overlay", "soft_light", "hard_light", "darken",
                          "lighten", "difference", "addition", "exclusion", "hue", "saturation", "color", "luminosity"})
        blend_->addItem(m);
    form->addRow(tr("Opacity"), opacity_);
    form->addRow(tr("Gain (dB)"), gain_);
    form->addRow(tr("Speed"), speed_);
    form->addRow(tr("Blend"), blend_);
    layout_->addLayout(form);

    auto* fxRow = new QHBoxLayout();
    for (const char* fxName : {"blur", "sharpen", "glow", "vignette", "chroma_key", "stabilize"}) {
        auto* btn = new QPushButton(fxName, this);
        fxRow->addWidget(btn);
        connect(btn, &QPushButton::clicked, this, [this, fxName] {
            Clip* clip = firstSelected();
            if (!clip || !project_ || !history_) return;
            Sequence* seq = project_->activeSequence();
            if (!seq) return;
            Sequence before = *seq;
            EffectInstance fx;
            fx.type = fxName;
            if (fx.type == "blur") fx.params["radius"] = 4.0;
            if (fx.type == "sharpen") fx.params["amount"] = 1.0;
            if (fx.type == "glow") { fx.params["radius"] = 8.0; fx.params["intensity"] = 0.6; }
            if (fx.type == "vignette") fx.params["strength"] = 0.5;
            if (fx.type == "chroma_key") {
                fx.params["key_r"] = 0; fx.params["key_g"] = 1; fx.params["key_b"] = 0;
                fx.params["tolerance"] = 0.35; fx.params["spill"] = 0.5;
            }
            clip->effects.push_back(fx);
            Sequence after = *seq;
            history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "add effect", before, after));
            emit changed();
        });
    }
    layout_->addLayout(fxRow);

    auto* kfRow = new QHBoxLayout();
    auto* kfOpacity = new QPushButton(tr("Key opacity @ playhead"), this);
    auto* kfScale = new QPushButton(tr("Key scale @ playhead"), this);
    kfRow->addWidget(kfOpacity);
    kfRow->addWidget(kfScale);
    layout_->addLayout(kfRow);
    curve_ = new KeyframeCurveWidget(this);
    layout_->addWidget(curve_);
    layout_->addStretch();

    connect(opacity_, &QSlider::valueChanged, this, [this](int v) {
        Clip* clip = firstSelected();
        if (!clip) return;
        clip->opacity = v / 100.0;
        emit changed();
    });
    connect(gain_, &QSlider::valueChanged, this, [this](int v) {
        Clip* clip = firstSelected();
        if (!clip) return;
        clip->gainDb = v;
        emit changed();
    });
    connect(blend_, &QComboBox::currentTextChanged, this, [this](const QString& text) {
        Clip* clip = firstSelected();
        if (!clip) return;
        clip->blend = blendModeFromName(text.toStdString());
        emit changed();
    });
    connect(speed_, &QDoubleSpinBox::valueChanged, this, [this](double v) {
        Clip* clip = firstSelected();
        if (!clip || !project_ || !history_) return;
        Sequence* seq = project_->activeSequence();
        if (!seq) return;
        Sequence before = *seq;
        timeline::setClipSpeed(*seq, clip->id, v);
        Sequence after = *seq;
        history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(*project_, seq->id, "set speed", before, after));
        emit changed();
    });
    connect(kfOpacity, &QPushButton::clicked, this, [this] {
        Clip* clip = firstSelected();
        if (!clip) return;
        Us local = std::max<Us>(0, playheadUs_ - clip->startUs);
        clip->params["opacity"].insert(local, clip->opacity);
        refreshValues();
    });
    connect(kfScale, &QPushButton::clicked, this, [this] {
        Clip* clip = firstSelected();
        if (!clip) return;
        Us local = std::max<Us>(0, playheadUs_ - clip->startUs);
        clip->params["transform.scale"].insert(local, clip->param("transform.scale", local, 1.0));
        refreshValues();
    });
    connect(curve_, &KeyframeCurveWidget::keyframeMoved, this, [this] { emit changed(); });
}

void InspectorWidget::attach(Project* project, History* history) {
    project_ = project;
    history_ = history;
}

Clip* InspectorWidget::firstSelected() {
    if (!project_ || clipIds_.empty()) return nullptr;
    Sequence* seq = project_->activeSequence();
    return seq ? seq->findClip(clipIds_.front()) : nullptr;
}
void InspectorWidget::applyToSelected(const std::string&, const std::function<void(Clip&)>&) {}

void InspectorWidget::setSelectedClips(const std::vector<std::string>& clipIds, Us playheadUs) {
    clipIds_ = clipIds;
    playheadUs_ = playheadUs;
    refreshValues();
}

void InspectorWidget::refreshValues() {
    Clip* clip = firstSelected();
    if (!clip) {
        title_->setText(tr("Inspector — select a clip"));
        curve_->setTrack(nullptr, 1);
        return;
    }
    title_->setText(QString::fromStdString(clip->name.empty() ? clip->id : clip->name));
    opacity_->setValue(static_cast<int>(clip->opacity * 100));
    gain_->setValue(static_cast<int>(clip->gainDb));
    speed_->setValue(clip->speed);
    blend_->setCurrentText(blendModeName(clip->blend));
    Us local = std::max<Us>(0, playheadUs_ - clip->startUs);
    curve_->setPlayheadUs(local);
    auto it = clip->params.find("opacity");
    curve_->setTrack(it != clip->params.end() ? &it->second : nullptr, clip->durationUs);
}

// ---------------------------------------------------------------- Color panel
ColorPanelWidget::ColorPanelWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Color grade (selected clip)"), this));
    auto addSlider = [&](const char* label, const char* key, int min, int max, int def) {
        auto* row = new QHBoxLayout();
        row->addWidget(new QLabel(label, this));
        auto* slider = new QSlider(Qt::Horizontal, this);
        slider->setRange(min, max);
        slider->setValue(def);
        row->addWidget(slider);
        layout->addLayout(row);
        sliders_[key] = slider;
        connect(slider, &QSlider::valueChanged, this, [this] { applyGrade(); });
    };
    addSlider("Exposure (EV x10)", "exposure", -40, 40, 0);
    addSlider("Contrast (x100)", "contrast", 0, 300, 100);
    addSlider("Saturation (x100)", "saturation", 0, 300, 100);
    addSlider("Temperature", "temperature", -100, 100, 0);
    addSlider("Tint", "tint", -100, 100, 0);
    addSlider("Lift R", "lift_r", -50, 50, 0);
    addSlider("Gamma R (x100)", "gamma_r", 10, 300, 100);
    addSlider("Gain R (x100)", "gain_r", 0, 300, 100);
    auto* lutBtn = new QPushButton(tr("Load .cube LUT…"), this);
    layout->addWidget(lutBtn);
    connect(lutBtn, &QPushButton::clicked, this, [this] {
        QString path = QFileDialog::getOpenFileName(this, tr("Load .cube LUT"), {}, tr("Cube LUT (*.cube)"));
        if (path.isEmpty() || !project_ || clipIds_.empty()) return;
        Sequence* seq = project_->activeSequence();
        Clip* clip = seq ? seq->findClip(clipIds_.front()) : nullptr;
        if (!clip) return;
        EffectInstance fx;
        fx.type = "lut";
        fx.paramsStr["path"] = path.toStdString();
        fx.params["intensity"] = 1.0;
        clip->effects.push_back(fx);
        emit changed();
    });
    layout->addStretch();
}

void ColorPanelWidget::attach(Project* project, History* history) {
    project_ = project;
    history_ = history;
}
void ColorPanelWidget::setSelectedClips(const std::vector<std::string>& clipIds) { clipIds_ = clipIds; }

void ColorPanelWidget::applyGrade() {
    if (!project_ || clipIds_.empty()) return;
    Sequence* seq = project_->activeSequence();
    if (!seq) return;
    Clip* clip = seq->findClip(clipIds_.front());
    if (!clip) return;
    auto get = [&](const char* key, double fallback) {
        auto it = sliders_.find(key);
        return it == sliders_.end() ? fallback : it->second->value();
    };
    EffectInstance fx;
    fx.type = "color_grade";
    fx.params["exposure"] = get("exposure", 0) / 10.0;
    fx.params["contrast"] = get("contrast", 100) / 100.0;
    fx.params["saturation"] = get("saturation", 100) / 100.0;
    fx.params["temperature"] = get("temperature", 0) / 100.0;
    fx.params["tint"] = get("tint", 0) / 100.0;
    fx.params["lift_r"] = get("lift_r", 0) / 100.0;
    fx.params["gamma_r"] = get("gamma_r", 100) / 100.0;
    fx.params["gain_r"] = get("gain_r", 100) / 100.0;
    // Replace existing color_grade effect rather than stacking copies.
    bool replaced = false;
    for (auto& e : clip->effects) {
        if (e.type == "color_grade") { e = fx; replaced = true; }
    }
    if (!replaced) clip->effects.push_back(fx);
    emit changed();
}

// ---------------------------------------------------------------- Audio mixer
AudioMixerWidget::AudioMixerWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Mixer"), this));
    stripsLayout_ = new QVBoxLayout();
    layout->addLayout(stripsLayout_);
    auto* recBtn = new QPushButton(tr("Record voice-over"), this);
    layout->addWidget(recBtn);
    connect(recBtn, &QPushButton::clicked, this, [this] { emit recordRequested(); });
    layout->addStretch();
}

void AudioMixerWidget::attach(Project* project, const Sequence* sequence, IDecoder* decoder) {
    project_ = project;
    sequence_ = sequence;
    decoder_ = decoder;
    rebuildChannelStrips();
}

void AudioMixerWidget::rebuildChannelStrips() {
    QLayoutItem* item;
    while ((item = stripsLayout_->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    gainSliders_.clear();
    meterLabels_.clear();
    if (!sequence_) return;
    for (const auto& track : sequence_->tracks) {
        if (track.kind != TrackKind::Audio) continue;
        auto* row = new QHBoxLayout();
        row->addWidget(new QLabel(QString::fromStdString(track.name), this));
        auto* slider = new QSlider(Qt::Horizontal, this);
        slider->setRange(-48, 12);
        slider->setValue(static_cast<int>(track.gainDb));
        auto* meter = new QLabel("-∞ dB", this);
        row->addWidget(slider);
        row->addWidget(meter);
        stripsLayout_->addLayout(row);
        gainSliders_[track.id] = slider;
        meterLabels_[track.id] = meter;
        std::string trackId = track.id;
        connect(slider, &QSlider::valueChanged, this, [this, trackId](int v) {
            if (!project_) return;
            // Sequence pointer is into the project; mutate via project lookup.
            Sequence* seq = project_->activeSequence();
            if (!seq) return;
            if (Track* t = seq->findTrack(trackId)) t->gainDb = v;
            emit trackChanged();
        });
    }
}

void AudioMixerWidget::refreshMeters(Us rangeStartUs, Us rangeEndUs) {
    if (!project_ || !sequence_ || !decoder_) return;
    Mixer mixer;
    AudioProvider provider = [&](const MediaAsset& asset, Us s, Us e, int sr, int ch) {
        // synthesize via SoftwareDecoder on wav files; others silence via decoder.
        return decoder_->decodeAudio(asset, s, e, sr, ch);
    };
    auto meters = mixer.trackMeters(*project_, *sequence_, rangeStartUs, rangeEndUs, provider);
    for (const auto& kv : meters) {
        auto it = meterLabels_.find(kv.first);
        if (it != meterLabels_.end()) {
            double db = kv.second.peakDb();
            it->second->setText(db <= -90 ? "-∞ dB" : QString("%1 dB").arg(db, 0, 'f', 1));
        }
    }
}

// ---------------------------------------------------------------- Scopes
ScopesWidget::ScopesWidget(QWidget* parent) : QWidget(parent) { setMinimumSize(180, 140); }

void ScopesWidget::setFrame(const Frame& frame) {
    frame_ = frame;
    hasFrame_ = true;
    update();
}

void ScopesWidget::paintEvent(QPaintEvent*) {
    QPainter p(this);
    p.fillRect(rect(), QColor(16, 16, 20));
    if (!hasFrame_) {
        p.setPen(QColor(140, 140, 150));
        p.drawText(rect(), Qt::AlignCenter, tr("Scopes"));
        return;
    }
    Scopes scopes = computeScopes(frame_);
    Frame img = renderScopeImage(scopes, type_, std::max(2, width()), std::max(2, height()));
    p.drawImage(0, 0, frameToImage(img));
}

// ---------------------------------------------------------------- Multicam
MulticamWidget::MulticamWidget(QWidget* parent) : QWidget(parent) {
    auto* layout = new QVBoxLayout(this);
    group_ = new QLabel(tr("Select a multicam clip"), this);
    group_->setWordWrap(true);
    layout->addWidget(group_);
    angles_ = new QVBoxLayout();
    layout->addLayout(angles_);

    assignRow_ = new QWidget(this);
    auto* row = new QHBoxLayout(assignRow_);
    row->setContentsMargins(0, 0, 0, 0);
    asset_ = new QComboBox(assignRow_);
    angleSpin_ = new QSpinBox(assignRow_);
    angleSpin_->setRange(0, 15);
    auto* assign = new QPushButton(tr("Assign"), assignRow_);
    row->addWidget(asset_, 1);
    row->addWidget(angleSpin_);
    row->addWidget(assign);
    layout->addWidget(assignRow_);
    layout->addStretch(1);
    connect(assign, &QPushButton::clicked, this, [this] {
        if (!project_ || !sequence_ || clipId_.empty() || !asset_->currentData().isValid()) return;
        Clip* clip = sequence_->findClip(clipId_);
        if (!clip) return;
        Sequence before = *sequence_;
        std::string assetId = asset_->currentData().toString().toStdString();
        if (!timeline::switchMulticamAngle(*sequence_, clipId_, angleSpin_->value(), assetId)) return;
        Sequence after = *sequence_;
        if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(
            *project_, sequence_->id, "assign multicam angle", before, after));
        refresh();
        emit changed();
    });
    assignRow_->setEnabled(false);
}

void MulticamWidget::attach(Project* project, History* history, Sequence* sequence) {
    project_ = project;
    history_ = history;
    sequence_ = sequence;
    refresh();
}

void MulticamWidget::setSelectedClip(const std::string& clipId) {
    clipId_ = clipId;
    refresh();
}

void MulticamWidget::refresh() {
    QLayoutItem* item;
    while ((item = angles_->takeAt(0)) != nullptr) {
        delete item->widget();
        delete item;
    }
    asset_->clear();
    const Clip* clip = (sequence_ && !clipId_.empty()) ? sequence_->findClip(clipId_) : nullptr;
    if (!clip) {
        group_->setText(tr("Select a multicam clip"));
        assignRow_->setEnabled(false);
        return;
    }
    if (clip->multicamAssets.empty() && clip->multicamGroupId.empty()) {
        group_->setText(tr("Clip \"%1\" is not a multicam clip").arg(QString::fromStdString(clip->name)));
        assignRow_->setEnabled(false);
        return;
    }
    group_->setText(tr("Group %1 · current angle %2")
                        .arg(QString::fromStdString(clip->multicamGroupId.empty() ? ("mc-" + clip->id) : clip->multicamGroupId))
                        .arg(clip->multicamAngle + 1));
    // One button per known angle.
    std::vector<int> angles;
    for (const auto& kv : clip->multicamAssets) {
        try { angles.push_back(std::stoi(kv.first)); } catch (...) {}
    }
    std::sort(angles.begin(), angles.end());
    for (int angle : angles) {
        auto it = clip->multicamAssets.find(std::to_string(angle));
        std::string assetId = it == clip->multicamAssets.end() ? "" : it->second;
        const MediaAsset* asset = project_ ? project_->findAsset(assetId) : nullptr;
        QString label = tr("Angle %1: %2").arg(angle + 1).arg(
            asset ? QString::fromStdString(asset->name) : QString::fromStdString(assetId));
        auto* b = new QPushButton(label, this);
        b->setCheckable(true);
        b->setChecked(angle == clip->multicamAngle);
        connect(b, &QPushButton::clicked, this, [this, angle] { switchAngle(angle); });
        angles_->addWidget(b);
    }
    if (project_) {
        for (const auto& a : project_->assets)
            asset_->addItem(QString::fromStdString(a.name), QString::fromStdString(a.id));
    }
    assignRow_->setEnabled(true);
}

void MulticamWidget::switchAngle(int angle) {
    if (!project_ || !sequence_ || clipId_.empty()) return;
    Sequence before = *sequence_;
    if (!timeline::switchMulticamAngle(*sequence_, clipId_, angle, "")) return;
    Sequence after = *sequence_;
    if (history_) history_->pushExecuted(std::make_unique<SequenceSnapshotCommand>(
        *project_, sequence_->id, "switch multicam angle", before, after));
    refresh();
    emit changed();
}

} // namespace vier
