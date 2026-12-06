#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QTimer>
#include <memory>
#include <vector>

#include "doors.h"

class Sound;

// The doors, run in real time while anything moves or anyone hauls, and the
// readings the window shows. The doors move only by the rope: holding a
// haul (the arrow keys) is the only way to put work into them.
class Backend : public QObject {
    Q_OBJECT
    Q_PROPERTY(int panels READ panels NOTIFY settingsChanged)
    Q_PROPERTY(double weight READ weight NOTIFY settingsChanged)
    Q_PROPERTY(double friction READ friction NOTIFY settingsChanged)
    Q_PROPERTY(double strength READ strength NOTIFY settingsChanged)
    Q_PROPERTY(double bounce READ bounce NOTIFY settingsChanged)
    Q_PROPERTY(double panelMass READ panelMass NOTIFY settingsChanged)
    Q_PROPERTY(double panelWidth READ panelWidth NOTIFY settingsChanged)
    Q_PROPERTY(int minPanels READ minPanels CONSTANT)
    Q_PROPERTY(int maxPanels READ maxPanels CONSTANT)

    Q_PROPERTY(int haul READ haul WRITE setHaul NOTIFY hauling)
    Q_PROPERTY(bool paused READ paused WRITE setPaused NOTIFY pausedChanged)
    Q_PROPERTY(bool slowMotion READ slowMotion WRITE setSlowMotion NOTIFY slowMotionChanged)
    Q_PROPERTY(bool muted READ muted WRITE setMuted NOTIFY mutedChanged)
    Q_PROPERTY(bool soundWorks READ soundWorks CONSTANT)

    Q_PROPERTY(double openFraction READ openFraction NOTIFY stepped)
    Q_PROPERTY(double clearWidth READ clearWidth NOTIFY stepped)
    Q_PROPERTY(double leadSpeed READ leadSpeed NOTIFY stepped)
    Q_PROPERTY(double ropeSpeed READ ropeSpeed NOTIFY stepped)
    Q_PROPERTY(double pull READ pull NOTIFY stepped)
    Q_PROPERTY(double tension READ tension NOTIFY stepped)
    Q_PROPERTY(double energy READ energy NOTIFY stepped)
    Q_PROPERTY(int strikes READ strikes NOTIFY stepped)
    Q_PROPERTY(int moving READ moving NOTIFY stepped)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)

public:
    // With sound off, nothing is played (the tests).
    explicit Backend(bool sound = true, QObject *parent = nullptr);
    ~Backend() override;

    const Doors &doors() const { return m_doors; }

    int panels() const { return m_doors.settings().panels; }
    double weight() const { return m_doors.settings().weight; }
    double friction() const { return m_doors.settings().friction; }
    double strength() const { return m_doors.settings().strength; }
    double bounce() const { return m_doors.settings().bounce; }
    double panelMass() const { return m_doors.panelMass(); }
    double panelWidth() const { return m_doors.panelWidth(); }
    int minPanels() const { return Doors::MinPanels; }
    int maxPanels() const { return Doors::MaxPanels; }

    // A new panel count rehangs the doors shut; the rest change as the
    // doors stand.
    Q_INVOKABLE void setPanels(int panels);
    Q_INVOKABLE void setWeight(double weight);
    Q_INVOKABLE void setFriction(double friction);
    Q_INVOKABLE void setStrength(double strength);
    Q_INVOKABLE void setBounce(double bounce);
    // Every panel back in its shut place, at rest.
    Q_INVOKABLE void reset();

    int haul() const { return m_doors.haul(); }
    void setHaul(int haul);
    bool paused() const { return m_paused; }
    void setPaused(bool paused);
    bool slowMotion() const { return m_slow; }
    void setSlowMotion(bool slow);
    bool muted() const { return m_muted; }
    void setMuted(bool muted);
    bool soundWorks() const;

    double openFraction() const { return m_doors.openFraction(); }
    double clearWidth() const { return m_doors.clearWidth(); }
    double leadSpeed() const { return m_doors.velocity(1, 0); }
    double ropeSpeed() const { return m_doors.ropeSpeed(); }
    double pull() const { return m_doors.pull(); }
    double tension() const { return 0.5 * (m_doors.clampForce(0) + m_doors.clampForce(1)); }
    double energy() const { return m_doors.kineticEnergy(); }
    int strikes() const { return m_strikeCount; }
    // How many panels are moving.
    int moving() const;
    bool running() const { return m_timer.isActive(); }

    // A stop that struck lately, for the view to flash.
    struct Flash {
        Doors::Strike strike;
        double age;
    };
    const std::vector<Flash> &flashes() const { return m_flashes; }

    // Runs the doors on by this much simulated time, as the timer does
    // (the tests).
    void advance(double seconds);

signals:
    void settingsChanged();
    void hauling();
    void pausedChanged();
    void slowMotionChanged();
    void mutedChanged();
    void runningChanged();
    void stepped();

private:
    void configure(Doors::Settings settings);
    void tune(Doors::Settings settings);
    void tick();
    void wake();

    Doors m_doors;
    std::unique_ptr<Sound> m_sound;
    QTimer m_timer;
    QElapsedTimer m_clock;
    bool m_paused = false;
    bool m_slow = false;
    bool m_muted = false;
    int m_strikeCount = 0;
    std::vector<Flash> m_flashes;
    // When each half last knocked, so a stack settling rattles rather than
    // buzzes.
    double m_lastKnock[2] = {-1, -1};
    double m_quiet = 0;
};
