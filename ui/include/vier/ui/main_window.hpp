// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/audio/clock.hpp"
#include "vier/audio/recorder.hpp"
#include "vier/core/commands.hpp"
#include "vier/core/project.hpp"
#include "vier/export/exporter.hpp"
#include "vier/media/auto_decoder.hpp"
#include "vier/media/frame_cache.hpp"
#include "vier/media/playback.hpp"
#include "vier/media/prefetch.hpp"
#include "vier/render/gpu_compositor.hpp"
#include "vier/ui/preview_worker.hpp"

#include <QMainWindow>
#include <memory>

class QTimer;
class QVBoxLayout;
class QAudioSink;
class QAudioSource;
class QToolButton;
class QAction;

namespace vier {

class TimelineWidget;
class PreviewWidget;
class MediaBinWidget;
class InspectorWidget;
class ColorPanelWidget;
class AudioMixerWidget;
class ScopesWidget;
class MulticamWidget;
class ExportDialog;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;
    bool openProjectFile(const std::string& path);
    void newProject();
private:
    void setupMenusAndActions();
    void setupDocks();
    void setupTransportAboveTimeline(QVBoxLayout* layout);
    void startVoiceOverRecording();
    void rebindResolver();
    void refreshAll();
    void updatePlayhead(Us us, bool refreshFrame = true);
    void renderCurrentFrame();
    void requestPreview(Us t);
    void initGpu();
    void updateProxyPolicy();
    void prefetchAhead(Us pos);
    void previewSize(int& w, int& h) const;
    Frame renderFrameAt(Us t, int w, int h);
    void saveProject(bool asCopy = false);
    void importMediaFiles(const QStringList& paths);
    void startExport();
    void applyShortcutsFromProject();
    void setupAudioOutput();
    void feedAudioChunk();
    FrameProvider frameProvider();
    AudioProvider audioProvider();
    struct ResolverHolder {
        AutoDecoder decoder;
        std::unique_ptr<AssetResolver> resolver;
        const Project* boundFor = nullptr;
        void bind(const Project& p, FrameCache& cache) {
            if (boundFor != &p) {
                resolver = std::make_unique<AssetResolver>(p, decoder, &cache);
                boundFor = &p;
            }
        }
    };

    Project project_ = Project::createDefault();
    History history_;
    std::shared_ptr<ResolverHolder> holder_ = std::make_shared<ResolverHolder>();
    FrameCache cache_{128ull * 1024 * 1024};
    PlaybackEngine playback_;
    ExportQueue exportQueue_;
    bool exportQueueStarted_ = false;
    std::vector<Clip> clipboard_;
    QTimer* playTimer_ = nullptr;
    QTimer* autosaveTimer_ = nullptr;
    QTimer* refreshTimer_ = nullptr;
    QAudioSink* audioSink_ = nullptr;
    QAudioSource* audioSource_ = nullptr;
    VoiceOverRecorder* recorder_ = nullptr;
    std::vector<float> audioFeedBuffer_;
    std::size_t audioFeedPos_ = 0;
    SyncClock audioClock_{48000};

    TimelineWidget* timeline_ = nullptr;
    PreviewWidget* preview_ = nullptr;
    MediaBinWidget* bin_ = nullptr;
    InspectorWidget* inspector_ = nullptr;
    ColorPanelWidget* colorPanel_ = nullptr;
    AudioMixerWidget* mixerPanel_ = nullptr;
    ScopesWidget* scopes_ = nullptr;
    MulticamWidget* multicam_ = nullptr;
    QToolButton* proxyButton_ = nullptr;
    QAction* forceProxyAction_ = nullptr;
    QAction* gpuAction_ = nullptr;
    std::unique_ptr<PrefetchRing> prefetch_;
    std::unique_ptr<GpuCompositor> gpu_;
    std::unique_ptr<PreviewWorker> previewWorker_;
    std::uint64_t latestPreviewId_ = 0;
    bool gpuEnabled_ = true;
    bool previewScaleApplied_ = false;
};

} // namespace vier
