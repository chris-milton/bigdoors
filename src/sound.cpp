#include "sound.h"

#include <QAudioFormat>
#include <QAudioSink>
#include <QMediaDevices>
#include <algorithm>
#include <cmath>

namespace {

constexpr int Rate = 22050;

} // namespace

Sound::Sound(QObject *parent) : QObject(parent) {
    QAudioFormat format;
    format.setSampleRate(Rate);
    format.setChannelCount(2);
    format.setSampleFormat(QAudioFormat::Int16);
    const auto device = QMediaDevices::defaultAudioOutput();
    if (device.isNull() || !device.isFormatSupported(format))
        return;
    m_sink = new QAudioSink(device, format, this);
    // About 60 ms ahead: short enough that a knock sounds with its picture.
    m_sink->setBufferSize(Rate * 4 * 6 / 100);
    m_device = m_sink->start();
    m_timer.setInterval(12);
    connect(&m_timer, &QTimer::timeout, this, &Sound::pump);
}

Sound::~Sound() {
    if (m_sink)
        m_sink->stop();
}

void Sound::knock(double weight, bool pickup, double pan) {
    std::uniform_real_distribution<double> jitter(0.9, 1.1);
    weight = std::clamp(weight, 0.05, 1.5);
    // A tall flat booms low, its skin drumming; the pickup's steel catch
    // adds a clack on top.
    m_strikes.push_back({0, 0.9 * weight, 95 * jitter(m_random), 0.07 * jitter(m_random), 0.5, pan});
    m_strikes.push_back({0, 0.35 * weight, 310 * jitter(m_random), 0.025, 0.3, pan});
    if (pickup)
        m_strikes.push_back({0, 0.3 * weight, 1900 * jitter(m_random), 0.012, 0.6, pan});
    wake();
}

void Sound::setRolling(double level) {
    m_rolling = std::clamp(level, 0.0, 1.0);
    if (m_rolling > 0)
        wake();
}

void Sound::wake() {
    if (m_sink && !m_timer.isActive())
        m_timer.start();
}

void Sound::pump() {
    if (!m_device)
        return;
    const int frames = int(m_sink->bytesFree() / 4);
    if (frames <= 0)
        return;
    std::vector<qint16> buffer(std::size_t(frames) * 2);
    std::uniform_real_distribution<double> white(-1.0, 1.0);
    const double dt = 1.0 / Rate;
    for (int i = 0; i < frames; ++i) {
        // The level glides, so a stop doesn't click by itself.
        m_rollingShown += (m_rolling - m_rollingShown) * 0.0008;
        double left = 0, right = 0;

        // The carriers: a low rumble of noise, twice filtered, with the
        // wheels' tick rising with speed.
        if (m_rollingShown > 1e-4) {
            m_low += (white(m_random) - m_low) * 0.03;
            m_lower += (m_low - m_lower) * 0.08;
            m_phase += 2 * M_PI * (8 + 40 * m_rollingShown) * dt;
            const double tick = 0.7 + 0.3 * std::sin(m_phase);
            const double rumble = m_rollingShown * 0.6 * m_lower * tick;
            left += rumble;
            right += rumble;
        }
        for (auto &strike : m_strikes) {
            const double envelope = strike.weight * std::exp(-strike.age / strike.decay);
            const double crack = strike.noise * strike.weight * std::exp(-strike.age / 0.004) * white(m_random);
            const double s = 0.4 * (envelope * std::sin(2 * M_PI * strike.tone * strike.age) + 0.5 * crack);
            left += s * (1 - strike.pan) / 2;
            right += s * (1 + strike.pan) / 2;
            strike.age += dt;
        }
        buffer[std::size_t(i) * 2] = qint16(std::clamp(left, -1.0, 1.0) * 30000);
        buffer[std::size_t(i) * 2 + 1] = qint16(std::clamp(right, -1.0, 1.0) * 30000);
    }
    m_strikes.erase(std::remove_if(m_strikes.begin(), m_strikes.end(),
                                   [](const Strike &s) { return s.age > s.decay * 8 && s.age > 0.02; }),
                    m_strikes.end());
    m_device->write(reinterpret_cast<const char *>(buffer.data()), qint64(buffer.size()) * 2);
    // Once everything has died away there is nothing to make.
    if (m_strikes.empty() && m_rolling <= 0 && m_rollingShown < 1e-3)
        m_timer.stop();
}
