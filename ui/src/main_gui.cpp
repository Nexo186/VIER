// Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
#include "vier/ui/main_window.hpp"

#include <QApplication>
#include <QTimer>

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName("VIER");
    app.setOrganizationName("VIER");
    vier::MainWindow window;
    window.show();
    // CI smoke: VIER_SMOKE=1 quits shortly after first paint (offscreen-safe).
    if (qEnvironmentVariableIsSet("VIER_SMOKE")) {
        QTimer::singleShot(800, &app, &QCoreApplication::quit);
    }
    // Optional: first positional arg is a project to open.
    QStringList args = app.arguments();
    if (args.size() > 1 && !args[1].startsWith('-')) {
        window.openProjectFile(args[1].toStdString());
    }
    return app.exec();
}
