#include "backend.h"

#include <algorithm>
#include <cmath>

#include "prizes.h"

namespace {

// How long a strike's flash lasts, seconds of simulated time.
constexpr double FlashTime = 0.35;
// Slow motion runs at this share of real time.
constexpr double SlowRate = 0.2;

} // namespace

Backend::Backend(QObject *parent) : QObject(parent) {}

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
    emit hauling();
    emit stepped();
}

QStringList Backend::prizes() const { return Prizes::keys(); }

void Backend::setPrize(const QString &prize) {
    if (prize == m_prize || !prizes().contains(prize))
        return;
    m_prize = prize;
    emit prizeChanged();
}

void Backend::stepPrize(int step) {
    const QStringList keys = prizes();
    const int n = int(keys.size());
    setPrize(keys[((int(keys.indexOf(m_prize)) + step) % n + n) % n]);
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
        m_running = false;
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

int Backend::moving() const {
    int count = 0;
    for (int h = 0; h < 2; ++h)
        for (int i = 0; i < panels(); ++i)
            if (std::abs(m_doors.velocity(h, i)) > 1e-3)
                ++count;
    return count;
}

void Backend::wake() {
    if (m_paused || m_running)
        return;
    m_quiet = 0;
    m_running = true;
    emit runningChanged();
}

void Backend::frame(double seconds) {
    if (!m_running)
        return;
    // A stalled window (dragged, or busy) resumes where it was rather than
    // jumping the doors on by the whole gap.
    const double elapsed = std::clamp(seconds, 0.0, 0.05);
    advance(elapsed * (m_slow ? SlowRate : 1.0));
    // Once all is still and the last flash has faded, there is nothing to
    // run until the next haul.
    if (m_doors.atRest() && m_flashes.empty()) {
        m_quiet += elapsed;
        if (m_quiet > 0.2) {
            m_running = false;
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
    }
    emit stepped();
}
