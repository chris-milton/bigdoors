#include "doorview.h"

#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QLinearGradient>
#include <cmath>

#include "backend.h"

namespace {

constexpr double H = Doors::HalfWidth;
constexpr double Tall = Doors::Height;
// What the elevation shows each side of the centre line: the opening and
// the wing the stack stands in, with the pulley beyond.
constexpr double Reach = H + 2.0;
// The header above the opening, hiding the track, and the stage apron.
constexpr double Header = 0.9;
constexpr double Apron = 0.45;
// How long a strike's flash lasts; as Backend.
constexpr double FlashTime = 0.35;

QColor mix(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t), float(a.alphaF() + (b.alphaF() - a.alphaF()) * t));
}

QColor alpha(QColor c, double a) {
    c.setAlphaF(float(a));
    return c;
}

} // namespace

DoorView::DoorView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(true);
    connect(this, &DoorView::changed, this, [this] { update(); });
}

void DoorView::setBackend(Backend *backend) {
    if (backend == m_backend)
        return;
    if (m_backend)
        disconnect(m_backend, nullptr, this, nullptr);
    m_backend = backend;
    if (m_backend) {
        connect(m_backend, &Backend::stepped, this, [this] { update(); });
        connect(m_backend, &Backend::settingsChanged, this, [this] { update(); });
    }
    emit changed();
}

void DoorView::setPlan(bool plan) {
    if (plan == m_plan)
        return;
    m_plan = plan;
    emit changed();
}

QColor DoorView::color(const char *name, const QColor &fallback) const {
    const QColor c(m_colors.value(QString::fromLatin1(name)).toString());
    return c.isValid() ? c : fallback;
}

void DoorView::paint(QPainter *painter) {
    if (!m_backend || width() <= 0 || height() <= 0)
        return;
    painter->setRenderHint(QPainter::Antialiasing);
    if (m_plan)
        paintPlan(painter);
    else
        paintFront(painter);
}

void DoorView::paintArt(QPainter *p) const {
    // An original picture for the doors: a sun rising behind a field of
    // rays, framed by a band along the top and bottom. It spans both halves
    // shut, so it breaks apart as the panels telescope.
    const QColor ground = color("blue", QColor("#3a5fcd"));
    const QColor rayA = m_accent;
    const QColor rayB = color("magenta", QColor("#c0479a"));
    const QColor sun = color("yellow", QColor("#f2c14e"));
    const QColor ink = mix(m_background, QColor(Qt::black), 0.4);

    p->fillRect(QRectF(-H, 0, 2 * H, Tall), ground);
    const QPointF centre(0, 1.1);
    const int rays = 22;
    for (int k = 0; k < rays; ++k) {
        const double a0 = M_PI * k / rays, a1 = M_PI * (k + 1) / rays;
        QPainterPath ray;
        ray.moveTo(centre);
        ray.lineTo(centre + QPointF(9 * std::cos(a0), 9 * std::sin(a0)));
        ray.lineTo(centre + QPointF(9 * std::cos(a1), 9 * std::sin(a1)));
        ray.closeSubpath();
        p->fillPath(ray, k % 2 ? rayA : mix(rayB, ground, 0.25));
    }
    // The sun, in rings.
    for (int r = 0; r < 4; ++r) {
        const double radius = 1.45 - 0.3 * r;
        p->setPen(Qt::NoPen);
        p->setBrush(r % 2 ? mix(sun, QColor(Qt::white), 0.25) : sun);
        p->drawEllipse(centre, radius, radius);
    }
    // The bands, top and bottom, with a row of diamonds.
    p->fillRect(QRectF(-H, 0, 2 * H, 0.55), ink);
    p->fillRect(QRectF(-H, Tall - 0.4, 2 * H, 0.4), ink);
    p->setBrush(sun);
    for (double x = -H + 0.25; x < H; x += 0.5) {
        QPolygonF diamond({QPointF(x, 0.275 - 0.16), QPointF(x + 0.12, 0.275), QPointF(x, 0.275 + 0.16),
                           QPointF(x - 0.12, 0.275)});
        p->drawPolygon(diamond);
        QPolygonF top({QPointF(x, Tall - 0.2 - 0.11), QPointF(x + 0.09, Tall - 0.2), QPointF(x, Tall - 0.2 + 0.11),
                       QPointF(x - 0.09, Tall - 0.2)});
        p->drawPolygon(top);
    }
}

