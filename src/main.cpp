#include "backend.h"
#include "cli.h"
#include "portalfilepicker.h"
#include "theme.h"
#include "translator.h"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

int main(int argc, char *argv[])
{
    // Inspect argv directly because CLI mode must set offscreen before QGuiApplication exists.
    QStringList args;
    for (int i = 0; i < argc; ++i)
        args << QString::fromLocal8Bit(argv[i]);
    if (Cli::isCli(args))
        qputenv("QT_QPA_PLATFORM", "offscreen");

    QGuiApplication app(argc, argv);
    app.setApplicationName("Pro Cam Studio");
    app.setApplicationDisplayName("Pro Cam Studio");
    app.setDesktopFileName("procamstudio");
    QQuickStyle::setStyle("Material");

    Backend backend;
    Theme theme;
    Translator translator;
    PortalFilePicker filePicker;

    if (Cli::isCli(args))
        return Cli::run(app, backend, args);
    if (args.value(1) == "open")
        args.removeAt(1);

    QQmlApplicationEngine engine;
    engine.addImageProvider("preview", new PreviewImageProvider(&backend));
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("filePicker", &filePicker);
    engine.load(QUrl(QStringLiteral("qrc:/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
