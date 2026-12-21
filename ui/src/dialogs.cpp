// Generated with Muse Ember 1.1 Free; reviewed: not yet reviewed
// Phase 13 export options added with DeepSeek V4.1 Flash 1214 Free; reviewed by: not yet reviewed
#include "vier/ui/dialogs.hpp"

#include "vier/export/hardware_encoders.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QStringList>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cctype>

namespace vier {

namespace {
bool preferenceIsTrue(const Project& project, const char* key) {
    auto it = project.preferences.find(key);
    if (it == project.preferences.end()) return false;
    std::string v = it->second;
    for (char& c : v) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return v == "1" || v == "true" || v == "on" || v == "yes";
}
} // namespace

// ---------------------------------------------------------------- Export
ExportDialog::ExportDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Export"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    presetCombo_ = new QComboBox(this);
    presetCombo_->setObjectName("exportPresetCombo");
    for (const auto& p : builtinPresets())
        presetCombo_->addItem(QString("%1 — %2").arg(QString::fromStdString(p.name), QString::fromStdString(p.description)),
                              QString::fromStdString(p.id));
    form->addRow(tr("Preset"), presetCombo_);
    auto* outRow = new QHBoxLayout();
    outputEdit_ = new QLineEdit(this);
    outRow->addWidget(outputEdit_);
    auto* browseBtn = new QPushButton(tr("Browse…"), this);
    outRow->addWidget(browseBtn);
    form->addRow(tr("Output file"), outRow);
    rangeCheck_ = new QCheckBox(tr("Export sequence in/out range"), this);
    rangeCheck_->setObjectName("exportRangeCheck");
    form->addRow(rangeCheck_);

    // ---- Phase 13 export options -------------------------------------------
    // Probe the hardware encoders once (cached for the process) so the combo
    // box and the detected-encoders label reflect real open+encode results.
    const auto caps = probeHardwareEncoders();
    QStringList detected;
    for (const auto& c : caps)
        if (c.available)
            detected << QString::fromStdString(c.encoderName + " (" + encoderVendorName(c.vendor) + ")");
    detectedLabel_ = new QLabel(this);
    detectedLabel_->setObjectName("exportDetectedEncodersLabel");
    detectedLabel_->setWordWrap(true);
    if (detected.isEmpty())
        detectedLabel_->setText(tr("Detected hardware encoders: none (software encoding will be used)"));
    else
        detectedLabel_->setText(tr("Detected hardware encoders: ") + detected.join(", "));
    form->addRow(tr("Hardware"), detectedLabel_);

    encoderCombo_ = new QComboBox(this);
    encoderCombo_->setObjectName("exportEncoderCombo");
    form->addRow(tr("Video encoder"), encoderCombo_);

    rateControlCombo_ = new QComboBox(this);
    rateControlCombo_->setObjectName("exportRateControlCombo");
    rateControlCombo_->addItem(tr("Auto (encoder default)"), QStringLiteral("auto"));
    rateControlCombo_->addItem(tr("VBR (target bitrate)"), QStringLiteral("vbr"));
    rateControlCombo_->addItem(tr("CBR (constant bitrate)"), QStringLiteral("cbr"));
    rateControlCombo_->addItem(tr("CQ (constant quality)"), QStringLiteral("cq"));
    form->addRow(tr("Rate control"), rateControlCombo_);

    bitrateSpin_ = new QSpinBox(this);
    bitrateSpin_->setObjectName("exportBitrateSpin");
    bitrateSpin_->setRange(0, 200000);
    bitrateSpin_->setSingleStep(500);
    bitrateSpin_->setSuffix(" kbps");
    bitrateSpin_->setSpecialValueText(tr("Preset default"));
    bitrateSpin_->setValue(0);
    form->addRow(tr("Video bitrate"), bitrateSpin_);

    qualitySpin_ = new QSpinBox(this);
    qualitySpin_->setObjectName("exportQualitySpin");
    qualitySpin_->setRange(-1, 51);
    qualitySpin_->setValue(-1);
    qualitySpin_->setSpecialValueText(tr("Default (23)"));
    form->addRow(tr("Quality (lower is better)"), qualitySpin_);

    forceCpuCheck_ = new QCheckBox(tr("Use CPU compositor (disable GPU for this export)"), this);
    forceCpuCheck_->setObjectName("exportForceCpuCheck");
    form->addRow(forceCpuCheck_);

