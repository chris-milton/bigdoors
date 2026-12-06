// bigdoors — telescoping stage doors, hauled open and shut by hand on a rope.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>
#include <QUrl>
#include <QtQml>
#include <cmath>

#include "backend.h"
#include "doorview.h"
#include "theme.h"
#include "translator.h"

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("bigdoors");
    app.setApplicationVersion("0.2.1");

    // Matches the window to bigdoors.desktop, so the compositor (Wayland app_id)
    // and the launcher pick up the installed icon. The compiled-in copy covers
    // a run from build/, and needs qt6-svg's icon engine.
    app.setDesktopFileName("bigdoors");
    app.setWindowIcon(QIcon::fromTheme("bigdoors", QIcon(":/bigdoors.svg")));

    QQuickStyle::setStyle("Material");
    qmlRegisterType<DoorView>("BigDoors", 1, 0, "DoorView");

    // Installed before anything is translated, and every qsTr() binding is
    // re-evaluated when the Omarchy language changes.
    Translator translator;
    app.installTranslator(&translator);

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    QObject::connect(&translator, &Translator::changed, &engine, &QQmlEngine::retranslate);
    engine.rootContext()->setContextProperty("translator", &translator);
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // `omarchy agent look app` runs the app offscreen with these set, to see
    // the window without a display: size it to OMARCHY_LOOK_SIZE when given,
    // press the keys in OMARCHY_LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("OMARCHY_LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("OMARCHY_LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("OMARCHY_LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
        for (int i = 0; i < keys.size(); ++i) {
            QTimer::singleShot(800 + i * 300, &app, [&engine, key = QKeySequence(keys[i])] {
                for (QObject *shortcut : engine.rootObjects().constFirst()->findChildren<QObject *>()) {
                    if (qstrcmp(shortcut->metaObject()->className(), "QQuickShortcut") == 0
                        && shortcut->property("enabled").toBool()
                        && QKeySequence(shortcut->property("sequence").toString()) == key) {
                        QMetaObject::invokeMethod(shortcut, "activated");
                        break;
                    }
                }
            });
        }
        // BIGDOORS_LOOK_HAUL holds a haul (seconds; negative hauls shut)
        // from the start, to see the doors on the move.
        if (const double haul = qEnvironmentVariable("BIGDOORS_LOOK_HAUL").toDouble(); haul != 0) {
            backend.setHaul(haul > 0 ? 1 : -1);
            QTimer::singleShot(int(std::abs(haul) * 1000), &app, [&backend] { backend.setHaul(0); });
        }
        // BIGDOORS_LOOK_PRIZE puts that behind the doors, and
        // BIGDOORS_LOOK_OPEN starts with them hauled all the way open, to
        // see it.
        if (const QString prize = qEnvironmentVariable("BIGDOORS_LOOK_PRIZE"); !prize.isEmpty())
            backend.setPrize(prize);
        if (qEnvironmentVariableIsSet("BIGDOORS_LOOK_OPEN")) {
            backend.setHaul(1);
            for (int k = 0; k < 800; ++k)
                backend.advance(0.01);
            backend.setHaul(0);
            for (int k = 0; k < 500; ++k)
                backend.advance(0.01);
        }
        const int delay = qEnvironmentVariableIsSet("OMARCHY_LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("OMARCHY_LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
