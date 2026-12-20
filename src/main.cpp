#include "I18n.h"
#include "MainWindow.h"
#include "ShellIntegration.h"
#include "SingleInstance.h"
#include "Theme.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QIcon>

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("BatCut"));
    QApplication::setOrganizationName(QStringLiteral("BatCut"));
    QApplication::setApplicationVersion(QStringLiteral(BATCUT_VERSION));
    QApplication::setWindowIcon(QIcon(QStringLiteral(":/logo.png")));
    // En Linux el escritorio toma el icono de batcut.desktop, no de la ventana
    QGuiApplication::setDesktopFileName(QStringLiteral("batcut"));
    I18n::install(app); // inglés por defecto; español desde Archivo › Preferencias

    QCommandLineParser parser;
    parser.setApplicationDescription(QCoreApplication::translate("main", "BatCut: editor de video y audio con FFmpeg"));
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument(QCoreApplication::translate("main", "rutas"),
                                 QCoreApplication::translate("main", "Un archivo abre el editor; varios archivos o "
                                                                     "carpetas van a «Convertir varios»."),
                                 QStringLiteral("[rutas...]"));
    const QCommandLineOption batch(QStringLiteral("batch"),
                                   QCoreApplication::translate("main", "Añadir las rutas a «Convertir varios»."));
    const QCommandLineOption newWindow(QStringLiteral("new-window"),
                                       QCoreApplication::translate("main", "Abrir una ventana nueva aunque ya haya otra."));
    parser.addOption(batch);
    parser.addOption(newWindow);
    parser.process(app);

    // Si ya hay una ventana de BatCut, la petición se le pasa a ella (como en BatCode)
    const QStringList paths = parser.positionalArguments();
    SingleInstance instance;
    if (!parser.isSet(newWindow) && !instance.start(paths, parser.isSet(batch)))
        return 0;
    ShellIntegration::refreshIfRegistered();   // si se movió el ejecutable, el Explorador lo sigue

    Theme::apply(app);
    MainWindow window;
    window.show();
    QObject::connect(&instance, &SingleInstance::openRequested, &window,
                     [&window](const QStringList &requested, bool toBatch) {
                         if (!requested.isEmpty())
                             window.openPaths(requested, toBatch);
                         if (window.isMinimized())
                             window.showNormal();
                         window.raise();
                         window.activateWindow();
                     });
    if (!paths.isEmpty())
        window.openPaths(paths, parser.isSet(batch));
    return app.exec();
}
