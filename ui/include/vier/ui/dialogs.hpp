// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
// Phase 13 export options added with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
#pragma once
#include "vier/export/exporter.hpp"

#include <QDialog>
#include <memory>

class QComboBox;
class QDoubleSpinBox;
class QLineEdit;
class QSpinBox;
class QCheckBox;
class QProgressBar;
class QLabel;
class QTableWidget;

namespace vier {

class ExportDialog : public QDialog {
    Q_OBJECT
public:
    explicit ExportDialog(QWidget* parent = nullptr);
    void setQueue(ExportQueue* queue) { queue_ = queue; }
    void setSequenceInfo(const std::string& sequenceName, bool hasInOut);
    void setForceCpuDefault(bool forceCpu);
    QString outputPath() const;
    QString presetId() const;
    bool useRange() const;
    // Phase 13 export options.
    QString encoder() const;
    QString rateControl() const;
    int bitrateKbps() const;
    int quality() const;
    bool forceCpuCompositor() const;
    ExportJob buildJob() const;
signals:
    void exportRequested(const ExportJob& job);
private:
    void refreshEncoderChoices();
    QComboBox* presetCombo_ = nullptr;
    QComboBox* encoderCombo_ = nullptr;
    QComboBox* rateControlCombo_ = nullptr;
    QSpinBox* bitrateSpin_ = nullptr;
    QSpinBox* qualitySpin_ = nullptr;
    QCheckBox* forceCpuCheck_ = nullptr;
    QLabel* detectedLabel_ = nullptr;
    QLineEdit* outputEdit_ = nullptr;
    QCheckBox* rangeCheck_ = nullptr;
    QLabel* statusLabel_ = nullptr;
    ExportQueue* queue_ = nullptr;
};

class PreferencesDialog : public QDialog {
    Q_OBJECT
public:
    explicit PreferencesDialog(QWidget* parent = nullptr);
    void setProject(Project* project);
    void applyToProject();
    bool snapEnabled() const;
    int snapThresholdUs() const;
    double previewScale() const;
    std::size_t cacheSizeMB() const;
    bool exportForceCpu() const;
private:
    Project* project_ = nullptr;
    QCheckBox* snapCheck_ = nullptr;
    QCheckBox* forceCpuCheck_ = nullptr;
    ::QSpinBox* snapSpin_ = nullptr;
    ::QDoubleSpinBox* scaleSpin_ = nullptr;
    ::QSpinBox* cacheSpin_ = nullptr;
    QTableWidget* shortcutsTable_ = nullptr;
};

class AboutDialog : public QDialog {
    Q_OBJECT
public:
    explicit AboutDialog(QWidget* parent = nullptr);
};

} // namespace vier