void DoorView::paintFront(QPainter *p) {
    const Doors &d = m_backend->doors();
    const int n = d.panels();
    const double w = d.panelWidth();

    // Metres to pixels: the whole proscenium, the wings and the apron fit.
    const double scale = std::min(width() / (2 * Reach), height() / (Tall + Header + Apron));
    const double floorY = height() / 2 + scale * (Tall + Header - Apron) / 2;
    p->save();
    p->translate(width() / 2, floorY);
    p->scale(scale, -scale);

    // Behind the doors: the stage lit for the reveal, a spotlight on a
    // turntable.
    {
        QLinearGradient back(0, 0, 0, Tall);
        back.setColorAt(0, mix(m_background, m_accent, 0.18));
        back.setColorAt(1, mix(m_background, QColor(Qt::black), 0.5));
        p->fillRect(QRectF(-H, 0, 2 * H, Tall), back);
        QPainterPath beam;
        beam.moveTo(-0.25, Tall);
        beam.lineTo(0.25, Tall);
        beam.lineTo(1.6, 0.15);
        beam.lineTo(-1.6, 0.15);
        beam.closeSubpath();
        QLinearGradient light(0, Tall, 0, 0);
        light.setColorAt(0, alpha(QColor(Qt::white), 0.05));
        light.setColorAt(1, alpha(mix(QColor(Qt::white), m_accent, 0.4), 0.35));
        p->fillPath(beam, light);
        p->setPen(Qt::NoPen);
        p->setBrush(mix(m_foreground, m_background, 0.55));
        p->drawEllipse(QPointF(0, 0.18), 1.7, 0.2);
        p->setBrush(alpha(m_accent, 0.6));
        p->drawEllipse(QPointF(0, 0.22), 1.5, 0.14);
        // Something under a cloth, waiting.
        QPainterPath cloth;
        cloth.moveTo(-0.8, 0.25);
        cloth.cubicTo(-0.85, 1.0, -0.5, 1.45, 0, 1.5);
        cloth.cubicTo(0.5, 1.45, 0.85, 1.0, 0.8, 0.25);
        cloth.closeSubpath();
        p->setBrush(mix(color("red", QColor("#c0392b")), m_background, 0.2));
        p->drawPath(cloth);
        p->setPen(QPen(alpha(QColor(Qt::black), 0.25), 0.03));
        for (double x : {-0.45, 0.0, 0.45})
            p->drawLine(QPointF(x, 0.3), QPointF(x * 0.6, 1.4));
    }

    // The panels, from the lead (furthest upstage) out to the jamb panel,
    // each a slice of the picture carried along with it, and each casting a
    // little shadow on the panels behind it.
    for (int i = 0; i < n; ++i) {
        for (int h = 0; h < 2; ++h) {
            const double side = h == 0 ? -1 : 1;
            const double x = d.position(h, i);
            const QRectF rect = side > 0 ? QRectF(x, 0, w, Tall) : QRectF(-x - w, 0, w, Tall);
            if (i > 0) {
                const double edge = side > 0 ? rect.left() : rect.right();
                QLinearGradient shade(edge, 0, edge - side * 0.12, 0);
                shade.setColorAt(0, alpha(QColor(Qt::black), 0.45));
                shade.setColorAt(1, alpha(QColor(Qt::black), 0));
                p->fillRect(QRectF(std::min(edge, edge - side * 0.12), 0, 0.12, Tall), shade);
            }
            p->save();
            p->setClipRect(rect);
            p->translate(side * (x - d.closedPosition(i)), 0);
            paintArt(p);
            p->restore();
            // The stiles: the panel's own frame, a shade darker at its
            // edges.
            p->setPen(QPen(alpha(QColor(Qt::black), 0.55), 0.025));
            p->setBrush(Qt::NoBrush);
            p->drawRect(rect.adjusted(0.0125, 0.0125, -0.0125, -0.0125));
        }
    }

    // Strikes flash where the stops meet, up at the track.
    for (const auto &f : m_backend->flashes()) {
        const auto &s = f.strike;
        const double side = s.half == 0 ? -1 : 1;
        double x;
        if (s.panel < 0)
            x = 0;
        else if (s.panel >= n - 1)
            x = s.pickup ? d.closedPosition(n - 1) : d.openPosition() + w;
        else
            x = s.pickup ? d.position(s.half, s.panel + 1) : d.position(s.half, s.panel) + w;
        const double life = 1 - f.age / FlashTime;
        const double r = 0.15 + 0.25 * std::min(1.0, s.impulse / 40.0);
        QRadialGradient glow(QPointF(side * x, Tall - 0.2), r);
        glow.setColorAt(0, alpha(QColor(Qt::white), 0.9 * life));
        glow.setColorAt(0.4, alpha(m_accent, 0.6 * life));
        glow.setColorAt(1, alpha(m_accent, 0));
        p->setPen(Qt::NoPen);
        p->setBrush(glow);
        p->drawEllipse(QPointF(side * x, Tall - 0.2), r, r);
    }

    // The proscenium: the legs that hide the stack in the wings, and the
    // header over the track.
    // Drawn as velour hangs: in pleats, lit a little from the front.
    const QColor masking = mix(mix(m_background, color("red", QColor("#8a1c2b")), 0.28), QColor(Qt::black), 0.25);
    auto drape = [&](const QRectF &r) {
        QLinearGradient pleats(r.left(), 0, r.left() + 0.35, 0);
        pleats.setSpread(QGradient::RepeatSpread);
        pleats.setColorAt(0, mix(masking, QColor(Qt::black), 0.35));
        pleats.setColorAt(0.5, mix(masking, m_foreground, 0.08));
        pleats.setColorAt(1, mix(masking, QColor(Qt::black), 0.35));
        p->fillRect(r, pleats);
    };
    drape(QRectF(-Reach - 1, 0, Reach + 1 - H, Tall + Header));
    drape(QRectF(H, 0, Reach + 1 - H, Tall + Header));
    {
        const QRectF header(-Reach - 1, Tall, 2 * Reach + 2, Header + 2);
        QLinearGradient border(0, Tall, 0, Tall + Header);
        border.setColorAt(0, mix(masking, QColor(Qt::black), 0.3));
        border.setColorAt(0.15, masking);
        border.setColorAt(1, mix(masking, QColor(Qt::black), 0.2));
        p->fillRect(header, border);
    }
    p->setPen(QPen(m_accent, 0.06));
    p->setBrush(Qt::NoBrush);
    p->drawRect(QRectF(-H - 0.03, -0.01, 2 * H + 0.06, Tall + 0.04));

    // The hauling line, hanging in the stage-right wing from its pulley:
    // its marks run down as the doors are hauled open, up as they are
    // hauled shut.
    {
        const double lx = H + 1.2;
        const double top = Tall + Header * 0.55;
        const QColor rope = mix(QColor("#d8c79a"), m_foreground, 0.2);
        p->setPen(QPen(alpha(m_foreground, 0.5), 0.04));
        p->setBrush(mix(masking, m_foreground, 0.25));
        p->drawEllipse(QPointF(lx + 0.12, top), 0.2, 0.2);
        for (double dx : {0.0, 0.24}) {
            p->setPen(QPen(rope, 0.045, Qt::SolidLine, Qt::RoundCap));
            p->drawLine(QPointF(lx + dx, top), QPointF(lx + dx, 0.15));
            // Tape marks on each run, one running down while the other runs
            // up.
            const double run = dx == 0 ? -d.rope() : d.rope();
            const double spacing = 0.35;
            double first = std::fmod(run, spacing);
            if (first < 0)
                first += spacing;
            p->setPen(QPen(m_accent, 0.06, Qt::SolidLine, Qt::FlatCap));
            for (double y = top - first; y > 0.2; y -= spacing)
                p->drawLine(QPointF(lx + dx, y), QPointF(lx + dx, y - 0.06));
        }
        // The stagehand's hands on the rope while they haul.
        if (std::abs(d.pull()) > 1) {
            const double hold = 1.1;
            const double strength = std::min(1.0, std::abs(d.pull()) / 220.0);
            p->setPen(Qt::NoPen);
            p->setBrush(alpha(m_accent, 0.35 + 0.5 * strength));
            const double ax = d.pull() > 0 ? lx : lx + 0.24;
            const double dir = d.pull() > 0 ? -1 : 1;
            p->drawEllipse(QPointF(ax, hold), 0.1, 0.13);
            QPolygonF arrow({QPointF(ax - 0.12, hold + dir * 0.25), QPointF(ax + 0.12, hold + dir * 0.25),
                             QPointF(ax, hold + dir * 0.45)});
            p->drawPolygon(arrow);
        }
    }

    // The stage floor.
    QLinearGradient floor(0, 0, 0, -Apron);
    floor.setColorAt(0, mix(color("yellow", QColor("#a0804a")), m_background, 0.55));
    floor.setColorAt(1, mix(m_background, QColor(Qt::black), 0.3));
    p->fillRect(QRectF(-Reach - 1, -Apron - 1, 2 * Reach + 2, Apron + 1), floor);
    p->restore();
}

