// Big Doors' tests: the doors' physics, the backend that runs them, the
// prizes, the window's colors, and the window itself, driven from the
// keyboard and mouse.

#include <QPainter>
#include <QSignalSpy>
#include <QtTest>
#include <cmath>

#include "appearance.h"
#include "backend.h"
#include "doors.h"
#include "harness.h"
#include "prizes.h"

class BigDoorsTests : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() {
        // Keeps the window's saved size and place apart from the app's own.
        QCoreApplication::setOrganizationName(APP_DISPLAY_NAME " tests");
        QQuickStyle::setStyle("FluentWinUI3");
    }
    // Shut, each half's panels cover it from the center to the jamb, each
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

    // Hauled open, the lead panel runs in behind its neighbor, and only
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
            // The fastest any panel runs back toward the center as the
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

    // The backend wants frames only while something moves, and a frame
    // that comes after a stall moves the doors on by no more than a moment.
    void backendRunsOnlyWhileTheDoorsMove() {
        Backend backend;
        QVERIFY(!backend.running());
        backend.frame(1.0);
        QCOMPARE(backend.openFraction(), 0.0);
        backend.setHaul(1);
        QVERIFY(backend.running());
        backend.frame(1.0);
        const double afterStall = backend.openFraction();
        Backend steady;
        steady.setHaul(1);
        steady.frame(0.05);
        QCOMPARE(afterStall, steady.openFraction());
        for (int i = 0; i < 300 && backend.openFraction() <= 0.05; ++i)
            backend.frame(1.0 / 60);
        QVERIFY(backend.openFraction() > 0.05);
        backend.setHaul(0);
        for (int i = 0; i < 60 * 15 && backend.running(); ++i)
            backend.frame(1.0 / 60);
        QVERIFY(!backend.running());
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

    // Windows' color roles, dark and light, around whatever accent is set;
    // text on the accent is black or white, whichever reads.
    void appearanceHasTheFluentRoles() {
        const Appearance::Colors dark = Appearance::colorsFor(true, QColor("#99ebff"));
        QCOMPARE(dark.window, QColor("#202020"));
        QCOMPARE(dark.text, QColor("#ffffff"));
        QCOMPARE(dark.accent, QColor("#99ebff"));
        QCOMPARE(dark.onAccent, QColor(Qt::black));
        const Appearance::Colors light = Appearance::colorsFor(false, QColor("#003e92"));
        QCOMPARE(light.window, QColor("#f3f3f3"));
        QCOMPARE(light.text, QColor("#1b1b1b"));
        QCOMPARE(light.onAccent, QColor(Qt::white));
        // A card stands out lighter than the window and a well sinks darker,
        // in either mode.
        for (const Appearance::Colors &c : {dark, light}) {
            QVERIFY(c.card.lightness() > c.window.lightness());
            QVERIFY(c.sunken.lightness() < c.window.lightness());
        }
    }

    // Unless the app asks for a mode itself, it draws as Windows is set.
    void appearanceFollowsWindows() {
        Appearance appearance;
        QCOMPARE(appearance.dark(), Appearance::systemDark());
        QCOMPARE(appearance.accent(), Appearance::systemAccent(appearance.dark()));
        QCOMPARE(appearance.window(), Appearance::colorsFor(appearance.dark(), appearance.accent()).window);
    }

    void windowRunsFromTheKeyboard() {
        Backend backend;
        AppWindow shown(&backend);
        QVERIFY2(shown.show(), qPrintable(shown.warnings()));
        QQuickWindow *window = shown.window();
        auto *status = shown.item("status");
        QVERIFY(status);
        QCOMPARE(status->property("text").toString(), QString("Shut"));

        // The portal's lamps chase with the doors standing shut: the stage
        // keeps changing though nothing moves, and stops once the window is
        // put away.
        auto *front = shown.item("front");
        auto *plan = shown.item("plan");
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
        auto *menu = shown.item("prizeMenu");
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
        QTRY_VERIFY(shown.item("keys")->hasActiveFocus());
        backend.setPrize(prizes[0]);

        // The arrow keys are held on the rope, and let go; the window's
        // frames move the doors.
        QTest::keyPress(window, Qt::Key_Right);
        QCOMPARE(backend.haul(), 1);
        QCOMPARE(status->property("text").toString(), QString("Hauling open"));
        QTRY_VERIFY_WITH_TIMEOUT(backend.openFraction() > 0, 2000);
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
        QTest::keyClick(window, Qt::Key_F1);
        QTRY_VERIFY(help->property("opened").toBool());
        // A popup animates out: `opened` drops at once, `visible` after.
        QTest::keyClick(window, Qt::Key_Escape);
        QTRY_VERIFY(!help->property("visible").toBool());

        QVERIFY2(shown.clean(), qPrintable(shown.warnings()));
    }
};

QTEST_MAIN(BigDoorsTests)
#include "bigdoors_tests.moc"
