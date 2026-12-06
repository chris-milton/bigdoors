#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalServer>
#include <QLocalSocket>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtQml>
#include <QtTest>
#include <cmath>

#include "backend.h"
#include "doors.h"
#include "doorview.h"
#include "prizes.h"
#include "theme.h"
#include "translator.h"

namespace {

bool write(const QString &path, const QByteArray &contents) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
}

int lines(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll().count('\n') : 0;
}

// The window's item with this objectName. What a Repeater, ListView or Loader
// makes isn't a QObject child of the window, so findChild never finds it; walk
// the items instead. Popups aren't items: find those with findChild.
QQuickItem *item(QQuickItem *from, const QString &name) {
    for (auto *child : from->childItems()) {
        if (child->objectName() == name)
            return child;
        if (auto *found = item(child, name))
            return found;
    }
    return nullptr;
}

// A hyprctl that answers with response.json beside it and counts its calls.
QString fakeHyprctl(const QString &directory) {
    const QString command = directory + "/hyprctl";
    write(command, "#!/bin/bash\necho >> '" + directory.toUtf8() + "/calls'\ncat '" + directory.toUtf8()
                       + "/response.json'\n");
    QFile::setPermissions(command, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
    return command;
}

QJsonObject readCatalog(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(file.readAll()).object() : QJsonObject();
}

// The placeholders in a text, sorted: %1 to %99, and the count (%n, %Ln).
QStringList placeholders(const QString &text) {
    static const QRegularExpression placeholder("%L?(?:[1-9][0-9]?|n)");
    QStringList found;
    for (auto it = placeholder.globalMatch(text); it.hasNext();)
        found << it.next().captured();
    found.sort();
    return found;
}

// Every text the sources hand to qsTr() or tr(), and whether a call passes it
// a count. It walks the code a token at a time, so a string never hides a
// comment or the other way round, C++'s adjacent literals join, and QML's
// single quotes count. A text that isn't a literal can't be in a catalog.
QMap<QString, bool> translatables(const QString &folder, QStringList *problems) {
    QMap<QString, bool> found;
    for (const QFileInfo &info : QDir(folder).entryInfoList({"*.qml", "*.js", "*.cpp", "*.h"}, QDir::Files)) {
        QFile file(info.filePath());
        if (!file.open(QIODevice::ReadOnly))
            continue;
        const QString code = QString::fromUtf8(file.readAll());
        qsizetype i = 0;
        auto literal = [&](QString *text) {
            const QChar quote = code[i++];
            for (; i < code.size() && code[i] != quote; ++i) {
                if (code[i] == '\\' && i + 1 < code.size()) {
                    const QChar escaped = code[++i];
                    const int digits = escaped == 'u' ? 4 : escaped == 'x' ? 2 : 0;
                    bool hex = false;
                    const ushort unit = code.mid(i + 1, digits).toUShort(&hex, 16);
                    if (digits && hex) {
                        *text += QChar(unit);
                        i += digits;
                    } else {
                        *text += escaped == 'n' ? QChar('\n') : escaped == 't' ? QChar('\t') : escaped;
                    }
                } else {
                    *text += code[i];
                }
            }
            ++i;
        };
        auto skipSpace = [&] {
            while (i < code.size() && code[i].isSpace())
                ++i;
        };
        while (i < code.size()) {
            const QChar c = code[i];
            if (code.mid(i, 2) == "//") {
                i = code.indexOf('\n', i);
                if (i < 0)
                    break;
            } else if (code.mid(i, 2) == "/*") {
                i = code.indexOf("*/", i + 2);
                if (i < 0)
                    break;
                i += 2;
            } else if (c == '"' || c == '\'') {
                QString skipped;
                literal(&skipped);
            } else if (c.isLetter() || c == '_') {
                const qsizetype start = i;
                while (i < code.size() && (code[i].isLetterOrNumber() || code[i] == '_'))
                    ++i;
                const QString word = code.mid(start, i - start);
                skipSpace();
                if ((word != "qsTr" && word != "tr") || i >= code.size() || code[i] != '(')
                    continue;
                ++i;
                skipSpace();
                if (i >= code.size() || (code[i] != '"' && code[i] != '\'')) {
                    *problems << info.fileName() + ": not a literal: " + code.mid(start, 40);
                    continue;
                }
                QString text;
                do {
                    literal(&text);
                    skipSpace();
                } while (i < code.size() && code[i] == '"');
                // The arguments after the text, to the call's closing parenthesis.
                int depth = 0, commas = 0;
                while (i < code.size()) {
                    const QChar d = code[i];
                    if (d == '"' || d == '\'') {
                        QString skipped;
                        literal(&skipped);
                        continue;
                    }
                    if (d == '(' || d == '[' || d == '{')
                        ++depth;
                    else if ((d == ')' || d == ']' || d == '}') && depth-- == 0)
                        break;
                    else if (d == ',' && depth == 0)
                        ++commas;
                    ++i;
                }
                found[text] = found.value(text) || commas >= 2;
            } else {
                ++i;
            }
        }
    }
    return found;
}

} // namespace

class BigDoorsTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Material");
        qmlRegisterType<DoorView>("BigDoors", 1, 0, "DoorView");
    }

    // Shut, each half's panels cover it from the centre to the jamb, each
    // overlapping the next by the same hand's width, whatever their count.
    void panelsCoverTheOpeningShut() {
        for (int n = Doors::MinPanels; n <= Doors::MaxPanels; ++n) {
            Doors d;
            Doors::Settings s;
            s.panels = n;
            d.configure(s);
            QCOMPARE(d.panels(), n);
            for (int h = 0; h < 2; ++h) {
                QCOMPARE(d.position(h, 0), 0.0);
                QVERIFY(qFuzzyCompare(d.position(h, n - 1) + d.panelWidth(), Doors::HalfWidth));
                for (int i = 0; i + 1 < n; ++i)
                    QVERIFY(qFuzzyCompare(d.position(h, i) + d.panelWidth() - d.position(h, i + 1), Doors::Overlap));
            }
            QCOMPARE(d.clearWidth(), 0.0);
        }
        Doors d;
        Doors::Settings s;
        s.panels = 40;
        d.configure(s);
        QCOMPARE(d.panels(), Doors::MaxPanels);
    }

    // Hauled open, the lead panel runs in behind its neighbour, and only
    // when it is all the way behind does it strike that panel and push it
    // on, and so on out to the jamb panel, until the whole stack stands in
    // the wings.
    void openingCascadesPanelByPanel() {
        for (int n : {2, 4, 6}) {
            Doors d;
            Doors::Settings s;
            s.panels = n;
            d.configure(s);
            d.setHaul(1);
            std::vector<double> started(std::size_t(n), -1);
            started[0] = 0;
            std::vector<bool> struckBy(std::size_t(n), false);
            for (int k = 0; k < 15000 && d.openFraction() < 0.999; ++k) {
                d.advance(0.001);
                for (const auto &strike : d.takeStrikes())
                    if (strike.half == 1 && !strike.pickup && strike.panel >= 0 && strike.panel < n - 1)
                        struckBy[std::size_t(strike.panel)] = true;
                for (int i = 1; i < n; ++i) {
                    if (started[std::size_t(i)] < 0 && d.position(1, i) > d.closedPosition(i) + 1e-4) {
                        started[std::size_t(i)] = d.time();
                        // It moved only once the panel inward was all the
                        // way behind it.
                        QVERIFY2(d.position(1, i - 1) > d.position(1, i) - 0.01,
                                 qPrintable(QString("%1 panels: panel %2 moved with panel %3 still %4 m short")
                                                .arg(n)
                                                .arg(i)
                                                .arg(i - 1)
                                                .arg(d.position(1, i) - d.position(1, i - 1))));
                    }
                }
            }
            // Held through the stack's landing, then let go.
            d.advance(1.5);
            d.setHaul(0);
            d.advance(3);
            QVERIFY2(d.openFraction() > 0.999, qPrintable(QString("%1 panels only %2 open").arg(n).arg(d.openFraction())));
            for (int i = 1; i < n; ++i) {
                QVERIFY(started[std::size_t(i)] > started[std::size_t(i - 1)]);
                QVERIFY(struckBy[std::size_t(i - 1)]);
            }
            for (int h = 0; h < 2; ++h)
                for (int i = 0; i < n; ++i)
                    QVERIFY2(std::abs(d.position(h, i) - d.openPosition()) < 0.02,
                             qPrintable(QString("%1 panels: panel %2 at %3").arg(n).arg(i).arg(d.position(h, i))));
        }
    }

    // Hauled shut, the lead panel runs out from behind the stack, and each
    // panel is snatched up on its pickup only when the one inward has run
    // out to it; the panels never part far enough to show a gap, and the
    // doors end shut.
    void closingDragsPanelsOnThePickups() {
        Doors d;
        d.setHaul(1);
        d.advance(8);
        d.setHaul(0);
        d.advance(4);
        QVERIFY(d.openFraction() > 0.999);
        const int n = d.panels();
        d.setHaul(-1);
        std::vector<double> started(std::size_t(n), -1);
        started[0] = 0;
        for (int k = 0; k < 15000; ++k) {
            d.advance(0.001);
            for (int h = 0; h < 2; ++h)
                for (int i = 0; i + 1 < n; ++i) {
                    const double gap = d.position(h, i + 1) - d.position(h, i);
                    QVERIFY2(gap > -0.002 && gap < d.pitch() + 0.002, qPrintable(QString("gap %1").arg(gap)));
                }
            for (int i = 1; i < n; ++i)
                if (started[std::size_t(i)] < 0 && d.position(1, i) < d.openPosition() - 1e-4) {
                    started[std::size_t(i)] = d.time();
                    QVERIFY(d.position(1, i) - d.position(1, i - 1) > d.pitch() - 0.01);
                }
        }
        d.setHaul(0);
        d.advance(5);
        QVERIFY2(d.openFraction() < 0.01, qPrintable(QString("still %1 open").arg(d.openFraction())));
        QVERIFY(std::abs(d.position(1, n - 1) - d.closedPosition(n - 1)) < 1e-3);
        for (int i = 1; i < n; ++i)
            QVERIFY(started[std::size_t(i)] > started[std::size_t(i - 1)]);
    }

    // There is no motor: let go of the rope and the doors coast on what the
    // haul gave them, slowing on the track's friction until they stand.
    void letGoTheyCoastAndStop() {
        Doors d;
        d.setHaul(1);
        d.advance(0.8);
        d.setHaul(0);
        const double released = d.position(1, 0);
        const double energy = d.kineticEnergy();
        QVERIFY(energy > 1);
        d.advance(1);
        QVERIFY(d.position(1, 0) > released + 0.1);
        QVERIFY(d.kineticEnergy() < energy);
        d.advance(20);
        QVERIFY(d.atRest());
        // A short haul doesn't fling them all the way open.
        QVERIFY(d.openFraction() < 0.9);
        const double stood = d.position(1, 0);
        d.advance(10);
        QCOMPARE(d.position(1, 0), stood);
    }

    // How long a steady haul takes to get the doors half open.
    static double halfOpen(Doors::Settings s) {
        Doors d;
        d.configure(s);
        d.setHaul(1);
        while (d.openFraction() < 0.5 && d.time() < 30)
            d.advance(0.01);
        return d.time();
    }

    void heavierPanelsAndAWeakerHandOpenSlower() {
        Doors::Settings normal;
        Doors::Settings heavy = normal;
        heavy.weight = 2.5;
        Doors::Settings weak = normal;
        weak.strength = 0.4;
        Doors::Settings strong = normal;
        strong.strength = 2.0;
        const double t = halfOpen(normal);
        QVERIFY(t > 0.5 && t < 5);
        QVERIFY(halfOpen(heavy) > t * 1.1);
        QVERIFY(halfOpen(weak) > t * 1.1);
        QVERIFY(halfOpen(strong) < t);
    }

    // A stiff track stops a coasting door sooner than a free one.
    void frictionShortensTheCoast() {
        auto coast = [](double friction) {
            Doors d;
            Doors::Settings s;
            s.friction = friction;
            d.configure(s);
            d.setHaul(1);
            d.advance(0.6);
            d.setHaul(0);
            d.advance(20);
            return d.position(1, 0);
        };
        QVERIFY(coast(4.0) < coast(0.5));
    }

    // Livelier bumpers throw a struck panel off harder.
    void bouncierBumpersRebound() {
        auto rebound = [](double bounce) {
            Doors d;
            Doors::Settings s;
            s.bounce = bounce;
            s.panels = 2;
            d.configure(s);
            d.setHaul(1);
            d.advance(3);
            d.setHaul(0);
            // The fastest any panel runs back toward the centre as the
            // stack lands at the end of the track.
            double back = 0;
            for (int k = 0; k < 4000; ++k) {
                d.advance(0.001);
                back = std::max(back, -d.velocity(1, 1));
            }
            return back;
        };
        QVERIFY(rebound(2.0) > rebound(0.0) + 0.05);
    }

    // The backend runs the doors only while something moves.
    void backendRunsOnlyWhileTheDoorsMove() {
        Backend backend;
        QVERIFY(!backend.running());
        backend.setHaul(1);
        QVERIFY(backend.running());
        QTRY_VERIFY_WITH_TIMEOUT(backend.openFraction() > 0.05, 3000);
        backend.setHaul(0);
        QTRY_VERIFY_WITH_TIMEOUT(!backend.running(), 15000);
        QVERIFY(backend.doors().atRest());
        QVERIFY(backend.openFraction() > 0.05);
        backend.reset();
        QCOMPARE(backend.openFraction(), 0.0);
    }

    // A new panel count rehangs the doors shut; the other settings change
    // with the doors as they stand.
    void settingsKeepToTheirRanges() {
        Backend backend;
        backend.setPanels(99);
        QCOMPARE(backend.panels(), Doors::MaxPanels);
        backend.setPanels(0);
        QCOMPARE(backend.panels(), Doors::MinPanels);
        backend.setHaul(1);
        backend.advance(1.5);
        backend.setHaul(0);
        const double open = backend.openFraction();
        QVERIFY(open > 0.1);
        backend.setFriction(3);
        backend.setWeight(2);
        QCOMPARE(backend.openFraction(), open);
        QCOMPARE(backend.friction(), 3.0);
        backend.setFriction(99);
        QCOMPARE(backend.friction(), 5.0);
        backend.setPanels(5);
        QCOMPARE(backend.openFraction(), 0.0);
    }

    // One thing stands behind the doors at a time, chosen from the list,
    // stepping round it either way; anything not on it is refused.
    void prizesStepRoundAndRefuseStrangers() {
        Backend backend;
        const QStringList keys = backend.prizes();
        QVERIFY(keys.size() >= 5);
        QCOMPARE(backend.prize(), keys.first());
        QSignalSpy changed(&backend, &Backend::prizeChanged);
        backend.stepPrize(1);
        QCOMPARE(backend.prize(), keys[1]);
        backend.stepPrize(-2);
        QCOMPARE(backend.prize(), keys.last());
        backend.stepPrize(1);
        QCOMPARE(backend.prize(), keys.first());
        backend.setPrize("a pony");
        QCOMPARE(backend.prize(), keys.first());
        backend.setPrize(keys.first());
        QCOMPARE(changed.count(), 3);
        // Choosing it touches nothing about the doors.
        QCOMPARE(backend.openFraction(), 0.0);
        QVERIFY(!backend.running());
    }

    // Each thing that can stand behind the doors draws a scene of its own,
    // and a key that isn't one draws nothing.
    void everyPrizeDrawsItsOwnScene() {
        auto draw = [](const QString &key) {
            QImage image(800, 440, QImage::Format_RGB32);
            image.fill(Qt::black);
            QPainter p(&image);
            p.setRenderHint(QPainter::Antialiasing);
            p.setTransform(QTransform(90, 0, 0, -90, 400, 420));
            Prizes::paint(&p, key, Doors::HalfWidth, Doors::Height);
            return image;
        };
        QImage blank(800, 440, QImage::Format_RGB32);
        blank.fill(Qt::black);
        QCOMPARE(draw("a pony"), blank);
        QList<QImage> scenes;
        for (const QString &key : Prizes::keys()) {
            const QImage scene = draw(key);
            QVERIFY2(scene != blank, qPrintable(key + " draws nothing"));
            for (int k = 0; k < scenes.size(); ++k)
                QVERIFY2(scene != scenes[k], qPrintable(key + " draws the same as " + Prizes::keys()[k]));
            scenes << scene;
        }
    }

    void themeFallsBack() {
        QTemporaryDir dir;
        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#FFD60A"));
        QCOMPARE(theme.accentForeground(), QColor("black"));
        QVERIFY(!theme.light());
        QCOMPARE(theme.radius(), 0);
    }

    void themeReadsThePalette() {
        QTemporaryDir dir;
        QVERIFY(QDir(dir.path()).mkpath("theme"));
        QVERIFY(write(dir.path() + "/theme/colors.toml", "mode = \"light\"\n"
                                                         "theme_type = \"dark\"\n"
                                                         "accent = \"#112233\"\n"
                                                         "bg = #fafafa # paper\n"
                                                         "foreground = '#202020'\n"
                                                         "color1 = \"#aa0000\"\n"));

        Theme theme(dir.path());
        QCOMPARE(theme.accent(), QColor("#112233"));
        QCOMPARE(theme.accentForeground(), QColor("white"));
        QCOMPARE(theme.background(), QColor("#fafafa"));
        QCOMPARE(theme.foreground(), QColor("#202020"));
        QCOMPARE(theme.colors().value("red").value<QColor>(), QColor("#aa0000"));
        QVERIFY(theme.light());
    }

    void themeAsksHyprlandAgainOnlyWhenItReloads() {
        // The fake Hyprland lives outside the theme directory, whose changes
        // the Theme also follows.
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));

        // Once on start, and once more when the event socket connects.
        Theme theme(dir.path(), nullptr, command, events.fullServerName());
        QTRY_VERIFY(events.hasPendingConnections());
        QLocalSocket *hyprland = events.nextPendingConnection();
        QTRY_COMPARE(lines(hypr.filePath("calls")), 2);
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":10}"));
        QTest::qWait(300);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        // Events arrive in pieces; only a whole configreloaded line counts.
        hyprland->write("activewindow>>kitty,~\nconfigrel");
        hyprland->flush();
        QTest::qWait(100);
        QCOMPARE(lines(hypr.filePath("calls")), 2);
        hyprland->write("oaded>>\n");
        QTRY_COMPARE(theme.radius(), 10);
        QCOMPARE(lines(hypr.filePath("calls")), 3);
    }

    void themeReachesHyprlandOnceItListens() {
        QTemporaryDir dir, hypr;
        const QString command = fakeHyprctl(hypr.path());
        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":4}"));
        Theme theme(dir.path(), nullptr, command, hypr.filePath("events.sock"));
        QTRY_COMPARE(theme.radius(), 4);

        QVERIFY(write(hypr.filePath("response.json"), "{\"int\":8}"));
        QLocalServer events;
        QVERIFY(events.listen(hypr.filePath("events.sock")));
        QTRY_VERIFY_WITH_TIMEOUT(events.hasPendingConnections(), 5000);
        QTRY_COMPARE(theme.radius(), 8);
    }

    void translatorFallsBackToEnglish() {
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("en"));
        QVERIFY(translator.translate("Main", "Save").isNull());
    }

    void translatorFollowsTheLanguageFile() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "pt-BR\n"));
        QVERIFY(write(dir.path() + "/pt.json", R"({"Save": "Guardar", "Open": "Abrir"})"));
        QVERIFY(write(dir.path() + "/pt-BR.json", R"({"Save": "Salvar"})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.language(), QString("pt-BR"));
        QCOMPARE(translator.translate("Main", "Save"), QString("Salvar"));
        QCOMPARE(translator.translate("Main", "Open"), QString("Abrir"));
        QVERIFY(translator.translate("Main", "Quit").isNull());
    }

    void translatorSeesAFirstPick() {
        // Before the first pick there is no ~/.config/omarchy to watch.
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/da.json", R"({"Save": "Gem"})"));
        Translator translator(dir.path() + "/omarchy/language", dir.path());
        QVERIFY(QDir(dir.path()).mkpath("omarchy"));
        QVERIFY(write(dir.path() + "/omarchy/language", "da\n"));
        QTRY_COMPARE(translator.translate("Main", "Save"), QString("Gem"));
    }

    void translatorPicksPluralForms() {
        QTemporaryDir dir;
        QVERIFY(write(dir.path() + "/language", "ru\n"));
        QVERIFY(write(dir.path() + "/en.json", R"({"%n clips": {"one": "%n clip", "other": "%n clips"},
                                                   "%n files": {"one": "%n file", "other": "%n files"}})"));
        QVERIFY(write(dir.path() + "/ru.json", R"({"%n clips": {"one": "%n клип", "few": "%n клипа", "many": "%n клипов", "other": "%n клипа"}})"));

        Translator translator(dir.path() + "/language", dir.path());
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 21), QString("%n клип"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 22), QString("%n клипа"));
        QCOMPARE(translator.translate("Main", "%n clips", nullptr, 25), QString("%n клипов"));
        // An untranslated counted string falls back to English, with English rules.
        QCOMPARE(translator.translate("Main", "%n files", nullptr, 21), QString("%n files"));
    }

    void englishCatalogListsEveryString() {
        // en.json is what translators work from: every text the sources
        // translate is in it, as itself or, when counted, as its English
        // plural forms, and nothing else is.
        const QString sources = QFileInfo(QFINDTESTDATA("../src/Main.qml")).absolutePath();
        QStringList problems;
        const QMap<QString, bool> used = translatables(sources, &problems);
        const QJsonObject english = readCatalog(sources + "/i18n/en.json");
        for (auto it = used.begin(); it != used.end(); ++it) {
            const QJsonValue value = english.value(it.key());
            if (value.isUndefined())
                problems << "missing from en.json: " + it.key();
            else if (it.value() && (value.toObject().keys() != QStringList{"one", "other"}
                                    || value.toObject().value("other").toString() != it.key()))
                problems << "counted, so needs its one and other forms: " + it.key();
            else if (!it.value() && value.toString() != it.key())
                problems << "should be itself: " + it.key();
        }
        for (const QString &key : english.keys())
            if (!used.contains(key))
                problems << "in en.json but no source translates it: " + key;
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void catalogsMatchTheEnglishOne() {
        // A catalog may lack a string (it shows in English meanwhile), but what
        // it has translates something in en.json, with the same placeholders,
        // and a counted string has every form its language uses.
        const QString folder = QFileInfo(QFINDTESTDATA("../src/i18n/en.json")).absolutePath();
        const QJsonObject english = readCatalog(folder + "/en.json");
        QStringList problems;
        for (const QFileInfo &file : QDir(folder).entryInfoList({"*.json"}, QDir::Files)) {
            const QString code = file.completeBaseName();
            const QJsonObject catalog = readCatalog(file.filePath());
            if (catalog.isEmpty())
                problems << code + ": not a JSON object, or empty";
            // Some languages reach a form only at a million ("many" in French).
            QSet<QString> categories{"other", Translator::pluralCategory(code, 1000000)};
            for (long long n = 0; n <= 1000; ++n)
                categories << Translator::pluralCategory(code, n);
            for (auto it = catalog.begin(); it != catalog.end(); ++it) {
                const QString where = code + ": " + it.key() + ": ";
                const QJsonValue source = english.value(it.key());
                if (source.isUndefined()) {
                    problems << where + "not in en.json";
                } else if (source.isString()) {
                    if (!it.value().isString() || it.value().toString().isEmpty())
                        problems << where + "needs a translation";
                    else if (placeholders(it.value().toString()) != placeholders(it.key()))
                        problems << where + "has other placeholders than the English";
                } else {
                    const QJsonObject forms = it.value().toObject();
                    const QStringList wanted = placeholders(source.toObject().value("other").toString());
                    for (const QString &category : categories)
                        if (forms.value(category).toString().isEmpty())
                            problems << where + "needs its " + category + " form";
                    // A form other than "other" may say its number in words.
                    for (auto form = forms.begin(); form != forms.end(); ++form) {
                        const QStringList has = placeholders(form.value().toString());
                        QStringList needed = wanted;
                        if (form.key() != "other")
                            needed.removeIf([&](const QString &p) { return p.endsWith('n') && !has.contains(p); });
                        if (has != needed)
                            problems << where + form.key() + " has other placeholders than the English";
                    }
                }
            }
        }
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join('\n')));
    }

    void windowLoadsAndAnswersTheKeyboard() {
        // A temp language and theme, so the test never depends on the desktop's.
        QTemporaryDir dir;
        Translator translator(dir.path() + "/language");
        QCoreApplication::installTranslator(&translator);
        Theme theme(dir.path());
        Backend backend;

        QQmlApplicationEngine engine;
        QStringList warnings;
        connect(&engine, &QQmlEngine::warnings, this, [&](const QList<QQmlError> &errors) {
            for (const auto &error : errors)
                warnings << error.toString();
        });
        engine.rootContext()->setContextProperty("translator", &translator);
        engine.rootContext()->setContextProperty("theme", &theme);
        engine.rootContext()->setContextProperty("backend", &backend);
        engine.load(QUrl("qrc:/Main.qml"));
        QVERIFY(!engine.rootObjects().isEmpty());
        auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().first());
        QVERIFY(window);
        QVERIFY(QTest::qWaitForWindowExposed(window));
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        auto *status = item(window->contentItem(), "status");
        QVERIFY(status);
        QCOMPARE(status->property("text").toString(), QString("Shut"));

        // The portal's lamps chase with the doors standing shut: the stage
        // keeps changing though nothing moves, and stops once the window is
        // put away.
        auto *front = item(window->contentItem(), "front");
        auto *plan = item(window->contentItem(), "plan");
        QVERIFY(front && plan);
        QVERIFY(front->property("chasing").toBool());
        QVERIFY(!plan->property("chasing").toBool());
        QVERIFY(!backend.running());
        const QRect stage = front->mapRectToScene(QRectF(0, 0, front->width(), front->height())).toRect();
        const QImage before = window->grabWindow().copy(stage);
        QTRY_VERIFY_WITH_TIMEOUT(window->grabWindow().copy(stage) != before, 1000);
        window->showMinimized();
        QTRY_VERIFY(!front->property("chasing").toBool());
        window->showNormal();
        QTRY_VERIFY(front->property("chasing").toBool());
        window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(window));

        // P steps through what stands behind the doors, Shift+P steps back,
        // and the menu shows each by name.
        auto *menu = item(window->contentItem(), "prizeMenu");
        QVERIFY(menu);
        const QStringList prizes = backend.prizes();
        QCOMPARE(menu->property("displayText").toString(), QString("A mystery prize"));
        QTest::keyClick(window, Qt::Key_P);
        QCOMPARE(backend.prize(), prizes[1]);
        QCOMPARE(menu->property("currentIndex").toInt(), 1);
        QCOMPARE(menu->property("displayText").toString(), QString("The host"));
        QTest::keyClick(window, Qt::Key_P, Qt::ShiftModifier);
        QCOMPARE(backend.prize(), prizes[0]);
        QStringList names;
        for (const QString &prize : prizes) {
            backend.setPrize(prize);
            const QString name = menu->property("displayText").toString();
            QVERIFY2(!name.isEmpty() && name != prize && !names.contains(name), qPrintable(prize + " is shown as " + name));
            names << name;
        }
        backend.setPrize(prizes[0]);

        // Picked from the menu with the mouse, and the keyboard goes back to
        // the rope.
        auto *popup = menu->property("popup").value<QObject *>();
        QVERIFY(popup);
        QMetaObject::invokeMethod(popup, "open");
        QTRY_VERIFY(popup->property("opened").toBool());
        auto *list = qobject_cast<QQuickItem *>(popup->property("contentItem").value<QObject *>());
        QVERIFY(list);
        QQuickItem *choice = nullptr;
        QTRY_VERIFY(QMetaObject::invokeMethod(list, "itemAtIndex", Q_RETURN_ARG(QQuickItem *, choice), Q_ARG(int, 2)) && choice);
        if (qEnvironmentVariableIsSet("BIGDOORS_TEST_MENU_SHOT"))
            QTest::qWait(400), window->grabWindow().save(qEnvironmentVariable("BIGDOORS_TEST_MENU_SHOT"));
        QTest::mouseClick(window, Qt::LeftButton, {}, choice->mapToScene(QPointF(choice->width() / 2, choice->height() / 2)).toPoint());
        QTRY_VERIFY(!popup->property("visible").toBool());
        QCOMPARE(backend.prize(), prizes[2]);
        QTRY_VERIFY(item(window->contentItem(), "keys")->hasActiveFocus());
        backend.setPrize(prizes[0]);

        // The arrow keys are held on the rope, and let go.
        QTest::keyPress(window, Qt::Key_Right);
        QCOMPARE(backend.haul(), 1);
        QCOMPARE(status->property("text").toString(), QString("Hauling open"));
        QTest::keyRelease(window, Qt::Key_Right);
        QCOMPARE(backend.haul(), 0);
        QTest::keyPress(window, Qt::Key_Left);
        QCOMPARE(backend.haul(), -1);
        QTest::keyRelease(window, Qt::Key_Left);
        QCOMPARE(backend.haul(), 0);

        QTest::keyClick(window, Qt::Key_Up);
        QCOMPARE(backend.panels(), 5);
        QTest::keyClick(window, Qt::Key_Down);
        QTest::keyClick(window, Qt::Key_Down);
        QCOMPARE(backend.panels(), 3);
        QTest::keyClick(window, Qt::Key_F);
        QCOMPARE(backend.friction(), 1.25);
        QTest::keyClick(window, Qt::Key_F, Qt::ShiftModifier);
        QCOMPARE(backend.friction(), 1.0);
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(backend.paused());
        QCOMPARE(status->property("text").toString(), QString("Paused"));
        QTest::keyClick(window, Qt::Key_Space);
        QVERIFY(!backend.paused());
        QTest::keyClick(window, Qt::Key_T);
        QVERIFY(backend.slowMotion());

        auto *help = window->findChild<QObject *>("help");
        QTest::keyClick(window, '?');
        QTRY_VERIFY(help->property("opened").toBool());
        // A Material popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(warnings.isEmpty(), qPrintable(warnings.join('\n')));
        QCoreApplication::removeTranslator(&translator);
    }
};

QTEST_MAIN(BigDoorsTests)
#include "bigdoors_tests.moc"