void DoorView::paintPlan(QPainter *p) {
    const Doors &d = m_backend->doors();
    const int n = d.panels();
    const double w = d.panelWidth();
    const double margin = 10;
    const double scale = (width() - 2 * margin) / (2 * Reach);
    auto X = [&](double metres) { return width() / 2 + metres * scale; };

    // From upstage (the top) down: the rope loop's two runs, a track for
    // each panel, the lead's furthest up, and the proscenium wall.
    const double ropeTop = margin + 4;
    const double ropeGap = std::min(16.0, height() * 0.09);
    const double tracksTop = ropeTop + ropeGap + std::min(20.0, height() * 0.12);
    const double wall = height() - margin - 8;
    const double row = (wall - 12 - tracksTop) / std::max(1, n - 1 + 1);
    const double bar = std::clamp(row * 0.5, 3.0, 12.0);

    // The rope: an endless loop round a pulley at each end of the track.
    const double pulley = H + w + 0.35;
    const QColor rope = mix(QColor("#d8c79a"), m_foreground, 0.2);
    p->setPen(QPen(rope, 2));
    p->setBrush(Qt::NoBrush);
    p->drawRoundedRect(QRectF(QPointF(X(-pulley) - ropeGap / 2, ropeTop), QPointF(X(pulley) + ropeGap / 2, ropeTop + ropeGap)),
                       ropeGap / 2, ropeGap / 2);
    p->setPen(QPen(alpha(m_foreground, 0.6), 1.5));
    p->setBrush(mix(m_background, m_foreground, 0.15));
    for (double side : {-1.0, 1.0})
        p->drawEllipse(QPointF(X(side * pulley), ropeTop + ropeGap / 2), ropeGap / 2 - 1, ropeGap / 2 - 1);
    // Marks on the rope: the run the right lead is clamped to goes out
    // with the doors opening, the other run the other way.
    {
        const double spacing = 0.5;
        p->setPen(QPen(m_accent, 3, Qt::SolidLine, Qt::FlatCap));
        for (int run = 0; run < 2; ++run) {
            const double shift = run == 0 ? d.rope() : -d.rope();
            double first = std::fmod(shift, spacing);
            if (first < 0)
                first += spacing;
            const double y = run == 0 ? ropeTop : ropeTop + ropeGap;
            for (double x = -pulley + first; x < pulley; x += spacing)
                p->drawLine(QPointF(X(x), y), QPointF(X(x) + 4, y));
        }
    }

    // The tracks and the stops at their ends.
    const QColor track = alpha(m_foreground, 0.35);
    for (int i = 0; i < n; ++i) {
        const double y = tracksTop + i * row;
        p->setPen(QPen(track, 1));
        p->drawLine(QPointF(X(-H - w - 0.05), y), QPointF(X(H + w + 0.05), y));
    }

    // The clamps, from each lead panel's inner edge up to its run of rope.
    for (int h = 0; h < 2; ++h) {
        const double side = h == 0 ? -1 : 1;
        const double x = X(side * d.position(h, 0));
        const double runY = h == 1 ? ropeTop : ropeTop + ropeGap;
        const double tension = std::min(1.0, std::abs(d.clampForce(h)) / 150.0);
        p->setPen(QPen(mix(alpha(m_foreground, 0.5), m_accent, tension), 2));
        p->drawLine(QPointF(x, runY), QPointF(x, tracksTop));
        p->setBrush(m_accent);
        p->drawEllipse(QPointF(x, runY), 3, 3);
    }

    // The panels on their tracks, the lead in the accent colour.
    for (int i = 0; i < n; ++i) {
        const double y = tracksTop + i * row;
        const QColor fill = mix(m_accent, color("blue", QColor("#3a5fcd")), n > 1 ? double(i) / (n - 1) : 0);
        for (int h = 0; h < 2; ++h) {
            const double side = h == 0 ? -1 : 1;
            const double x = d.position(h, i);
            const double a = X(side * x), b = X(side * (x + w));
            p->setPen(QPen(alpha(QColor(Qt::black), 0.4), 1));
            p->setBrush(fill);
            p->drawRoundedRect(QRectF(QPointF(std::min(a, b), y - bar / 2), QPointF(std::max(a, b), y + bar / 2)), 2, 2);
        }
    }

    // Strikes flash on the plan too.
    for (const auto &f : m_backend->flashes()) {
        const auto &s = f.strike;
        const double side = s.half == 0 ? -1 : 1;
        int i = std::clamp(s.panel, 0, n - 1);
        double x;
        if (s.panel < 0)
            x = 0;
        else if (s.panel >= n - 1)
            x = s.pickup ? d.closedPosition(n - 1) : d.openPosition() + w;
        else
            x = s.pickup ? d.position(s.half, s.panel + 1) : d.position(s.half, s.panel) + w;
        if (s.panel >= 0 && s.panel < n - 1)
            i = s.pickup ? s.panel + 1 : s.panel;
        const double life = 1 - f.age / FlashTime;
        QRadialGradient glow(QPointF(X(side * x), tracksTop + i * row), 14);
        glow.setColorAt(0, alpha(QColor(Qt::white), 0.9 * life));
        glow.setColorAt(1, alpha(m_accent, 0));
        p->setPen(Qt::NoPen);
        p->setBrush(glow);
        p->drawEllipse(QPointF(X(side * x), tracksTop + i * row), 14, 14);
    }

    // The proscenium wall, downstage of the wings where the stack stands.
    p->setPen(QPen(m_foreground, 4, Qt::SolidLine, Qt::FlatCap));
    p->drawLine(QPointF(X(-Reach), wall), QPointF(X(-H), wall));
    p->drawLine(QPointF(X(H), wall), QPointF(X(Reach), wall));
    p->setPen(QPen(alpha(m_foreground, 0.3), 1, Qt::DashLine));
    p->drawLine(QPointF(X(-H), wall), QPointF(X(H), wall));
}
