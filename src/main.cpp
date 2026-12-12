// Big Doors: telescoping stage doors with no motor, hauled open and shut by
// hand on a rope, simulated.

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QLocale>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>

#include "appinfo.h"
#include "backend.h"
#include "launchoptions.h"

namespace {

// Hauls the doors all the way open and lets them come to rest, at once.
void standOpen(Backend &backend) {
    backend.setHaul(1);
    for (int i = 0; i < 800; ++i)
        backend.advance(0.01);
    backend.setHaul(0);
    for (int i = 0; i < 500; ++i)
        backend.advance(0.01);
}

} // namespace

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    // The window's size and place are kept in the registry, under
    // HKEY_CURRENT_USER\Software\Big Doors\bigdoors.
    QCoreApplication::setOrganizationName(APP_DISPLAY_NAME);
    QCoreApplication::setApplicationName(APP_NAME);
    QCoreApplication::setApplicationVersion(APP_VERSION);
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));
    QQuickStyle::setStyle("FluentWinUI3");

    // Beyond the shared options, two for setting the stage before a
    // screenshot: what stands behind the doors, and the doors open on it.
    QCommandLineParser parser;
    LaunchOptions::declare(parser);
    parser.addOptions({
        {"prize", "Put <key> behind the doors (mystery, host, car, dinette, lounge, trip, empty).", "key"},
        {"open", "Start with the doors hauled open."},
    });
    parser.process(app);
    const LaunchOptions options = LaunchOptions::read(parser);

    Backend backend;
    if (parser.isSet("prize"))
        backend.setPrize(parser.value("prize"));
    if (parser.isSet("open"))
        standOpen(backend);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.loadFromModule(APP_NAME, "Main");
    if (engine.rootObjects().isEmpty())
        return EXIT_FAILURE;
    options.apply(engine);
    return app.exec();
}
