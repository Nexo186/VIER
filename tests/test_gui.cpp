// Generated with SubQ Savant 1.4 Free; reviewed by: not yet reviewed
// QTest automation for the Qt widgets (run with QT_QPA_PLATFORM=offscreen).
#include "vier/core/commands.hpp"
#include "vier/core/timeline.hpp"
#include "vier/ui/main_window.hpp"
#include "vier/ui/panels.hpp"

#include <QAction>
#include <QComboBox>
#include <QDockWidget>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QToolButton>
#include <QtTest>

using namespace vier;

class GuiTests : public QObject {
    Q_OBJECT
private slots:
    void mediaBinFiltersBySearch() {
        Project p = Project::createDefault("bin");
        MediaAsset a;
        a.id = "a1";
        a.name = "alpha";
        MediaAsset b;
        b.id = "a2";
        b.name = "beta";
        p.assets = {a, b};
        MediaBinWidget bin;
        bin.setProject(&p);
        auto* list = bin.findChild<QListWidget*>();
        QVERIFY(list);
        QCOMPARE(list->count(), 2);
        auto* search = bin.findChild<QLineEdit*>();
        QVERIFY(search);
        search->setText("alp");
        QCOMPARE(list->count(), 1);
        search->clear();
        QCOMPARE(list->count(), 2);
    }

    void inspectorEditsSelectedClip() {
        Project p = Project::createDefault("insp");
        Sequence* seq = p.activeSequence();
        MediaAsset a;
        a.id = "a1";
        a.kind = MediaKind::Video;
        p.assets.push_back(a);
        std::string cid = timeline::addClip(*seq, seq->tracks[0].id, a.id, 0, 0, secondsToUs(3), p);
        History history;
        InspectorWidget inspector;
        inspector.attach(&p, &history);
        inspector.setSelectedClips({cid}, secondsToUs(1));
        auto* opacity = inspector.findChild<QSlider*>("opacitySlider");
        QVERIFY(opacity);
        opacity->setValue(40);
        QCOMPARE(seq->findClip(cid)->opacity, 0.4);
        auto* blend = inspector.findChild<QComboBox*>("blendCombo");
        QVERIFY(blend);
        blend->setCurrentText("multiply");
        QVERIFY(seq->findClip(cid)->blend == BlendMode::Multiply);
    }

    void multicamSwitchesAndAssignsAngles() {
        Project p = Project::createDefault("mc");
        Sequence* seq = p.activeSequence();
        MediaAsset a;
        a.id = "a1";
        a.name = "Cam A";
        a.kind = MediaKind::Video;
        MediaAsset b;
        b.id = "a2";
        b.name = "Cam B";
        b.kind = MediaKind::Video;
        p.assets = {a, b};
        std::string cid = timeline::addClip(*seq, seq->tracks[0].id, a.id, 0, 0, secondsToUs(5), p);
        Clip* clip = seq->findClip(cid);
        QVERIFY(clip);
        if (!clip) return;
        clip->multicamGroupId = "mc-1";
        clip->multicamAssets["0"] = "a1";
        clip->multicamAssets["1"] = "a2";

        History history;
        MulticamWidget panel;
        panel.attach(&p, &history, seq);
        panel.setSelectedClip(cid);
        QPushButton* angle2 = nullptr;
        for (auto* b : panel.findChildren<QPushButton*>())
            if (b->text().contains("Angle 2")) angle2 = b;
        QVERIFY(angle2);
        angle2->click();
        QCOMPARE(seq->findClip(cid)->multicamAngle, 1);
        QVERIFY(seq->findClip(cid)->assetId == "a2");
        QVERIFY(history.undo());
        QCOMPARE(seq->findClip(cid)->multicamAngle, 0);
        QVERIFY(seq->findClip(cid)->assetId == "a1");

        // Assign a bin asset to a new angle.
        panel.setSelectedClip(cid);
        auto* combo = panel.findChild<QComboBox*>();
        auto* spin = panel.findChild<QSpinBox*>();
        QVERIFY(combo && spin);
        combo->setCurrentIndex(combo->findData(QString("a2")));
        spin->setValue(2);
        QPushButton* assign = nullptr;
        for (auto* b : panel.findChildren<QPushButton*>())
            if (b->text() == "Assign") assign = b;
        QVERIFY(assign);
        assign->click();
        QVERIFY(seq->findClip(cid)->multicamAssets["2"] == "a2");
    }

    void mainWindowHasNewControls() {
        MainWindow window;
        bool hasProxy = false;
        for (auto* b : window.findChildren<QToolButton*>())
            if (b->text() == "Proxy") hasProxy = true;
        QVERIFY(hasProxy);
        bool hasGpuAction = false, hasForceProxy = false;
        for (auto* a : window.findChildren<QAction*>()) {
            if (a->text() == "GPU Compositing") hasGpuAction = true;
            if (a->text().contains("Force Proxies")) hasForceProxy = true;
        }
        QVERIFY(hasGpuAction);
        QVERIFY(hasForceProxy);
        bool hasMulticamDock = false;
        for (auto* d : window.findChildren<QDockWidget*>())
            if (d->windowTitle() == "Multicam") hasMulticamDock = true;
        QVERIFY(hasMulticamDock);
    }
};

QTEST_MAIN(GuiTests)
#include "test_gui.moc"
