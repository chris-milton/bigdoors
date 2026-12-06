#pragma once

#include <QObject>
#include <QTimer>
#include <random>
#include <vector>

class QAudioSink;
class QIODevice;

// The doors, heard: the hollow knock of a flat striking a bumper or
// snatching up its neighbour on the pickup, and the rumble of the carriers'
// wheels in the track. Nothing is recorded; each sound is made from noise
// and damped tones as it plays, in stereo so each half knocks on its own
// side.
class Sound : public QObject {
    Q_OBJECT

public:
    explicit Sound(QObject *parent = nullptr);
    ~Sound() override;

    // A strike: 0 a tap, 1 a good thump. A pickup is a sharper clack than a
    // bumper's padded knock. Pan runs from -1 (left) to 1 (right).
    void knock(double weight, bool pickup, double pan);
    // How fast the panels roll, 0 to 1.
    void setRolling(double level);
    bool working() const { return m_sink != nullptr; }

private:
    struct Strike {
        double age;
        double weight;
        double tone;
        double decay;
        double noise;
        double pan;
    };
    void pump();
    void wake();

    QAudioSink *m_sink = nullptr;
    QIODevice *m_device = nullptr;
    QTimer m_timer;
    std::vector<Strike> m_strikes;
    std::mt19937 m_random{11};
    double m_rolling = 0;
    double m_rollingShown = 0;
    double m_low = 0;
    double m_lower = 0;
    double m_phase = 0;
};
