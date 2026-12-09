// Tavrynexo ISO (Linux / Qt 6) - entry point
#include <QApplication>
#include <QFileInfo>
#include <QGuiApplication>
#include <QTimer>

#include "mainwindow.h"

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Tavrynexo ISO"));
    QApplication::setOrganizationName(QStringLiteral("Tavrynexo"));
    QApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    QGuiApplication::setDesktopFileName(QStringLiteral("io.github.radwanalmsora.TavrynexoISO"));

    const QStringList args = app.arguments();
    const bool smoke = args.contains(QStringLiteral("--smoke-test")); // used by CI: start, show, quit

    MainWindow w;
    w.show();
    if (smoke) {
        QTimer::singleShot(600, &app, &QApplication::quit);
    } else {
        for (int i = 1; i < args.size(); ++i) {
            if (!args[i].startsWith(QLatin1Char('-')) && QFileInfo(args[i]).isFile()) {
                w.openImageFile(args[i]);
                break;
            }
        }
    }
    return app.exec();
}
