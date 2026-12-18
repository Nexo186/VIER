// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/core/commands.hpp"
#include "vier/core/project.hpp"
#include "vier/media/media.hpp"

#include <QWidget>
#include <map>
#include <vector>

class QListWidget;
class QListWidgetItem;
class QLineEdit;
class QComboBox;
class QLabel;
class QSlider;
class QDoubleSpinBox;
class QSpinBox;
class QVBoxLayout;

namespace vier {

class MediaBinWidget : public QWidget {
    Q_OBJECT
public:
    explicit MediaBinWidget(QWidget* parent = nullptr);
    void setProject(Project* project);
    void refresh();
signals:
    void importRequested();
    void assetActivated(const std::string& assetId);
private:
    void rebuildList();
    Project* project_ = nullptr;
    QListWidget* list_ = nullptr;
    QLineEdit* search_ = nullptr;
    QComboBox* folder_ = nullptr;
};

class KeyframeCurveWidget : public QWidget {
    Q_OBJECT
public:
    explicit KeyframeCurveWidget(QWidget* parent = nullptr);
    void setTrack(const KeyframeTrack* track, Us durationUs);
    void setPlayheadUs(Us us) { playheadUs_ = us; update(); }
signals:
    void keyframeMoved();
protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
private:
    const KeyframeTrack* track_ = nullptr;
    Us durationUs_ = 0;
    Us playheadUs_ = 0;
    int dragIndex_ = -1;
    double minVal_ = 0.0, maxVal_ = 1.0;
};

class InspectorWidget : public QWidget {
    Q_OBJECT
public:
    explicit InspectorWidget(QWidget* parent = nullptr);
    void attach(Project* project, History* history);
    void setSelectedClips(const std::vector<std::string>& clipIds, Us playheadUs);
    void refreshValues();
signals:
    void changed();
private:
    Clip* firstSelected();
    void applyToSelected(const std::string& name, const std::function<void(Clip&)>& fn);
    Project* project_ = nullptr;
    History* history_ = nullptr;
    std::vector<std::string> clipIds_;
    Us playheadUs_ = 0;
    QLabel* title_ = nullptr;
    QSlider* opacity_ = nullptr;
    QSlider* gain_ = nullptr;
    QDoubleSpinBox* speed_ = nullptr;
    QComboBox* blend_ = nullptr;
    KeyframeCurveWidget* curve_ = nullptr;
    QVBoxLayout* layout_ = nullptr;
};

class ColorPanelWidget : public QWidget {
    Q_OBJECT
public:
    explicit ColorPanelWidget(QWidget* parent = nullptr);
    void attach(Project* project, History* history);
    void setSelectedClips(const std::vector<std::string>& clipIds);
signals:
    void changed();
private:
    void applyGrade();
    Project* project_ = nullptr;
    History* history_ = nullptr;
    std::vector<std::string> clipIds_;
    std::map<std::string, QSlider*> sliders_;
};

class AudioMixerWidget : public QWidget {
    Q_OBJECT
public:
    explicit AudioMixerWidget(QWidget* parent = nullptr);
    void attach(Project* project, const Sequence* sequence, IDecoder* decoder);
    void refreshMeters(Us rangeStartUs, Us rangeEndUs);
    void rebuildChannelStrips();
signals:
    void trackChanged();
    void recordRequested();
private:
    Project* project_ = nullptr;
    const Sequence* sequence_ = nullptr;
    IDecoder* decoder_ = nullptr;
    QVBoxLayout* stripsLayout_ = nullptr;
    std::map<std::string, QSlider*> gainSliders_;
    std::map<std::string, QLabel*> meterLabels_;
};

class ScopesWidget : public QWidget {
    Q_OBJECT
public:
    explicit ScopesWidget(QWidget* parent = nullptr);
    void setFrame(const Frame& frame);
    void setType(const std::string& type) { type_ = type; update(); }
protected:
    void paintEvent(QPaintEvent* event) override;
private:
    Frame frame_;
    std::string type_ = "waveform";
    bool hasFrame_ = false;
};

// Multicam angle switcher: shows the selected clip's angle group and lets the
// editor cut between angles (with undo), and assign bin assets to angles.
class MulticamWidget : public QWidget {
    Q_OBJECT
public:
    explicit MulticamWidget(QWidget* parent = nullptr);
    void attach(Project* project, History* history, Sequence* sequence);
    void setSelectedClip(const std::string& clipId);
    void refresh();
signals:
    void changed();
private:
    void switchAngle(int angle);
    Project* project_ = nullptr;
    History* history_ = nullptr;
    Sequence* sequence_ = nullptr;
    std::string clipId_;
    QLabel* group_ = nullptr;
    QVBoxLayout* angles_ = nullptr;
    QComboBox* asset_ = nullptr;
    QSpinBox* angleSpin_ = nullptr;
    QWidget* assignRow_ = nullptr;
};

QImage frameToImage(const Frame& frame);

} // namespace vier
