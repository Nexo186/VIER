// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/ui/dialogs.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

namespace vier {

// ---------------------------------------------------------------- Export
ExportDialog::ExportDialog(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Export"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout();
    presetCombo_ = new QComboBox(this);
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
    form->addRow(rangeCheck_);
    layout->addLayout(form);
    statusLabel_ = new QLabel(this);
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
        ExportJob job;
        job.id = ("export-" + QString::number(presetCombo_->currentIndex())).toStdString();
        job.outputPath = outputPath().toStdString();
        job.presetId = presetId().toStdString();
        statusLabel_->setText(tr("Queued…"));
        emit exportRequested(job);
    });
}

void ExportDialog::setSequenceInfo(const std::string&, bool hasInOut) {
    rangeCheck_->setChecked(hasInOut);
    rangeCheck_->setEnabled(hasInOut);
}
QString ExportDialog::outputPath() const { return outputEdit_->text(); }
QString ExportDialog::presetId() const { return presetCombo_->currentData().toString(); }
bool ExportDialog::useRange() const { return rangeCheck_->isChecked(); }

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
    form->addRow(snapCheck_);
    form->addRow(tr("Snap threshold"), snapSpin_);
    form->addRow(tr("Preview scale"), scaleSpin_);
    form->addRow(tr("Frame cache size"), cacheSpin_);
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
