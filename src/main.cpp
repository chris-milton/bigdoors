// bigdoors — telescoping stage doors, hauled open and shut by hand on a rope.

#include <QGuiApplication>
#include <QIcon>
#include <QKeySequence>
#include <QLocale>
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

int main(int argc, char *argv[]) {
    QGuiApplication app(argc, argv);
    app.setApplicationName("bigdoors");
    app.setApplicationVersion("0.2.1");

    // Settings (the window's size and place) live in the registry, under
    // HKEY_CURRENT_USER\Software\Big Doors.
    app.setOrganizationName("Big Doors");

    // On Windows the title bar and taskbar take the icon the .exe carries; on
    // Linux the .desktop file names it, and the compiled-in SVG covers a run
    // from the build folder.
    app.setDesktopFileName("bigdoors");
#ifndef Q_OS_WIN
    app.setWindowIcon(QIcon::fromTheme("bigdoors", QIcon(":/bigdoors.svg")));
#endif

    // Fluent (WinUI 3) controls, which follow the system's light or dark mode
    // and accent as the Theme does. QT_QUICK_CONTROLS_STYLE still overrides it.
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE"))
        QQuickStyle::setStyle("FluentWinUI3");

    // US English throughout, numbers included.
    QLocale::setDefault(QLocale(QLocale::English, QLocale::UnitedStates));

    qmlRegisterType<DoorView>("BigDoors", 1, 0, "DoorView");

    Theme theme;
    Backend backend;

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("theme", &theme);
    engine.rootContext()->setContextProperty("backend", &backend);
    engine.load(QUrl("qrc:/bigdoors/Main.qml"));
    if (engine.rootObjects().isEmpty())
        return 1;

    // For screenshots with nobody at the keyboard (the README's, or to check a
    // change): with LOOK_SCREENSHOT set, size the window to LOOK_SIZE when given,
    // press the keys in LOOK_KEYS through the window's Shortcuts,
    // save it once it has settled, and quit.
    if (const QString shot = qEnvironmentVariable("LOOK_SCREENSHOT"); !shot.isEmpty()) {
        const QStringList size = qEnvironmentVariable("LOOK_SIZE").split('x');
        if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()); window && size.size() == 2)
            window->resize(size[0].toInt(), size[1].toInt());
        const QStringList keys = qEnvironmentVariable("LOOK_KEYS").split(' ', Qt::SkipEmptyParts);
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
        const int delay = qEnvironmentVariableIsSet("LOOK_DELAY_MS") ? qEnvironmentVariableIntValue("LOOK_DELAY_MS") : 1500;
        QTimer::singleShot(800 + keys.size() * 300 + delay, &app, [&engine, shot] {
            if (auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst()))
                window->grabWindow().save(shot);
            QCoreApplication::quit();
        });
    }

    return app.exec();
}
