#include <QApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QMetaObject>
#include "mainwindow.h"

int main(int argc, char *argv[]) {
    QApplication app(argc, argv);
    QApplication::setApplicationName("SimpleEditor");
    QApplication::setApplicationDisplayName("SimpleEditor");
    QApplication::setApplicationVersion("1.1.2");
    QApplication::setOrganizationName("SimpleEditor");

    // Wayland: matches simpleeditor.desktop and gives the window a stable app_id.
    QGuiApplication::setDesktopFileName("simpleeditor");
    QApplication::setWindowIcon(QIcon(":/simpleeditor.svg"));

    MainWindow window;
    window.setWindowTitle("SimpleEditor");

    bool showHelpOnStart = false;
    if (argc > 1) {
        QString arg = QString::fromLocal8Bit(argv[1]);
        if (arg == "--help" || arg == "-h")
            showHelpOnStart = true;
        else
            window.openPath(arg);
    }

    window.show();

    if (showHelpOnStart)
        QMetaObject::invokeMethod(&window, "showHelp", Qt::QueuedConnection);

    return app.exec();
}