    refreshEncoderChoices();
    connect(presetCombo_, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        refreshEncoderChoices();
    });

    layout->addLayout(form);
    statusLabel_ = new QLabel(this);
    statusLabel_->setObjectName("exportStatusLabel");
    layout->addWidget(statusLabel_);
    auto* buttons = new QHBoxLayout();
    auto* cancelBtn = new QPushButton(tr("Close"), this);
    auto* exportBtn = new QPushButton(tr("Export"), this);
    buttons->addWidget(cancelBtn);
    buttons->addWidget(exportBtn);
    buttons->addStretch();
    layout->addLayout(buttons);
    connect(browseBtn, &QPushButton::clicked, this, [this] {
        QString path = QFileDialog::getSaveFileName(this, tr("Export output"), {}, tr("Media files (*.mp4 *.mov *.avi *.wav *.webm *.gif)"));
        if (!path.isEmpty()) outputEdit_->setText(path);
    });
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(exportBtn, &QPushButton::clicked, this, [this] {
        ExportJob job = buildJob();
        statusLabel_->setText(tr("Queued…"));
        emit exportRequested(job);
        accept();
    });
}

void ExportDialog::refreshEncoderChoices() {
    if (!encoderCombo_) return;
    const QString keep = encoderCombo_->currentData().toString();
    encoderCombo_->blockSignals(true);
    encoderCombo_->clear();
    encoderCombo_->addItem(tr("Auto (best available)"), QStringLiteral("auto"));
    encoderCombo_->addItem(tr("Software only"), QStringLiteral("software"));
    std::string codec;
    if (auto preset = presetById(presetId().toStdString())) codec = preset->videoCodec;
    if (isHardwareCodec(codec)) {
        for (const auto& c : cachedEncoderCapabilities()) {
            if (!c.available || c.codec != codec) continue;
            QString label = QString::fromStdString(c.encoderName + " (" + encoderVendorName(c.vendor) + ")");
            encoderCombo_->addItem(label, QString::fromStdString(c.encoderName));
        }
    }
    int idx = encoderCombo_->findData(keep);
    encoderCombo_->setCurrentIndex(idx >= 0 ? idx : 0);
    encoderCombo_->blockSignals(false);
}

void ExportDialog::setSequenceInfo(const std::string&, bool hasInOut) {
    rangeCheck_->setChecked(hasInOut);
    rangeCheck_->setEnabled(hasInOut);
}
void ExportDialog::setForceCpuDefault(bool forceCpu) { forceCpuCheck_->setChecked(forceCpu); }
QString ExportDialog::outputPath() const { return outputEdit_->text(); }
QString ExportDialog::presetId() const { return presetCombo_->currentData().toString(); }
bool ExportDialog::useRange() const { return rangeCheck_->isChecked(); }
QString ExportDialog::encoder() const { return encoderCombo_->currentData().toString(); }
QString ExportDialog::rateControl() const { return rateControlCombo_->currentData().toString(); }
int ExportDialog::bitrateKbps() const { return bitrateSpin_->value(); }
int ExportDialog::quality() const { return qualitySpin_->value(); }
bool ExportDialog::forceCpuCompositor() const { return forceCpuCheck_->isChecked(); }
ExportJob ExportDialog::buildJob() const {
    ExportJob job;
    job.id = ("export-" + QString::number(QDateTime::currentMSecsSinceEpoch())).toStdString();
    job.outputPath = outputPath().toStdString();
    job.presetId = presetId().toStdString();
    job.encoder = encoder().toStdString();
    job.rateControl = rateControl().toStdString();
    job.bitrateKbps = bitrateKbps();
    job.quality = quality();
    job.forceCpuCompositor = forceCpuCompositor();
    return job;
}

// ---------------------------------------------------------------- Preferences
PreferencesDialog::PreferencesDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Preferences"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    snapCheck_ = new QCheckBox(tr("Enable snapping"), this);
    snapSpin_ = new QSpinBox(this);
    snapSpin_->setRange(0, 2000);
    snapSpin_->setSuffix(" ms");
    scaleSpin_ = new QDoubleSpinBox(this);
    scaleSpin_->setRange(0.1, 2.0);
    scaleSpin_->setSingleStep(0.05);
    cacheSpin_ = new QSpinBox(this);
    cacheSpin_->setRange(16, 8192);
    cacheSpin_->setSuffix(" MB");
    forceCpuCheck_ = new QCheckBox(tr("Use CPU compositor for exports (disable GPU)"), this);
    forceCpuCheck_->setObjectName("prefsExportForceCpuCheck");
    form->addRow(snapCheck_);
    form->addRow(tr("Snap threshold"), snapSpin_);
    form->addRow(tr("Preview scale"), scaleSpin_);
    form->addRow(tr("Frame cache size"), cacheSpin_);
    form->addRow(forceCpuCheck_);
    layout->addLayout(form);

    layout->addWidget(new QLabel(tr("Keyboard shortcuts (action → key sequence)"), this));
    shortcutsTable_ = new QTableWidget(0, 2, this);
    shortcutsTable_->setHorizontalHeaderLabels({tr("Action"), tr("Shortcut")});
    shortcutsTable_->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(shortcutsTable_);

    auto* buttons = new QHBoxLayout();
    auto* cancelBtn = new QPushButton(tr("Cancel"), this);
    auto* okBtn = new QPushButton(tr("Apply"), this);
    buttons->addWidget(cancelBtn);
    buttons->addStretch();
    buttons->addWidget(okBtn);
    layout->addLayout(buttons);
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
    connect(okBtn, &QPushButton::clicked, this, [this] {
        applyToProject();
        accept();
    });
}

