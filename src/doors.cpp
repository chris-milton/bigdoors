#include "doors.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr double Gravity = 9.81;
// A flat built of a timber frame and a hard skin, per square metre.
constexpr double PanelDensity = 11.0;
// Nylon-wheeled carriers rolling in a steel track.
constexpr double RollingFriction = 0.015;
// The rope loop, with its pulleys, reckoned as a mass on the rope.
constexpr double RopeMass = 4.0;
// Each run of rope from its clamp, as a spring, and the rope's own damping.
constexpr double RopeStiffness = 6000.0;
constexpr double RopeDamping = 150.0;
// The pulleys' bearings: a little to start them, and a drag growing with
// speed.
constexpr double PulleyFriction = 4.0;
constexpr double PulleyDrag = 3.0;
// A stagehand hauling hand over hand: the hardest steady pull, and the
// speed past which their hands can't keep up with the rope.
constexpr double HaulForce = 220.0;
constexpr double HaulSpeed = 2.2;
// How long a grip takes to tighten on the rope, and to let it go.
constexpr double GripTime = 0.2;
constexpr double ReleaseTime = 0.05;
// Felt-faced bumpers: how much of a strike's closing speed comes back, and
// the slowest strike that bounces at all.
constexpr double Restitution = 0.35;
constexpr double BounceSpeed = 0.05;
// The slowest closing speed counted as a strike.
constexpr double StrikeSpeed = 0.1;
constexpr double Step = 0.001;

// One stop: a gap that must not close, between one panel and another (or a
// fixed point, with b < 0). The gap is ca·x[a] + cb·x[b] + offset.
struct Stop {
    int a;
    double ca;
    int b;
    double cb;
    double offset;
    int panel;
    bool pickup;
};

} // namespace

Doors::Doors() { configure(Settings()); }

void Doors::configure(const Settings &settings) {
    m_settings = settings;
    m_settings.panels = std::clamp(settings.panels, MinPanels, MaxPanels);
    const int n = m_settings.panels;
    // The panels shut cover the half from centre to jamb, each overlapping
    // the next: n widths less n - 1 overlaps.
    m_width = (HalfWidth + (n - 1) * Overlap) / n;
    m_mass = PanelDensity * std::max(0.1, m_settings.weight) * m_width * Height;
    close();
}

void Doors::tune(Settings settings) {
    settings.panels = m_settings.panels;
    m_settings = settings;
    m_mass = PanelDensity * std::max(0.1, m_settings.weight) * m_width * Height;
}

void Doors::close() {
    for (int h = 0; h < 2; ++h) {
        for (int i = 0; i < MaxPanels; ++i) {
            m_x[h][i] = i < panels() ? closedPosition(i) : openPosition();
            m_v[h][i] = 0;
        }
        m_clamp[h] = 0;
    }
    m_rope = 0;
    m_ropeV = 0;
    m_pull = 0;
    m_grip = 0;
    m_strikes.clear();
    m_touching = {};
}

void Doors::advance(double seconds) {
    while (seconds > 1e-9) {
        const double dt = std::min(seconds, Step);
        step(dt);
        seconds -= dt;
    }
}

std::vector<Doors::Strike> Doors::takeStrikes() {
    std::vector<Strike> strikes;
    strikes.swap(m_strikes);
    return strikes;
}

