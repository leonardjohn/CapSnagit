#include "desktop/main_window.hpp"
#include "desktop/object_capture.hpp"
#include <cstring>
#include <QApplication>
#include <QTimer>
int main(int argc, char** argv) {
#ifdef Q_OS_WIN
    if(argc>=2&&std::strcmp(argv[1],"--internal-object-capture")==0)return capsnag::runObjectCaptureChild(argc,argv);
#endif
    QApplication app(argc, argv);
    app.setApplicationName(QStringLiteral("CapSnagit"));
    app.setApplicationVersion(QStringLiteral("0.20.0"));
    app.setOrganizationName(QStringLiteral("CapSnagit"));
    capsnag::MainWindow window;
    window.show();
    if (app.arguments().contains(QStringLiteral("--smoke-test")))
        QTimer::singleShot(100, &app, &QApplication::quit);
    return app.exec();
}