void PreferencesDialog::setProject(Project* project) {
    project_ = project;
    if (!project_) return;
    auto pref = [&](const char* key, const char* fallback) {
        auto it = project->preferences.find(key);
        return it == project->preferences.end() ? std::string(fallback) : it->second;
    };
    snapCheck_->setChecked(pref("snap_enabled", "true") == "true");
    snapSpin_->setValue(static_cast<int>(std::stoll(pref("snap_threshold_us", "150000"))) / 1000);
    scaleSpin_->setValue(std::stod(pref("preview_scale", "1.0")));
    cacheSpin_->setValue(128);
    forceCpuCheck_->setChecked(preferenceIsTrue(*project, "export_force_cpu"));
    shortcutsTable_->setRowCount(static_cast<int>(project->shortcuts.size()));
    int row = 0;
    for (const auto& kv : project->shortcuts) {
        shortcutsTable_->setItem(row, 0, new QTableWidgetItem(QString::fromStdString(kv.first)));
        shortcutsTable_->setItem(row, 1, new QTableWidgetItem(QString::fromStdString(kv.second)));
        ++row;
    }
}

void PreferencesDialog::applyToProject() {
    if (!project_) return;
    project_->preferences["snap_enabled"] = snapCheck_->isChecked() ? "true" : "false";
    project_->preferences["snap_threshold_us"] = std::to_string(snapSpin_->value() * 1000);
    project_->preferences["preview_scale"] = std::to_string(scaleSpin_->value());
    project_->preferences["cache_mb"] = std::to_string(cacheSpin_->value());
    project_->preferences["export_force_cpu"] = forceCpuCheck_->isChecked() ? "1" : "0";
    project_->shortcuts.clear();
    for (int row = 0; row < shortcutsTable_->rowCount(); ++row) {
        auto* a = shortcutsTable_->item(row, 0);
        auto* b = shortcutsTable_->item(row, 1);
        if (a && b) project_->shortcuts[a->text().toStdString()] = b->text().toStdString();
    }
}

bool PreferencesDialog::snapEnabled() const { return snapCheck_->isChecked(); }
int PreferencesDialog::snapThresholdUs() const { return snapSpin_->value() * 1000; }
double PreferencesDialog::previewScale() const { return scaleSpin_->value(); }
std::size_t PreferencesDialog::cacheSizeMB() const { return static_cast<std::size_t>(cacheSpin_->value()); }
bool PreferencesDialog::exportForceCpu() const { return forceCpuCheck_->isChecked(); }

// ---------------------------------------------------------------- About
AboutDialog::AboutDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("About VIER"));
    auto* layout = new QVBoxLayout(this);
    auto* text = new QLabel(
        tr("<h2>VIER 0.1.0</h2>"
           "<p>A non-linear video editor built with C++20, Qt 6 and FFmpeg.</p>"
           "<h3>AI Disclosure</h3>"
           "<p>This software was built with AI assistance (Muse Ember 1.1 Free, "
           "OpenCode provider). Every source file generated with AI carries a "
           "“Generated with …; reviewed by: …” header. The full, per-model "
           "contribution table and session log live in <b>README.md</b> "
           "(“AI Disclosure”) and <b>docs/AI_CONTRIBUTIONS.md</b> in the "
           "repository. No human review has been recorded yet for most files; "
           "see “Known limitations” in the README.</p>"
           "<p>AI-generated sample assets (procedural tone/gradient sample "
           "project) are listed in ASSETS.md. Third-party components are "
           "listed in THIRD_PARTY.md.</p>"),
        this);
    text->setWordWrap(true);
    text->setTextInteractionFlags(Qt::TextSelectableByMouse);
    layout->addWidget(text);
    auto* ok = new QPushButton(tr("OK"), this);
    connect(ok, &QPushButton::clicked, this, &QDialog::accept);
    layout->addWidget(ok);
}

} // namespace vier