void Doors::step(double dt) {
    const int n = panels();
    const double mass = m_mass;
    m_time += dt;

    // The stagehand's grip tightens on the rope while they haul, and lets
    // go when they stop. However hard they pull, they can't haul the rope
    // faster than their hands go.
    if (m_haul != 0)
        m_grip = std::min(1.0, m_grip + dt / GripTime);
    else
        m_grip = std::max(0.0, m_grip - dt / ReleaseTime);
    if (m_haul != 0)
        m_lastHaul = m_haul;
    const int way = m_lastHaul;
    const double keepingUp = std::clamp(1.0 - way * m_ropeV / HaulSpeed, 0.0, 1.0);
    m_pull = way * HaulForce * std::max(0.05, m_settings.strength) * m_grip * keepingUp;

    // The rope pulls each lead panel through its clamp.
    double onRope = m_pull;
    for (int h = 0; h < 2; ++h) {
        const double tension = RopeStiffness * (m_rope - m_x[h][0]) + RopeDamping * (m_ropeV - m_v[h][0]);
        m_clamp[h] = tension;
        m_v[h][0] += tension / mass * dt;
        onRope -= tension;
    }

    // Friction, rolling or holding: it slows what moves, and holds what
    // stands unless pushed harder than it can hold.
    auto rub = [&](double &v, double perMass) {
        const double loss = perMass * dt;
        v = std::abs(v) <= loss ? 0.0 : v - std::copysign(loss, v);
    };
    m_ropeV += (onRope - PulleyDrag * m_ropeV) / RopeMass * dt;
    rub(m_ropeV, PulleyFriction / RopeMass);
    const double rolling = RollingFriction * std::max(0.05, m_settings.friction) * Gravity;
    for (int h = 0; h < 2; ++h)
        for (int i = 0; i < n; ++i)
            rub(m_v[h][i], rolling);

    // The stops, for each half: the centre, each neighbour's bumper and
    // pickup, the jamb and the end of the track.
    const double p = pitch();
    std::vector<Stop> stops;
    stops.push_back({0, 1, -1, 0, 0, -1, false});
    for (int i = 0; i + 1 < n; ++i) {
        stops.push_back({i + 1, 1, i, -1, 0, i, false});
        stops.push_back({i, 1, i + 1, -1, p, i, true});
    }
    stops.push_back({n - 1, 1, -1, 0, -closedPosition(n - 1), n - 1, true});
    stops.push_back({n - 1, -1, -1, 0, openPosition(), n - 1, false});

    const double bounce = std::clamp(Restitution * m_settings.bounce, 0.0, 0.9);
    for (int h = 0; h < 2; ++h) {
        auto &x = m_x[h];
        auto &v = m_v[h];
        auto gap = [&](const Stop &s) { return s.ca * x[s.a] + (s.b >= 0 ? s.cb * x[s.b] : 0) + s.offset; };
        auto closing = [&](const Stop &s) { return s.ca * v[s.a] + (s.b >= 0 ? s.cb * v[s.b] : 0); };
        // Every panel weighs the same, so a stop between two panels shares
        // its push equally.
        const double inverse = 1.0 / mass;

        struct Contact {
            const Stop *stop;
            double target;
            double impulse;
            double speed;
        };
        std::vector<Contact> contacts;
        for (const Stop &s : stops) {
            const double g = gap(s);
            const double rate = closing(s);
            if (g + rate * dt > 0)
                continue;
            // A stop struck hard enough bounces back part of its closing
            // speed; else it simply holds.
            const double target = rate < -BounceSpeed ? -bounce * rate : 0.0;
            contacts.push_back({&s, target, 0.0, -rate});
        }
        for (int pass = 0; pass < 24 && !contacts.empty(); ++pass) {
            for (auto &c : contacts) {
                const Stop &s = *c.stop;
                const double k = inverse * (s.ca * s.ca + (s.b >= 0 ? s.cb * s.cb : 0));
                double add = (c.target - closing(s)) / k;
                const double total = std::max(0.0, c.impulse + add);
                add = total - c.impulse;
                c.impulse = total;
                v[s.a] += s.ca * add * inverse;
                if (s.b >= 0)
                    v[s.b] += s.cb * add * inverse;
            }
        }
        // A strike is two stops meeting, not their resting on each other
        // as the rope and friction settle.
        std::vector<bool> touching(stops.size(), false);
        for (const auto &c : contacts) {
            const auto k = std::size_t(c.stop - stops.data());
            touching[k] = true;
            const bool fresh = k >= m_touching[h].size() || !m_touching[h][k];
            if (fresh && c.speed > StrikeSpeed && c.impulse > 0)
                m_strikes.push_back({h, c.stop->panel, c.stop->pickup, c.impulse});
        }
        m_touching[h] = touching;

        for (int i = 0; i < n; ++i)
            x[i] += v[i] * dt;
        // What the impulses left overlapping is set right, without
        // changing any speed.
        for (int pass = 0; pass < 8; ++pass) {
            bool clear = true;
            for (const Stop &s : stops) {
                const double g = gap(s);
                if (g >= 0)
                    continue;
                clear = false;
                if (s.b < 0) {
                    x[s.a] -= s.ca * g;
                } else {
                    x[s.a] -= s.ca * g / 2;
                    x[s.b] -= s.cb * g / 2;
                }
            }
            if (clear)
                break;
        }
    }
    m_rope += m_ropeV * dt;
}

double Doors::clearWidth() const {
    return std::min(m_x[0][0], HalfWidth) + std::min(m_x[1][0], HalfWidth);
}

bool Doors::atRest() const {
    if (m_haul != 0 || m_grip > 0 || std::abs(m_ropeV) > 1e-4)
        return false;
    for (int h = 0; h < 2; ++h)
        for (int i = 0; i < panels(); ++i)
            if (std::abs(m_v[h][i]) > 1e-4)
                return false;
    return true;
}

double Doors::kineticEnergy() const {
    double energy = 0.5 * RopeMass * m_ropeV * m_ropeV;
    for (int h = 0; h < 2; ++h)
        for (int i = 0; i < panels(); ++i)
            energy += 0.5 * m_mass * m_v[h][i] * m_v[h][i];
    return energy;
}
