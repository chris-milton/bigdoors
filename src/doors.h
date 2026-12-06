#pragma once

#include <array>
#include <vector>

// A pair of telescoping stage doors that part at the centre, worked by hand
// with a rope, and nothing else: no motor, no brake, no spring.
//
// Each half is a row of panels on parallel tracks, the lead panel (at the
// centre) furthest upstage and each panel outward a track nearer the
// audience. Between neighbours are two stops:
//   - the bumper: a panel run all the way in behind its outward neighbour
//     strikes it and pushes it along;
//   - the pickup: a panel drawn back to the centre until it overlaps its
//     neighbour only by a hand's width catches it and drags it along.
// The outermost panel stops against the jamb when the doors are shut, and
// against the end of the track in the wings when they are open; open, the
// whole stack stands offstage, behind the proscenium.
//
// The rope is an endless loop over a pulley at each end of the track. The
// two lead panels are clamped to opposite runs of the loop, so a haul on the
// rope one way parts the doors and the other way draws them together. The
// rope stretches a little, and the stagehand hauling it can pull only so
// hard, and less the faster the rope already runs.
//
// Positions are metres outward from the centre line, the same for either
// half, so the left half mirrors the right.
class Doors {
public:
    static constexpr int MinPanels = 2;
    static constexpr int MaxPanels = 6;

    // Each half of the opening, centre to jamb, and the doors' height.
    static constexpr double HalfWidth = 3.0;
    static constexpr double Height = 4.0;
    // How far neighbouring panels overlap with the doors shut.
    static constexpr double Overlap = 0.12;

    // What can be set, each about 1 for an ordinary pair of doors.
    struct Settings {
        int panels = 4;          // per half
        double weight = 1.0;     // how heavy the panels are built
        double friction = 1.0;   // how freely the track's carriers roll
        double strength = 1.0;   // how hard the stagehand can haul
        double bounce = 1.0;     // how lively the bumpers are
    };

    // A stop striking: which half (0 left, 1 right), between which panel
    // and the next outward (or -1 for the centre, the panel count less one
    // for the jamb or track end), whether it was a bumper or a pickup, and
    // how hard, in newton-seconds.
    struct Strike {
        int half;
        int panel;
        bool pickup;
        double impulse;
    };

    Doors();

    // Builds the doors afresh, shut.
    void configure(const Settings &settings);
    // Changes everything but the panel count, leaving the panels where and
    // how they are moving.
    void tune(Settings settings);
    const Settings &settings() const { return m_settings; }
    // Every panel back where it hangs with the doors shut, at rest.
    void close();

    // -1 hauls the doors shut, 1 hauls them open, 0 lets go of the rope.
    void setHaul(int haul) { m_haul = haul < 0 ? -1 : haul > 0 ? 1 : 0; }
    int haul() const { return m_haul; }

    // Runs the doors on for this long. The strikes since the last call are
    // kept for takeStrikes().
    void advance(double seconds);
    std::vector<Strike> takeStrikes();

    int panels() const { return m_settings.panels; }
    double panelWidth() const { return m_width; }
    // How far one panel's inner edge stands from the next one's with the
    // doors shut (the width less the overlap).
    double pitch() const { return m_width - Overlap; }
    double panelMass() const { return m_mass; }
    // A panel's inner edge, from the centre line, and its speed outward.
    double position(int half, int panel) const { return m_x[half][panel]; }
    double velocity(int half, int panel) const { return m_v[half][panel]; }
    // Where it hangs with the doors shut, and how far it can go out.
    double closedPosition(int panel) const { return panel * pitch(); }
    double openPosition() const { return HalfWidth; }

    // How far the rope has run since the doors were shut, and how fast.
    double rope() const { return m_rope; }
    double ropeSpeed() const { return m_ropeV; }
    // The stagehand's pull on the rope, newtons (negative hauling shut).
    double pull() const { return m_pull; }
    // The rope's tension at each lead panel's clamp, newtons, pulling it
    // outward.
    double clampForce(int half) const { return m_clamp[half]; }

    // The clear width between the lead panels, metres, and as a share of
    // the opening.
    double clearWidth() const;
    double openFraction() const { return clearWidth() / (2 * HalfWidth); }
    // All the panels and the rope standing still, and nobody hauling.
    bool atRest() const;
    double kineticEnergy() const;
    double time() const { return m_time; }

private:
    void step(double dt);

    Settings m_settings;
    double m_width = 0;
    double m_mass = 0;
    std::array<std::array<double, MaxPanels>, 2> m_x{};
    std::array<std::array<double, MaxPanels>, 2> m_v{};
    double m_rope = 0;
    double m_ropeV = 0;
    double m_pull = 0;
    double m_grip = 0;
    std::array<double, 2> m_clamp{};
    int m_haul = 0;
    int m_lastHaul = 0;
    double m_time = 0;
    std::vector<Strike> m_strikes;
    // Which stops were closed at the last step, for each half.
    std::array<std::vector<bool>, 2> m_touching;
};
