#include "backend.h"

#include <algorithm>
#include <cmath>

#include "sound.h"

namespace {

// How long a strike's flash lasts, seconds of simulated time.
constexpr double FlashTime = 0.35;
// Slow motion runs at this share of real time.
constexpr double SlowRate = 0.2;

} // namespace

Backend::Backend(bool sound, QObject *parent) : QObject(parent) {
    if (sound)
        m_sound = std::make_unique<Sound>();
    // About sixty frames a second, only while something moves.
    m_timer.setInterval(16);
    m_timer.setTimerType(Qt::PreciseTimer);
    connect(&m_timer, &QTimer::timeout, this, &Backend::tick);
}

Backend::~Backend() = default;

void Backend::configure(Doors::Settings settings) {
    m_doors.configure(settings);
    m_flashes.clear();
    emit settingsChanged();
    emit stepped();
}

void Backend::setPanels(int panels) {
    panels = std::clamp(panels, Doors::MinPanels, Doors::MaxPanels);
    if (panels == this->panels())
        return;
    auto s = m_doors.settings();
    s.panels = panels;
    configure(s);
}

void Backend::tune(Doors::Settings settings) {
    m_doors.tune(settings);
    emit settingsChanged();
}

void Backend::setWeight(double weight) {
    auto s = m_doors.settings();
    s.weight = std::clamp(weight, 0.3, 3.0);
    tune(s);
}

void Backend::setFriction(double friction) {
    auto s = m_doors.settings();
    s.friction = std::clamp(friction, 0.1, 5.0);
    tune(s);
}

void Backend::setStrength(double strength) {
    auto s = m_doors.settings();
    s.strength = std::clamp(strength, 0.2, 3.0);
    tune(s);
}

void Backend::setBounce(double bounce) {
    auto s = m_doors.settings();
    s.bounce = std::clamp(bounce, 0.0, 2.5);
    tune(s);
}

void Backend::reset() {
    m_doors.close();
    m_flashes.clear();
    if (m_sound)
        m_sound->setRolling(0);
    emit hauling();
    emit stepped();
}

void Backend::setHaul(int haul) {
    if (haul == m_doors.haul())
        return;
    m_doors.setHaul(haul);
    emit hauling();
    wake();
}

void Backend::setPaused(bool paused) {
    if (paused == m_paused)
        return;
    m_paused = paused;
    emit pausedChanged();
    if (m_paused) {
        m_timer.stop();
        if (m_sound)
            m_sound->setRolling(0);
        emit runningChanged();
    } else {
        wake();
    }
}

void Backend::setSlowMotion(bool slow) {
    if (slow == m_slow)
        return;
    m_slow = slow;
    emit slowMotionChanged();
}

void Backend::setMuted(bool muted) {
    if (muted == m_muted)
        return;
    m_muted = muted;
    if (m_sound && muted)
        m_sound->setRolling(0);
    emit mutedChanged();
}

bool Backend::soundWorks() const { return m_sound && m_sound->working(); }

int Backend::moving() const {
    int count = 0;
    for (int h = 0; h < 2; ++h)
        for (int i = 0; i < panels(); ++i)
            if (std::abs(m_doors.velocity(h, i)) > 1e-3)
                ++count;
    return count;
}

void Backend::wake() {
    if (m_paused || m_timer.isActive())
        return;
    m_clock.restart();
    m_quiet = 0;
    m_timer.start();
    emit runningChanged();
}

void Backend::tick() {
    // Real time since the last frame, less if the window stalled.
    const double elapsed = std::min(0.05, m_clock.restart() / 1000.0);
    advance(elapsed * (m_slow ? SlowRate : 1.0));
    // Once all is still and the last flash has faded, there is nothing to
    // run until the next haul.
    if (m_doors.atRest() && m_flashes.empty()) {
        m_quiet += elapsed;
        if (m_quiet > 0.2) {
            m_timer.stop();
            emit runningChanged();
        }
    } else {
        m_quiet = 0;
    }
}

void Backend::advance(double seconds) {
    if (seconds <= 0)
        return;
    m_doors.advance(seconds);
    for (auto &f : m_flashes)
        f.age += seconds;
    m_flashes.erase(std::remove_if(m_flashes.begin(), m_flashes.end(), [](const Flash &f) { return f.age > FlashTime; }),
                    m_flashes.end());
    for (const auto &strike : m_doors.takeStrikes()) {
        ++m_strikeCount;
        m_flashes.push_back({strike, 0});
        // Each strike knocks the flats; a half still knocking a moment ago
        // only rattles.
        const double now = m_doors.time();
        if (m_sound && !m_muted) {
            const bool rattle = now - m_lastKnock[strike.half] < 0.03;
            if (!rattle || strike.impulse > 20)
                m_sound->knock(std::min(1.5, strike.impulse / 40.0), strike.pickup, strike.half == 0 ? -0.5 : 0.5);
        }
        m_lastKnock[strike.half] = now;
    }
    if (m_sound && !m_muted) {
        // The carriers rumble in the track with the panels' speed.
        double speed = 0;
        for (int h = 0; h < 2; ++h)
            for (int i = 0; i < panels(); ++i)
                speed += std::abs(m_doors.velocity(h, i));
        m_sound->setRolling(std::min(1.0, speed / (2.0 * panels())));
    }
    emit stepped();
}
