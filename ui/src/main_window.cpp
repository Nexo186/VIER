// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 export/preferences additions by DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
#include "vier/ui/main_window.hpp"

#include "vier/audio/mixer.hpp"
#include "vier/core/logger.hpp"
#include "vier/core/serialization.hpp"
#include "vier/core/timeline.hpp"
#include "vier/render/compositor.hpp"
#include "vier/render/scopes.hpp"
#include "vier/ui/dialogs.hpp"
#include "vier/ui/panels.hpp"
#include "vier/ui/preview_widget.hpp"
#include "vier/ui/timeline_widget.hpp"

#include <QAction>
#include <QAudioFormat>
#include <QDateTime>
#include <QMediaDevices>
#include <QMetaObject>
#include <QShortcut>
#include <QAudioSink>
#include <QAudioSource>
#include <QBuffer>
#include <QDockWidget>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QSettings>
#include <QSplitter>
#include <QStatusBar>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cmath>

namespace vier {
namespace {

class FeedDevice : public QIODevice {
public:
    explicit FeedDevice(QObject* parent = nullptr) : QIODevice(parent) { open(QIODevice::ReadOnly); }
    void append(const std::vector<float>& samples) {
        for (float s : samples) {
            auto v = static_cast<std::int16_t>(std::max(-1.0f, std::min(1.0f, s)) * 32767.0f);
            buffer_.push_back(static_cast<unsigned char>(v & 0xFF));
            buffer_.push_back(static_cast<unsigned char>((static_cast<std::uint16_t>(v) >> 8) & 0xFF));
        }
    }
    void clear() { buffer_.clear(); pos_ = 0; }
    bool isSequential() const override { return true; }
protected:
    qint64 readData(char* data, qint64 maxlen) override {
        qint64 avail = static_cast<qint64>(buffer_.size()) - pos_;
        if (avail <= 0) return 0;
        qint64 n = std::min<qint64>(maxlen, avail);
        std::memcpy(data, buffer_.data() + pos_, static_cast<std::size_t>(n));
        pos_ += n;
        if (pos_ >= static_cast<qint64>(buffer_.size())) { buffer_.clear(); pos_ = 0; }
        return n;
    }
    qint64 writeData(const char*, qint64) override { return -1; }
private:
    std::vector<unsigned char> buffer_;
    qint64 pos_ = 0;
};

FeedDevice* g_feedDevice = nullptr;

QString darkStyleSheet() {
    return R"(
        QWidget { background-color: #232329; color: #e6e6ea; font-size: 12px; }
        QMenuBar { background-color: #2b2b31; }
        QMenuBar::item:selected { background-color: #3d5a80; }
        QMenu { background-color: #2b2b31; border: 1px solid #444; }
        QMenu::item:selected { background-color: #3d5a80; }
        QToolBar { background-color: #2b2b31; border: 0; }
        QToolButton { background-color: transparent; border-radius: 4px; padding: 4px 8px; }
        QToolButton:hover { background-color: #3a3a42; }
        QToolButton:checked { background-color: #3d5a80; }
        QPushButton { background-color: #34343c; border: 1px solid #4a4a55; border-radius: 4px; padding: 5px 10px; }
        QPushButton:hover { background-color: #40404a; }
        QDockWidget::title { background-color: #2b2b31; padding: 4px; }
        QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { background-color: #1d1d21; border: 1px solid #4a4a55; border-radius: 3px; padding: 3px; }
        QSlider::groove:horizontal { height: 4px; background: #44444e; border-radius: 2px; }
        QSlider::handle:horizontal { background: #8fb8dd; width: 12px; margin: -4px 0; border-radius: 6px; }
        QListWidget { background-color: #1d1d21; border: 1px solid #4a4a55; }
        QStatusBar { background-color: #2b2b31; }
    )";
}

} // namespace

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("VIER"));
    resize(1400, 900);
    setStyleSheet(darkStyleSheet());
    Logger::instance().setLevel(LogLevel::Info);

    // Resolver for the live project.
    rebindResolver();
    prefetch_ = std::make_unique<PrefetchRing>(holder_->decoder, cache_, 16, 2);
    previewWorker_ = std::make_unique<PreviewWorker>(holder_->decoder, cache_,
        [this](std::uint64_t id, Frame frame) {
            QMetaObject::invokeMethod(this, [this, id, frame = std::move(frame)] {
                if (id < latestPreviewId_) return; // a newer request is already queued
                preview_->setFrame(frame);
                scopes_->setFrame(frame);
            }, Qt::QueuedConnection);
        });
    {
        auto it = project_.preferences.find("gpu_compositing");
        if (it != project_.preferences.end()) gpuEnabled_ = it->second != "0";
    }

    // Playback engine: steady wall clock, audio-master override when the
    // audio sink is running (installed in setupAudioOutput/feed path).
    auto start = std::chrono::steady_clock::now();
    playback_.setClock([start] {
        return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    });
    playback_.setFrameProvider([this](Us t) -> std::optional<Frame> {
        const Sequence* seq = project_.activeSequence();
        if (!seq || !holder_->resolver) return std::nullopt;
        int w = 0, h = 0;
        previewSize(w, h);
        return renderFrameAt(t, w, h);
    });

    // Central area: preview over timeline.
    auto* central = new QWidget(this);
    auto* centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(4, 4, 4, 4);
    preview_ = new PreviewWidget(central);
    centralLayout->addWidget(preview_, 1);
    setupTransportAboveTimeline(centralLayout);
    timeline_ = new TimelineWidget(central);
    timeline_->attach(&project_, &history_, &holder_->decoder);
    centralLayout->addWidget(timeline_);
    setCentralWidget(central);

    setupDocks();
    setupMenusAndActions();
    setupAudioOutput();

    playTimer_ = new QTimer(this);
    connect(playTimer_, &QTimer::timeout, this, [this] {
        Us pos = playback_.tick();
        if (holder_->resolver) holder_->resolver->setPlaybackActive(playback_.playing());
        updatePlayhead(pos, true);
        feedAudioChunk();
    });
    autosaveTimer_ = new QTimer(this);
    autosaveTimer_->setInterval(30000);
    connect(autosaveTimer_, &QTimer::timeout, this, [this] {
        if (!project_.path.empty()) saveAutosave(project_, project_.path);
    });
    autosaveTimer_->start();
    refreshTimer_ = new QTimer(this);
    refreshTimer_->setInterval(250);
    connect(refreshTimer_, &QTimer::timeout, this, [this] {
        // Export queue progress/completion surfacing.
        auto jobs = exportQueue_.jobs();
        for (const auto& q : jobs) {
            if (!q.job.id.empty())
                statusBar()->showMessage(tr("Export %1: %2%").arg(QString::fromStdString(q.job.id)).arg(static_cast<int>(q.progress * 100)));
            if (q.state == ExportJobState::Done) {
                static thread_local std::string lastDone;
                if (lastDone != q.job.id) {
                    lastDone = q.job.id;
                    QMessageBox::information(this, tr("Export complete"), tr("Wrote %1 (%2 frames)").arg(QString::fromStdString(q.result.outputPath)).arg(q.result.framesWritten));
                }
            } else if (q.state == ExportJobState::Failed) {
                static thread_local std::string lastFailed;
                if (lastFailed != q.job.id) {
                    lastFailed = q.job.id;
                    QMessageBox::warning(this, tr("Export failed"), QString::fromStdString(q.result.error));
                }
            }
        }
        if (mixerPanel_) {
            const Sequence* seq = project_.activeSequence();
            if (seq) mixerPanel_->refreshMeters(playback_.positionUs(), playback_.positionUs() + secondsToUs(0.25));
        }
    });
    refreshTimer_->start();

    connect(timeline_, &TimelineWidget::seekRequested, this, [this](qint64 us) {
        playback_.seek(static_cast<Us>(us));
        updatePlayhead(static_cast<Us>(us), true);
    });
    connect(timeline_, &TimelineWidget::selectionChanged, this, [this] {
        auto ids = timeline_->selectedClipIds();
        inspector_->setSelectedClips(ids, playback_.positionUs());
        colorPanel_->setSelectedClips(ids);
        if (multicam_) multicam_->setSelectedClip(ids.empty() ? std::string() : ids.front());
    });
    connect(timeline_, &TimelineWidget::sequenceEdited, this, [this] {
        refreshAll();
    });
    connect(bin_, &MediaBinWidget::importRequested, this, [this] {
        QStringList files = QFileDialog::getOpenFileNames(this, tr("Import media"));
        if (!files.isEmpty()) importMediaFiles(files);
    });
    connect(bin_, &MediaBinWidget::assetActivated, this, [this](const std::string& assetId) {
        const MediaAsset* asset = project_.findAsset(assetId);
        Sequence* seq = project_.activeSequence();
        if (!asset || !seq) return;
        TrackKind want = asset->kind == MediaKind::Audio ? TrackKind::Audio
                       : asset->kind == MediaKind::Subtitle ? TrackKind::Subtitle : TrackKind::Video;
        const Track* track = nullptr;
        for (const auto& t : seq->tracks) if (t.kind == want) { track = &t; break; }
        if (!track) return;
        Sequence before = *seq;
        Us dur = asset->durationUs > 0 ? asset->durationUs : secondsToUs(5);
        std::string tid = track->id;
        std::string cid = timeline::addClip(*seq, tid, assetId, playback_.positionUs(), 0, dur, project_);
        if (!cid.empty()) {
            Sequence after = *seq;
            history_.pushExecuted(std::make_unique<SequenceSnapshotCommand>(project_, seq->id, "add clip from bin", before, after));
            timeline_->clearSelection();
            refreshAll();
        }
    });
    connect(inspector_, &InspectorWidget::changed, this, [this] { renderCurrentFrame(); });
    connect(colorPanel_, &ColorPanelWidget::changed, this, [this] { renderCurrentFrame(); });
    connect(mixerPanel_, &AudioMixerWidget::trackChanged, this, [this] { /* gain applies live via mixer render */ });
    connect(mixerPanel_, &AudioMixerWidget::recordRequested, this, [this] { startVoiceOverRecording(); });

    refreshAll();
    applyShortcutsFromProject();
    initGpu();
}

MainWindow::~MainWindow() {
    if (previewWorker_) previewWorker_->stop();
    playback_.stopThread();
    exportQueue_.shutdown();
    if (audioSink_) audioSink_->stop();
    delete recorder_;
}

void MainWindow::setupTransportAboveTimeline(QVBoxLayout* layout) {
    auto* bar = new QToolBar(tr("Transport"), this);
    bar->setMovable(false);
    auto addBtn = [&](const QString& text, const QString& tip, auto&& fn) {
        auto* b = new QToolButton(bar);
        b->setText(text);
        b->setToolTip(tip);
        connect(b, &QToolButton::clicked, this, fn);
        bar->addWidget(b);
        return b;
    };
    addBtn(tr("⏮"), tr("Previous frame (,)"), [this] { playback_.stepFrame(-1, project_.activeSequence()->fps); updatePlayhead(playback_.positionUs(), true); });
    addBtn(tr("◀◀ J"), tr("Shuttle reverse (J)"), [this] { playback_.shuttleReverse(); playTimer_->start(10); });
    addBtn(tr("▶"), tr("Play (Space / L)"), [this] { playback_.play(1.0); playTimer_->start(10); });
    addBtn(tr("⏸ K"), tr("Pause (K)"), [this] { playback_.pause(); playTimer_->stop(); if (audioSink_) audioSink_->stop(); });
    addBtn(tr("▶▶ L"), tr("Shuttle forward (L)"), [this] { playback_.shuttleForward(); playTimer_->start(10); });
    addBtn(tr("⏭"), tr("Next frame (.)"), [this] { playback_.stepFrame(1, project_.activeSequence()->fps); updatePlayhead(playback_.positionUs(), true); });
    auto* loopBtn = new QToolButton(bar);
    loopBtn->setText(tr("Loop"));
    loopBtn->setCheckable(true);
    connect(loopBtn, &QToolButton::toggled, this, [this](bool on) { playback_.setLoop(on); });
    bar->addWidget(loopBtn);
    auto* snapBtn = new QToolButton(bar);
    snapBtn->setText(tr("Snap"));
    snapBtn->setCheckable(true);
    snapBtn->setChecked(true);
    connect(snapBtn, &QToolButton::toggled, this, [this](bool on) { timeline_->setSnapEnabled(on); });
    bar->addWidget(snapBtn);
    proxyButton_ = new QToolButton(bar);
    proxyButton_->setText(tr("Proxy"));
    proxyButton_->setCheckable(true);
    proxyButton_->setToolTip(tr("Use proxy media automatically for heavy sources during playback"));
    bool proxyOn = true;
    {
        auto it = project_.preferences.find("proxy_auto");
        if (it != project_.preferences.end()) proxyOn = it->second != "0";
    }
    proxyButton_->setChecked(proxyOn);
    connect(proxyButton_, &QToolButton::toggled, this, [this](bool on) {
        project_.preferences["proxy_auto"] = on ? "1" : "0";
        updateProxyPolicy();
    });
    bar->addWidget(proxyButton_);
    bar->addSeparator();
    // Tool modes.
    auto addTool = [&](const QString& text, ToolMode mode, const QString& tip) {
        auto* b = new QToolButton(bar);
        b->setText(text);
        b->setToolTip(tip);
        b->setCheckable(true);
        connect(b, &QToolButton::clicked, this, [this, mode, b] {
            timeline_->setToolMode(mode);
            for (QWidget* w : b->parentWidget()->findChildren<QToolButton*>())
                if (auto* tb = qobject_cast<QToolButton*>(w)) { if (tb != b) tb->setChecked(false); }
        });
        bar->addWidget(b);
        return b;
    };
    addTool(tr("Select"), ToolMode::Select, tr("Selection / move / trim (V)"));
    addTool(tr("Ripple"), ToolMode::RippleTrim, tr("Ripple trim (B)"));
    addTool(tr("Roll"), ToolMode::Roll, tr("Roll edit (N)"));
    addTool(tr("Slip"), ToolMode::Slip, tr("Slip (Y)"));
    addTool(tr("Slide"), ToolMode::Slide, tr("Slide (U)"));
    addTool(tr("Razor"), ToolMode::Razor, tr("Razor / split (C)"));
    bar->addSeparator();
    auto* tcLabel = new QLabel("00:00:00:00", bar);
    tcLabel->setObjectName("timecodeLabel");
    bar->addWidget(tcLabel);
    layout->addWidget(bar);
}

void MainWindow::setupDocks() {
    // Media bin (left).
    auto* binDock = new QDockWidget(tr("Media Bin"), this);
    bin_ = new MediaBinWidget(binDock);
    bin_->setProject(&project_);
    binDock->setWidget(bin_);
    addDockWidget(Qt::LeftDockWidgetArea, binDock);

    // Inspector tabs (right).
    auto* inspDock = new QDockWidget(tr("Inspector"), this);
    inspector_ = new InspectorWidget(inspDock);
    inspector_->attach(&project_, &history_);
    colorPanel_ = new ColorPanelWidget(inspDock);
    colorPanel_->attach(&project_, &history_);
    mixerPanel_ = new AudioMixerWidget(inspDock);
    mixerPanel_->attach(&project_, project_.activeSequence(), &holder_->decoder);
    auto* tabs = new QTabWidget(inspDock);
    tabs->addTab(inspector_, tr("Inspector"));
    tabs->addTab(colorPanel_, tr("Color"));
    tabs->addTab(mixerPanel_, tr("Audio"));
    inspDock->setWidget(tabs);
    addDockWidget(Qt::RightDockWidgetArea, inspDock);

    // Scopes (right, tabified with inspector dock area bottom).
    auto* scopeDock = new QDockWidget(tr("Scopes"), this);
    scopes_ = new ScopesWidget(scopeDock);
    scopeDock->setWidget(scopes_);
    addDockWidget(Qt::RightDockWidgetArea, scopeDock);
    tabifyDockWidget(inspDock, scopeDock);

    auto* scopeBar = new QToolBar(tr("Scopes type"), this);
    for (const char* t : {"waveform", "vectorscope", "histogram"}) {
        auto* b = new QToolButton(scopeBar);
        b->setText(t);
        connect(b, &QToolButton::clicked, this, [this, t] { scopes_->setType(t); });
        scopeBar->addWidget(b);
    }
    addToolBar(Qt::RightToolBarArea, scopeBar);

    // Multicam angle switcher.
    auto* mcDock = new QDockWidget(tr("Multicam"), this);
    multicam_ = new MulticamWidget(mcDock);
    multicam_->attach(&project_, &history_, project_.activeSequence());
    mcDock->setWidget(multicam_);
    addDockWidget(Qt::RightDockWidgetArea, mcDock);
    tabifyDockWidget(inspDock, mcDock);
    connect(multicam_, &MulticamWidget::changed, this, [this] { refreshAll(); });
}

void MainWindow::setupMenusAndActions() {
    auto* fileMenu = menuBar()->addMenu(tr("File"));
    auto addAction = [&](QMenu* menu, const QString& text, const char* shortcutId, auto&& fn) {
        QAction* a = new QAction(text, this);
        a->setData(shortcutId);
        connect(a, &QAction::triggered, this, fn);
        if (shortcutId && project_.shortcuts.count(shortcutId))
            a->setShortcut(QString::fromStdString(project_.shortcuts[shortcutId]));
        menu->addAction(a);
        return a;
    };
    addAction(fileMenu, tr("New Project"), "new", [this] { newProject(); });
    addAction(fileMenu, tr("Open…"), "open", [this] {
        QString path = QFileDialog::getOpenFileName(this, tr("Open project"), {}, tr("VIER project (*.vier.json);;JSON (*.json)"));
        if (!path.isEmpty()) openProjectFile(path.toStdString());
    });
    addAction(fileMenu, tr("Save"), "save", [this] { saveProject(false); });
    addAction(fileMenu, tr("Save As…"), "save_as", [this] { saveProject(true); });
    fileMenu->addSeparator();
    addAction(fileMenu, tr("Import Media…"), "import", [this] {
        QStringList files = QFileDialog::getOpenFileNames(this, tr("Import media"));
        if (!files.isEmpty()) importMediaFiles(files);
    });
    addAction(fileMenu, tr("Import Image Sequence Folder…"), nullptr, [this] {
        QString dir = QFileDialog::getExistingDirectory(this, tr("Image sequence folder"));
        if (!dir.isEmpty()) importMediaFiles({dir});
    });
    fileMenu->addSeparator();
    addAction(fileMenu, tr("Export…"), "export", [this] { startExport(); });

    auto* editMenu = menuBar()->addMenu(tr("Edit"));
    addAction(editMenu, tr("Undo"), "undo", [this] { if (history_.undo()) refreshAll(); });
    addAction(editMenu, tr("Redo"), "redo", [this] { if (history_.redo()) refreshAll(); });
    editMenu->addSeparator();
    addAction(editMenu, tr("Split at Playhead"), "split", [this] { timeline_->splitSelectedAtPlayhead(); });
    addAction(editMenu, tr("Ripple Delete"), "ripple_delete", [this] { timeline_->deleteSelectedRipple(); });
    addAction(editMenu, tr("Duplicate"), "duplicate", [this] { timeline_->duplicateSelected(); });
    addAction(editMenu, tr("Copy"), "copy", [this] { clipboard_ = timeline_->copySelected(); });
    addAction(editMenu, tr("Paste at Playhead"), "paste", [this] { timeline_->pasteClips(clipboard_, playback_.positionUs()); });
    editMenu->addSeparator();
    addAction(editMenu, tr("Add Marker"), "marker", [this] { timeline_->addMarkerAtPlayhead(); });

    auto* viewMenu = menuBar()->addMenu(tr("View"));
    addAction(viewMenu, tr("Zoom Fit"), "zoom_fit", [this] { timeline_->fitToWidth(); });
    addAction(viewMenu, tr("Toggle Safe Margins"), nullptr, [this] { preview_->setSafeMargins(!preview_->safeMargins()); });
    gpuAction_ = new QAction(tr("GPU Compositing"), this);
    gpuAction_->setCheckable(true);
    gpuAction_->setChecked(gpuEnabled_);
    connect(gpuAction_, &QAction::toggled, this, [this](bool on) {
        gpuEnabled_ = on;
        project_.preferences["gpu_compositing"] = on ? "1" : "0";
        if (on) initGpu();
        renderCurrentFrame();
    });
    viewMenu->addAction(gpuAction_);
    forceProxyAction_ = new QAction(tr("Force Proxies (even when paused)"), this);
    forceProxyAction_->setCheckable(true);
    connect(forceProxyAction_, &QAction::toggled, this, [this] { updateProxyPolicy(); });
    viewMenu->addAction(forceProxyAction_);
    viewMenu->addSeparator();
    addAction(viewMenu, tr("Save Workspace"), nullptr, [this] {
        QSettings s("VIER", "VIER");
        s.setValue("geometry", saveGeometry());
        s.setValue("windowState", saveState());
        statusBar()->showMessage(tr("Workspace saved"), 3000);
    });
    addAction(viewMenu, tr("Restore Workspace"), nullptr, [this] {
        QSettings s("VIER", "VIER");
        if (s.contains("geometry")) restoreGeometry(s.value("geometry").toByteArray());
        if (s.contains("windowState")) restoreState(s.value("windowState").toByteArray());
    });

    auto* toolsMenu = menuBar()->addMenu(tr("Tools"));
    addAction(toolsMenu, tr("Preferences…"), "preferences", [this] {
        PreferencesDialog dlg(this);
        dlg.setProject(&project_);
        if (dlg.exec() == QDialog::Accepted) {
            timeline_->setSnapEnabled(dlg.snapEnabled());
            cache_.setCapacityBytes(dlg.cacheSizeMB() * 1024 * 1024);
            applyShortcutsFromProject();
            QMessageBox::information(this, tr("Preferences"), tr("Preferences saved to project."));
        }
    });
    addAction(toolsMenu, tr("Record Voice-Over"), nullptr, [this] { startVoiceOverRecording(); });

    auto* helpMenu = menuBar()->addMenu(tr("Help"));
    addAction(helpMenu, tr("Keyboard Shortcuts"), nullptr, [this] {
        PreferencesDialog dlg(this);
        dlg.setProject(&project_);
        dlg.exec();
    });
    addAction(helpMenu, tr("About VIER"), "about", [this] { AboutDialog(this).exec(); });

    // Transport shortcuts not in menus.
    auto addShortcut = [&](const char* id, auto&& fn) {
        auto it = project_.shortcuts.find(id);
        if (it == project_.shortcuts.end()) return;
        auto* sc = new QShortcut(QKeySequence(QString::fromStdString(it->second)), this);
        connect(sc, &QShortcut::activated, this, fn);
    };
    addShortcut("play_pause", [this] {
        if (playback_.playing()) {
            playback_.pause();
            playTimer_->stop();
            if (audioSink_) audioSink_->stop();
        } else {
            playback_.play(1.0);
            playTimer_->start(10);
        }
    });
    addShortcut("shuttle_reverse", [this] { playback_.shuttleReverse(); playTimer_->start(10); });
    addShortcut("shuttle_stop", [this] { playback_.pause(); playTimer_->stop(); if (audioSink_) audioSink_->stop(); });
    addShortcut("shuttle_forward", [this] { playback_.shuttleForward(); playTimer_->start(10); });
    // Frame stepping.
    for (const char* key : {",", "."}) {
        auto* sc = new QShortcut(QKeySequence(key), this);
        int dir = key[0] == ',' ? -1 : 1;
        connect(sc, &QShortcut::activated, this, [this, dir] {
            if (const Sequence* seq = project_.activeSequence()) {
                playback_.stepFrame(dir, seq->fps);
                updatePlayhead(playback_.positionUs(), true);
            }
        });
    }
}

void MainWindow::applyShortcutsFromProject() {
    // Re-apply menu action shortcuts from project.shortcuts.
    for (QAction* a : findChildren<QAction*>()) {
        QString id = a->data().toString();
        if (id.isEmpty()) continue;
        auto it = project_.shortcuts.find(id.toStdString());
        if (it != project_.shortcuts.end()) a->setShortcut(QString::fromStdString(it->second));
    }
}

void MainWindow::rebindResolver() {
    holder_->boundFor = nullptr;
    holder_->bind(project_, cache_);
}

void MainWindow::refreshAll() {
    rebindResolver();
    const Sequence* seq = project_.activeSequence();
    playback_.setDuration(seq ? seq->durationUs() : 0);
    if (seq) {
        playback_.setRange(seq->inPoint.value_or(0), seq->outPoint.value_or(0));
        timeline_->setPlayheadUs(seq->playheadUs);
    }
    bin_->refresh();
    timeline_->attach(&project_, &history_, &holder_->decoder);
    inspector_->attach(&project_, &history_);
    colorPanel_->attach(&project_, &history_);
    mixerPanel_->attach(&project_, project_.activeSequence(), &holder_->decoder);
    if (multicam_) {
        multicam_->attach(&project_, &history_, project_.activeSequence());
        auto ids = timeline_->selectedClipIds();
        multicam_->setSelectedClip(ids.empty() ? std::string() : ids.front());
    }
    updateProxyPolicy();
    renderCurrentFrame();
    setWindowTitle(tr("VIER — %1%2").arg(QString::fromStdString(project_.name), project_.path.empty() ? "" : "*"));
    auto stats = cache_.stats();
    statusBar()->showMessage(tr("Assets: %1 • Clips: %2 • Cache hits/misses: %3/%4")
                                  .arg(project_.assets.size())
                                  .arg(seq ? seq->clips.size() : 0)
                                  .arg(stats.hits).arg(stats.misses));
}

void MainWindow::updatePlayhead(Us us, bool refreshFrame) {
    if (Sequence* seq = project_.activeSequence()) seq->playheadUs = us;
    if (holder_->resolver) holder_->resolver->setPlaybackActive(playback_.playing());
    timeline_->setPlayheadUs(us);
    inspector_->setSelectedClips(timeline_->selectedClipIds(), us);
    if (auto* label = findChild<QLabel*>("timecodeLabel")) {
        const Sequence* seq = project_.activeSequence();
        label->setText(QString::fromStdString(formatTimecode(us, seq ? seq->fps : Rational{30, 1})));
    }
    if (refreshFrame) renderCurrentFrame();
}

void MainWindow::renderCurrentFrame() {
    if (previewWorker_) {
        requestPreview(playback_.positionUs());
        return;
    }
    auto frame = playback_.currentFrame();
    if (!frame) {
        // Direct render fallback when no provider frame (engine tl not set).
        const Sequence* seq = project_.activeSequence();
        if (seq && holder_->resolver) {
            int w = 0, h = 0;
            previewSize(w, h);
            Frame f = renderFrameAt(playback_.positionUs(), w, h);
            if (!f.empty()) frame = std::move(f);
        }
    }
    if (frame) {
        preview_->setFrame(*frame);
        scopes_->setFrame(*frame);
    }
}

void MainWindow::requestPreview(Us t) {
    if (!previewWorker_ || !holder_->resolver) return;
    const Sequence* seq = project_.activeSequence();
    if (!seq) return;
    int w = 0, h = 0;
    previewSize(w, h);
    prefetchAhead(t);
    latestPreviewId_ = previewWorker_->submit(project_, seq->id, t, w, h, gpuEnabled_, playback_.playing());
}

void MainWindow::previewSize(int& w, int& h) const {
    const Sequence* seq = project_.activeSequence();
    double scale = 1.0;
    auto it = project_.preferences.find("preview_scale");
    if (it != project_.preferences.end()) {
        try { scale = std::stod(it->second); } catch (...) {}
    }
    w = std::max(16, static_cast<int>((seq ? seq->width : 1920) * scale));
    h = std::max(16, static_cast<int>((seq ? seq->height : 1080) * scale));
}

void MainWindow::initGpu() {
    if (gpu_ || !gpuEnabled_) return;
    gpu_ = std::make_unique<GpuCompositor>();
    std::string err;
    if (!gpu_->initialize(&err)) {
        gpu_.reset();
        statusBar()->showMessage(tr("GPU compositing unavailable: %1").arg(QString::fromStdString(err)), 6000);
    } else {
        statusBar()->showMessage(tr("GPU compositing: %1").arg(QString::fromStdString(gpu_->info().renderer)), 4000);
    }
}

void MainWindow::updateProxyPolicy() {
    if (!holder_->resolver) return;
    const bool force = forceProxyAction_ && forceProxyAction_->isChecked();
    const bool autoOn = proxyButton_ ? proxyButton_->isChecked() : true;
    holder_->resolver->setProxyPolicy(force ? ProxyPolicy::On : autoOn ? ProxyPolicy::Auto : ProxyPolicy::Off);
}

void MainWindow::prefetchAhead(Us pos) {
    if (!prefetch_ || !holder_->resolver) return;
    const Sequence* seq = project_.activeSequence();
    if (!seq) return;
    int w = 0, h = 0;
    previewSize(w, h);
    const Us step = std::max<Us>(1000, framesToUs(1, seq->fps));
    const Us horizon = secondsToUs(0.5);
    for (const auto& track : seq->tracks) {
        if (track.kind != TrackKind::Video || track.hidden || track.locked) continue;
        const Clip* clip = seq->clipAt(track.id, pos);
        if (!clip || clip->assetId.empty()) continue;
        const MediaAsset* asset = project_.findAsset(clip->assetId);
        if (!asset) continue;
        MediaAsset effective = *asset;
        if (holder_->resolver->shouldUseProxy(*asset)) {
            effective.path = asset->proxyPath;
            effective.kind = asset->kind == MediaKind::Audio ? MediaKind::Audio : MediaKind::Image;
        }
        const Us srcStart = clip->sourceTimeAt(pos);
        const Us srcEnd = clip->sourceTimeAt(std::min(pos + horizon, clip->endUs()));
        if (srcEnd > srcStart) prefetch_->prefetchRange(effective, srcStart, srcEnd, step, w, h);
    }
}

Frame MainWindow::renderFrameAt(Us t, int w, int h) {
    const Sequence* seq = project_.activeSequence();
    if (!seq || !holder_->resolver) return {};
    prefetchAhead(t);
    FrameProvider provider = makeFrameProvider(*holder_->resolver);
    if (gpuEnabled_ && gpu_) return gpu_->render(project_, *seq, t, provider, w, h);
    return Compositor().render(project_, *seq, t, provider, w, h);
}

FrameProvider MainWindow::frameProvider() {
    rebindResolver();
    return makeFrameProvider(*holder_->resolver);
}
AudioProvider MainWindow::audioProvider() {
    rebindResolver();
    return makeAudioProvider(*holder_->resolver);
}

void MainWindow::saveProject(bool asCopy) {
    std::string path = project_.path;
    if (asCopy || path.empty()) {
        QString chosen = QFileDialog::getSaveFileName(this, tr("Save project"), QString::fromStdString(project_.name + ".vier.json"),
                                                      tr("VIER project (*.vier.json)"));
        if (chosen.isEmpty()) return;
        path = chosen.toStdString();
    }
    std::string err;
    if (!saveProjectToFile(project_, path, &err)) {
        QMessageBox::warning(this, tr("Save failed"), QString::fromStdString(err));
        return;
    }
    project_.path = path;
    // Remove autosave for the now-saved project.
    std::remove(autosavePathFor(path).c_str());
    statusBar()->showMessage(tr("Saved %1").arg(QString::fromStdString(path)), 4000);
    setWindowTitle(tr("VIER — %1").arg(QString::fromStdString(project_.name)));
}

void MainWindow::newProject() {
    if (QMessageBox::question(this, tr("New project"), tr("Discard current project? Unsaved changes will be lost.")) != QMessageBox::Yes)
        return;
    project_ = Project::createDefault();
    history_.clear();
    playback_.seek(0);
    refreshAll();
}

bool MainWindow::openProjectFile(const std::string& path) {
    std::string err;
    auto loaded = loadProjectFromFile(path, &err);
    if (!loaded) {
        QMessageBox::warning(this, tr("Open failed"), QString::fromStdString(err));
        return false;
    }
    // Crash recovery: if an autosave exists and parses, offer it.
    auto recovered = loadAutosave(path, &err);
    if (recovered) {
        auto answer = QMessageBox::question(this, tr("Autosave found"),
                                            tr("An autosave from a previous session exists. Restore it instead of the saved file?"));
        if (answer == QMessageBox::Yes) {
            project_ = std::move(*recovered);
            project_.path = path;
            history_.clear();
            playback_.seek(project_.activeSequence() ? project_.activeSequence()->playheadUs : 0);
            refreshAll();
            return true;
        }
    }
    project_ = std::move(*loaded);
    history_.clear();
    playback_.seek(project_.activeSequence() ? project_.activeSequence()->playheadUs : 0);
    refreshAll();
    return true;
}

void MainWindow::importMediaFiles(const QStringList& paths) {
    for (const QString& qpath : paths) {
        MediaAsset asset = probeAsset(qpath.toStdString());
        asset.id = project_.newId("asset");
        asset.folder = "Imported";
        project_.assets.push_back(asset);
    }
    bin_->refresh();
    statusBar()->showMessage(tr("Imported %1 file(s)").arg(paths.size()), 3000);
}

void MainWindow::startExport() {
    ExportDialog dlg(this);
    const Sequence* seq = project_.activeSequence();
    dlg.setSequenceInfo(seq ? seq->name : "", seq && seq->inPoint && seq->outPoint);
    {
        auto it = project_.preferences.find("export_force_cpu");
        bool prefForce = it != project_.preferences.end() &&
                         (it->second == "1" || it->second == "true" || it->second == "on" || it->second == "yes");
        dlg.setForceCpuDefault(prefForce);
    }
    if (dlg.exec() != QDialog::Accepted) return;
    ExportJob job = dlg.buildJob();
    if (seq) {
        if (dlg.useRange() && seq->inPoint && seq->outPoint) {
            job.rangeStartUs = seq->inPoint;
            job.rangeEndUs = seq->outPoint;
        } else {
            job.rangeStartUs = 0;
            job.rangeEndUs = seq->durationUs();
        }
    }
    if (job.outputPath.empty()) {
        QMessageBox::warning(this, tr("Export"), tr("Choose an output file first."));
        return;
    }
    if (!exportQueueStarted_) {
        // The queue renders on its own worker thread. Give it a resolver
        // owned by the provider callbacks (never the UI's holder_), so no
        // shared resolver is rebound from the worker thread.
        IDecoder* decoder = &holder_->decoder;
        FrameCache* cache = &cache_;
        ProxyPolicy policy = forceProxyAction_ && forceProxyAction_->isChecked()
                                 ? ProxyPolicy::On
                                 : (proxyButton_ && proxyButton_->isChecked() ? ProxyPolicy::Auto : ProxyPolicy::Off);
        exportQueue_.start(project_, [decoder, cache, policy](const Project& proj, FrameProvider& fp, AudioProvider& ap) {
            auto resolver = std::make_shared<AssetResolver>(proj, *decoder, cache, policy);
            fp = [resolver](const MediaAsset& asset, Us sourceUs, int w, int h) {
                return resolver->frameAt(asset, sourceUs, w, h);
            };
            ap = [resolver](const MediaAsset& asset, Us startUs, Us endUs, int sr, int ch) {
                return resolver->audioRange(asset, startUs, endUs, sr, ch);
            };
        });
        exportQueueStarted_ = true;
    }
    exportQueue_.submit(job);
    statusBar()->showMessage(tr("Export queued…"), 3000);
    show();
}

void MainWindow::setupAudioOutput() {
    QAudioFormat fmt;
    fmt.setSampleRate(48000);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);
    auto* device = new FeedDevice(this);
    g_feedDevice = device;
    audioSink_ = new QAudioSink(fmt, this);
    audioSink_->setBufferSize(48000 * 2 * 2);
    // Audio-master clock: engine follows sink processed time while playing.
    playback_.setAudioPositionProvider([this]() -> std::optional<Us> {
        if (!audioSink_ || audioSink_->state() != QAudio::ActiveState) return std::nullopt;
        return playback_.positionUs() + static_cast<Us>(audioSink_->processedUSecs());
    });
}

void MainWindow::feedAudioChunk() {
    if (!audioSink_ || !playback_.playing() || playback_.rate() <= 0) return;
    if (audioSink_->state() != QAudio::ActiveState) {
        audioSink_->start(g_feedDevice);
        audioFeedPos_ = 0;
    }
    if (audioSink_->bytesFree() < 48000) return;
    const Sequence* seq = project_.activeSequence();
    if (!seq || !holder_->resolver) return;
    Us pos = playback_.positionUs();
    MixSettings ms;
    ms.sampleRate = 48000;
    ms.channels = 2;
    Mixer mixer;
    AudioBuffer chunk = mixer.renderRange(project_, *seq, pos, pos + secondsToUs(0.25), makeAudioProvider(*holder_->resolver), ms);
    if (g_feedDevice) g_feedDevice->append(chunk.samples);
    audioClock_.advanceSamples(chunk.frameCount());
}

void MainWindow::startVoiceOverRecording() {
    QAudioFormat fmt;
    fmt.setSampleRate(48000);
    fmt.setChannelCount(2);
    fmt.setSampleFormat(QAudioFormat::Int16);
    QAudioDevice input = QMediaDevices::defaultAudioInput();
    if (input.isNull()) {
        QMessageBox::warning(this, tr("Record"), tr("No audio input device available."));
        return;
    }
    if (!audioSource_) audioSource_ = new QAudioSource(input, fmt, this);
    QIODevice* inputDevice = audioSource_->start();
    if (!inputDevice) {
        QMessageBox::warning(this, tr("Record"), tr("Could not start audio input."));
        return;
    }
    if (!recorder_) {
        recorder_ = new VoiceOverRecorder([this, inputDevice]() -> std::optional<AudioBuffer> {
            if (!inputDevice) return std::nullopt;
            qint64 bytes = inputDevice->bytesAvailable();
            if (bytes <= 0) return std::nullopt;
            QByteArray raw = inputDevice->read(bytes);
            AudioBuffer buf;
            buf.sampleRate = 48000;
            buf.channels = 2;
            buf.samples.reserve(static_cast<std::size_t>(raw.size() / 4));
            for (qint64 i = 0; i + 3 < raw.size(); i += 4) {
                auto le16 = [&](qint64 off) {
                    auto lo = static_cast<unsigned char>(raw[off]);
                    auto hi = static_cast<unsigned char>(raw[off + 1]);
                    return static_cast<std::int16_t>(lo | (hi << 8));
                };
                buf.samples.push_back(le16(i) / 32768.0f);
                buf.samples.push_back(le16(i + 2) / 32768.0f);
            }
            return buf;
        });
    }
    recorder_->start();
    // Record for up to 30 seconds in 100ms slices driven by a timer, then save.
    auto* recTimer = new QTimer(this);
    recTimer->setInterval(100);
    auto startCount = new int(0);
    connect(recTimer, &QTimer::timeout, this, [this, recTimer, startCount] {
        recorder_->recordChunk();
        if (++(*startCount) >= 300) {
            recTimer->stop();
            recorder_->stop();
            audioSource_->stop();
            QString path = QFileDialog::getSaveFileName(this, tr("Save voice-over"), {}, tr("WAV audio (*.wav)"));
            if (!path.isEmpty() && recorder_->saveWav(path.toStdString())) {
                MediaAsset asset = probeAsset(path.toStdString());
                asset.id = project_.newId("asset");
                asset.folder = "Recorded";
                project_.assets.push_back(asset);
                bin_->refresh();
                statusBar()->showMessage(tr("Voice-over saved and imported"), 4000);
            }
            recorder_->clear();
            delete startCount;
            recTimer->deleteLater();
        }
    });
    recTimer->start();
    statusBar()->showMessage(tr("Recording voice-over… (30s max)"), 2000);
}

} // namespace vier
