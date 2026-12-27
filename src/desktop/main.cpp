#include "desktop/main_window.hpp"
#include <QApplication>
#include <QTimer>
int main(int argc, char** argv) {
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("CapSnagit"));
    app.setApplicationVersion(QStringLiteral("0.14.0"));
    app.setOrganizationName(QStringLiteral("CapSnagit"));
    capsnag::MainWindow window;
    window.show();
    if (app.arguments().contains(QStringLiteral("--smoke-test")))
        QTimer::singleShot(100, &app, &QApplication::quit);
    return app.exec();
}
