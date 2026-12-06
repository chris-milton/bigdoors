#include "doorview.h"

#include <QPainter>
#include <QQuickWindow>
#include <QPainterPath>
#include <QRadialGradient>
#include <QLinearGradient>
#include <cmath>
#include <cstdint>
#include <utility>

#include "backend.h"

namespace {

constexpr double H = Doors::HalfWidth;
constexpr double Tall = Doors::Height;
// What the elevation shows each side of the centre line: the opening and
// the wing the stack stands in, with the pulley beyond.
constexpr double Reach = H + 1.55;
// The header above the opening, hiding the track, and the stage apron.
constexpr double Header = 1.25;
constexpr double Apron = 0.45;
// How long a strike's flash lasts; as Backend.
constexpr double FlashTime = 0.35;
// How many times a second the portal's lamps step along.
constexpr double ChaseRate = 9.0;

QColor mix(const QColor &a, const QColor &b, double t) {
    return QColor::fromRgbF(float(a.redF() + (b.redF() - a.redF()) * t), float(a.greenF() + (b.greenF() - a.greenF()) * t),
                            float(a.blueF() + (b.blueF() - a.blueF()) * t), float(a.alphaF() + (b.alphaF() - a.alphaF()) * t));
}

QColor alpha(QColor c, double a) {
    c.setAlphaF(float(a));
    return c;
}

// The set is painted, not themed: a stage set keeps its colours whatever the
// desktop's.
namespace Set {
const QColor Ground("#24104a");
const QColor RayA("#ff4fa3");
const QColor RayB("#7b4dff");
const QColor Gold("#ffc928");
const QColor DeepGold("#c98a00");
const QColor Teal("#19d3c5");
const QColor Glitter("#0f7a2c");
const QColor Spark("#7dff8a");
const QColor Lamp("#fff4c8");
} // namespace Set

// The proscenium: how wide its border stands round the opening, and how
// round the opening's top corners are.
constexpr double Border = 0.95;
constexpr double Corner = 0.45;

// A star of so many points, upright.
QPainterPath star(QPointF centre, double outer, double inner, int points, double turn = 0) {
    QPainterPath path;
    for (int k = 0; k < 2 * points; ++k) {
        const double r = k % 2 ? inner : outer;
        const double a = M_PI / 2 + turn + M_PI * k / points;
        const QPointF at = centre + QPointF(r * std::cos(a), r * std::sin(a));
        if (k == 0)
            path.moveTo(at);
        else
            path.lineTo(at);
    }
    path.closeSubpath();
    return path;
}

// The opening's edge pushed out by this much: up one side, round the top
// corners and down the other, open at the floor (or closed along it).
QPainterPath openingEdge(double out, bool closed) {
    const double x = H + out, top = Tall + out, r = Corner + out;
    QPainterPath path;
    path.moveTo(-x, 0);
    path.lineTo(-x, top - r);
    path.quadTo(-x, top, -x + r, top);
    path.lineTo(x - r, top);
    path.quadTo(x, top, x, top - r);
    path.lineTo(x, 0);
    if (closed)
        path.closeSubpath();
    return path;
}

} // namespace

DoorView::DoorView(QQuickItem *parent) : QQuickPaintedItem(parent) {
    setAntialiasing(false);
    // From the house the stage fills the item, so Qt needn't blend it.
    setOpaquePainting(true);
    // New colours make the cached layers stale.
    connect(this, &DoorView::changed, this, [this] {
        m_stale = true;
        update();
    });
    // The lamps step along on their own, a frame only when one changes.
    m_chase.setInterval(int(1000 / ChaseRate));
    m_chase.setTimerType(Qt::PreciseTimer);
    connect(&m_chase, &QTimer::timeout, this, [this] { update(); });
    m_clock.start();
}

void DoorView::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) {
    QQuickPaintedItem::geometryChange(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size())
        m_stale = true;
}

void DoorView::itemChange(ItemChange change, const ItemChangeData &value) {
    QQuickPaintedItem::itemChange(change, value);
    if (change == ItemSceneChange) {
        if (m_window)
            disconnect(m_window, nullptr, this, nullptr);
        m_window = value.window;
        if (m_window)
            connect(m_window, &QWindow::visibilityChanged, this, &DoorView::updateChase);
        updateChase();
    } else if (change == ItemVisibleHasChanged) {
        updateChase();
    }
}

// The lamps chase while there is a window to see them in.
void DoorView::updateChase() {
    const bool shown = !m_plan && isVisible() && m_window && m_window->visibility() != QWindow::Hidden
                       && m_window->visibility() != QWindow::Minimized;
    if (shown == m_chase.isActive())
        return;
    if (shown)
        m_chase.start();
    else
        m_chase.stop();
    emit chasingChanged();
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
    // The plan has no lamps and nothing cached, and leaves the window's
    // background showing round it.
    setOpaquePainting(!plan);
    updateChase();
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
    // The picture on the doors, the app's own: a sunburst of hot pink and
    // violet round a gold star on a teal medallion, confetti stars thrown
    // across it, and a gold pinstripe round the edge. It spans both halves
    // shut, so it breaks apart as the panels telescope.
    const QPointF centre(0, 2.1);
    {
        QRadialGradient ground(centre, 4.5);
        ground.setColorAt(0, mix(Set::Ground, Set::RayB, 0.5));
        ground.setColorAt(1, Set::Ground);
        p->fillRect(QRectF(-H, 0, 2 * H, Tall), ground);
    }
    const int rays = 32;
    for (int k = 0; k < rays; ++k) {
        const double a0 = 2 * M_PI * k / rays, a1 = 2 * M_PI * (k + 0.5) / rays;
        QPainterPath ray;
        ray.moveTo(centre);
        ray.lineTo(centre + QPointF(9 * std::cos(a0), 9 * std::sin(a0)));
        ray.lineTo(centre + QPointF(9 * std::cos(a1), 9 * std::sin(a1)));
        ray.closeSubpath();
        p->fillPath(ray, alpha(k % 2 ? Set::RayA : Set::RayB, 0.85));
    }
    // The rays fade toward the edges.
    {
        QRadialGradient fade(centre, 4.2);
        fade.setColorAt(0.25, alpha(Set::Ground, 0));
        fade.setColorAt(1, alpha(Set::Ground, 0.7));
        p->fillRect(QRectF(-H, 0, 2 * H, Tall), fade);
    }

    // Confetti stars, scattered the same way every time, clear of the
    // medallion.
    {
        static const QColor confetti[] = {Set::Gold, Set::Lamp, Set::Teal, QColor("#7cff6b"), QColor("#ff8a3d"),
                                          Set::RayA, QColor(Qt::white)};
        std::uint32_t seed = 2024;
        auto next = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 8) / double(1u << 24);
        };
        p->setPen(Qt::NoPen);
        for (int k = 0; k < 70; ++k) {
            const QPointF at(-H + 0.45 + next() * (2 * H - 0.9), 0.45 + next() * (Tall - 0.9));
            const double size = 0.07 + 0.13 * next();
            const int points = next() < 0.5 ? 5 : 6;
            const double turn = next() * M_PI;
            const QColor c = confetti[int(next() * 7) % 7];
            if (std::hypot(at.x() - centre.x(), at.y() - centre.y()) < 1.35)
                continue;
            p->setBrush(c);
            p->drawPath(star(at, size, size * 0.45, points, turn));
        }
    }

    // The medallion: a teal disc ringed in white and gold, a gold star on it.
    p->setPen(QPen(Set::Gold, 0.09));
    p->setBrush(Set::Teal);
    p->drawEllipse(centre, 1.12, 1.12);
    p->setPen(QPen(QColor(Qt::white), 0.04));
    p->setBrush(Qt::NoBrush);
    p->drawEllipse(centre, 0.98, 0.98);
    p->setPen(QPen(Set::DeepGold, 0.05, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p->setBrush(Set::Gold);
    p->drawPath(star(centre, 0.86, 0.36, 5));
    p->setPen(Qt::NoPen);
    p->setBrush(alpha(QColor(Qt::white), 0.45));
    p->drawPath(star(centre + QPointF(-0.05, 0.1), 0.42, 0.17, 5));

    // The pinstripes, gold and teal, round the doors' edge.
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(Set::Gold, 0.07));
    p->drawRoundedRect(QRectF(-H + 0.22, 0.22, 2 * H - 0.44, Tall - 0.44), 0.3, 0.3);
    p->setPen(QPen(Set::Teal, 0.03));
    p->drawRoundedRect(QRectF(-H + 0.36, 0.36, 2 * H - 0.72, Tall - 0.72), 0.2, 0.2);
}

double DoorView::scale() const {
    // The whole portal, the wings and the apron fit.
    return std::min(width() / (2 * Reach), height() / (Tall + Header + Apron));
}

QTransform DoorView::world() const {
    const double s = scale();
    const double floorY = height() / 2 + s * (Tall + Header - Apron) / 2;
    return QTransform(s, 0, 0, -s, width() / 2, floorY);
}

void DoorView::paintBackdrop(QPainter *p) const {
    // Behind the doors: the stage lit for the reveal, a spotlight on a
    // turntable.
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

void DoorView::paintSurround(QPainter *p) {
    // The legs that hide the stack in the wings, and the border over the
    // track: velour, hung in pleats, lit a little from the front.
    const QColor masking = mix(mix(m_background, color("red", QColor("#8a1c2b")), 0.28), QColor(Qt::black), 0.25);
    auto drape = [&](const QRectF &r) {
        QLinearGradient pleats(r.left(), 0, r.left() + 0.35, 0);
        pleats.setSpread(QGradient::RepeatSpread);
        pleats.setColorAt(0, mix(masking, QColor(Qt::black), 0.35));
        pleats.setColorAt(0.5, mix(masking, m_foreground, 0.08));
        pleats.setColorAt(1, mix(masking, QColor(Qt::black), 0.35));
        p->fillRect(r, pleats);
    };
    drape(QRectF(-Reach - 1, 0, Reach + 1 - H, Tall + Header + 1));
    drape(QRectF(H, 0, Reach + 1 - H, Tall + Header + 1));
    {
        const QRectF header(-Reach - 1, Tall, 2 * Reach + 2, Header + 2);
        QLinearGradient border(0, Tall, 0, Tall + Header);
        border.setColorAt(0, mix(masking, QColor(Qt::black), 0.3));
        border.setColorAt(0.15, masking);
        border.setColorAt(1, mix(masking, QColor(Qt::black), 0.2));
        p->fillRect(header, border);
    }

    // The show portal round the opening: a broad border of green glitter,
    // its outer top corners rounded, edged in gold, with a gold stripe, and
    // a run of chaser lamps (drawn as they chase) round the opening.
    const QPainterPath frame = openingEdge(Border, true).subtracted(openingEdge(0, true));
    if (m_glitter.isNull()) {
        // A tile of glitter: the base colour, grainy, and a scatter of
        // sparks, each a pixel or a small cross.
        m_glitter = QImage(160, 160, QImage::Format_RGB32);
        std::uint32_t seed = 99;
        auto next = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 8) / double(1u << 24);
        };
        for (int y = 0; y < m_glitter.height(); ++y)
            for (int x = 0; x < m_glitter.width(); ++x)
                m_glitter.setPixelColor(x, y, mix(Set::Glitter, QColor(Qt::black), 0.1 + 0.5 * next()));
        for (int k = 0; k < 1500; ++k) {
            const int x = int(next() * 160), y = int(next() * 160);
            const double bright = next();
            const QColor spark = mix(Set::Spark, QColor(Qt::white), bright);
            m_glitter.setPixelColor(x, y, spark);
            if (bright > 0.85) {
                for (auto [dx, dy] : {std::pair{1, 0}, {-1, 0}, {0, 1}, {0, -1}})
                    m_glitter.setPixelColor((x + dx + 160) % 160, (y + dy + 160) % 160, mix(spark, Set::Glitter, 0.4));
            }
        }
    }
    QBrush glitter(m_glitter);
    // The tile in pixels, whatever the scale.
    const double s = scale();
    glitter.setTransform(QTransform::fromScale(1 / s, -1 / s));
    p->setPen(Qt::NoPen);
    p->fillPath(frame, glitter);
    // Light falling across it from above.
    QLinearGradient sheen(0, Tall + Border, 0, 0);
    sheen.setColorAt(0, alpha(QColor(Qt::white), 0.12));
    sheen.setColorAt(1, alpha(QColor(Qt::black), 0.25));
    p->fillPath(frame, sheen);
    // Gold edging, outside and in, and the stripe between.
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(Set::DeepGold, 0.07));
    p->drawPath(openingEdge(Border - 0.035, false));
    p->setPen(QPen(Set::Gold, 0.1, Qt::SolidLine, Qt::FlatCap));
    p->drawPath(openingEdge(0.6, false));
    p->setPen(QPen(mix(Set::Gold, QColor(Qt::black), 0.35), 0.06));
    p->drawPath(openingEdge(0.03, false));
    p->setPen(QPen(Set::Gold, 0.035));
    p->drawPath(openingEdge(0.075, false));
    // The lamps' sockets, dark until a lamp lights in one.
    for (const QPointF &at : m_lamps) {
        p->setPen(QPen(mix(Set::DeepGold, QColor(Qt::black), 0.3), 0.015));
        p->setBrush(QColor("#4a3d30"));
        p->drawEllipse(at, 0.065, 0.065);
    }

    // The stage floor.
    QLinearGradient floor(0, 0, 0, -Apron);
    floor.setColorAt(0, mix(color("yellow", QColor("#a0804a")), m_background, 0.55));
    floor.setColorAt(1, mix(m_background, QColor(Qt::black), 0.3));
    p->fillRect(QRectF(-Reach - 1, -Apron - 20, 2 * Reach + 2, Apron + 20), floor);
}

void DoorView::rebuild(double ratio) {
    m_builtSize = size();
    m_builtRatio = ratio;
    m_stale = false;
    const QSize pixels(int(std::ceil(width() * ratio)), int(std::ceil(height() * ratio)));
    const double s = scale();

    // Where the lamps stand, along a line between the stripe and the
    // opening, and where the glitter twinkles.
    m_lamps.clear();
    {
        const QPainterPath run = openingEdge(0.32, false);
        const double length = run.length();
        const int lamps = int(length / 0.24);
        for (int k = 0; k <= lamps; ++k) {
            const QPointF at = run.pointAtPercent(run.percentAtLength(length * k / lamps));
            if (at.y() >= 0.1)
                m_lamps.push_back(at);
        }
    }
    m_twinkles.clear();
    {
        const QPainterPath frame = openingEdge(Border, true).subtracted(openingEdge(0, true));
        std::uint32_t seed = 7;
        auto next = [&seed] {
            seed = seed * 1664525u + 1013904223u;
            return (seed >> 8) / double(1u << 24);
        };
        for (int k = 0; k < 90; ++k) {
            const QPointF at((next() * 2 - 1) * (H + Border), next() * (Tall + Border));
            const double phase = next() * 2 * M_PI, rate = 2 + 4 * next();
            // On the glitter outside the stripe, clear of the gold edge.
            const bool outside = std::abs(at.x()) > H + 0.7 || at.y() > Tall + 0.7;
            const bool clear = std::abs(at.x()) < H + Border - 0.15 && at.y() < Tall + Border - 0.15 && at.y() > 0.15;
            if (outside && clear && frame.contains(at))
                m_twinkles.push_back({at, phase, rate});
        }
    }

    auto layer = [&](QImage &image, bool opaque, auto draw) {
        image = QImage(pixels, opaque ? QImage::Format_RGB32 : QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(ratio);
        image.fill(opaque ? mix(m_background, QColor(Qt::black), 0.5) : QColor(Qt::transparent));
        QPainter painter(&image);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setTransform(world());
        draw(&painter);
    };
    layer(m_back, true, [&](QPainter *p) { paintBackdrop(p); });
    layer(m_front, false, [&](QPainter *p) { paintSurround(p); });

    // The picture, the size it is drawn on the doors.
    m_art = QImage(QSize(int(std::ceil(2 * H * s * ratio)), int(std::ceil(Tall * s * ratio))), QImage::Format_RGB32);
    m_art.setDevicePixelRatio(ratio);
    {
        QPainter painter(&m_art);
        painter.setRenderHint(QPainter::Antialiasing);
        painter.setTransform(QTransform(s, 0, 0, -s, H * s, Tall * s));
        paintArt(&painter);
    }

    // A lit lamp, with its glow, and the glitter's glint.
    const int lamp = int(std::ceil(2 * 0.17 * s * ratio)) | 1;
    m_lampOn = QImage(lamp, lamp, QImage::Format_ARGB32_Premultiplied);
    m_lampOn.setDevicePixelRatio(ratio);
    m_lampOn.fill(Qt::transparent);
    {
        QPainter painter(&m_lampOn);
        painter.setRenderHint(QPainter::Antialiasing);
        const double c = lamp / ratio / 2;
        painter.translate(c, c);
        painter.scale(s, s);
        QRadialGradient halo(QPointF(0, 0), 0.17);
        halo.setColorAt(0, alpha(Set::Lamp, 0.55));
        halo.setColorAt(1, alpha(Set::Lamp, 0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(halo);
        painter.drawEllipse(QPointF(0, 0), 0.17, 0.17);
        painter.setPen(QPen(mix(Set::DeepGold, QColor(Qt::black), 0.3), 0.015));
        painter.setBrush(Set::Lamp);
        painter.drawEllipse(QPointF(0, 0), 0.065, 0.065);
    }
    const int glint = int(std::ceil(2 * 0.09 * s * ratio)) | 1;
    m_glint = QImage(glint, glint, QImage::Format_ARGB32_Premultiplied);
    m_glint.setDevicePixelRatio(ratio);
    m_glint.fill(Qt::transparent);
    {
        QPainter painter(&m_glint);
        painter.setRenderHint(QPainter::Antialiasing);
        const double c = glint / ratio / 2;
        painter.translate(c, c);
        painter.scale(s, -s);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(Qt::white));
        painter.drawPath(star(QPointF(0, 0), 0.09, 0.014, 4));
    }
}

void DoorView::paintFront(QPainter *p) {
    const Doors &d = m_backend->doors();
    const int n = d.panels();
    const double w = d.panelWidth();
    const double ratio = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    if (m_stale || m_builtSize != size() || m_builtRatio != ratio)
        rebuild(ratio);
    const double s = scale();
    const QTransform toScreen = world();
    const double seconds = m_clock.isValid() ? m_clock.elapsed() / 1000.0 : 0.0;

    // The stage behind, drawn once.
    p->drawImage(QPointF(0, 0), m_back);

    // The panels, from the lead (furthest upstage) out to the jamb panel:
    // each the slice of the picture it carries, set where it now stands, a
    // whole pixel at a time so it is copied rather than resampled, with a
    // little shadow cast on the panels behind it and its stiles a shade
    // darker.
    const QPointF topLeft = toScreen.map(QPointF(-H, Tall));
    const double pixelsHigh = Tall * s;
    auto snap = [ratio](double x) { return std::round(x * ratio) / ratio; };
    for (int i = 0; i < n; ++i) {
        for (int h = 0; h < 2; ++h) {
            const double side = h == 0 ? -1 : 1;
            const double x = d.position(h, i);
            // The panel's left edge in metres, now and with the doors shut.
            const double left = side > 0 ? x : -x - w;
            const double shutLeft = side > 0 ? d.closedPosition(i) : -d.closedPosition(i) - w;
            const QRectF target(snap(toScreen.map(QPointF(left, 0)).x()), topLeft.y(), w * s, pixelsHigh);
            const QRectF source((shutLeft + H) * s * ratio, 0, w * s * ratio, m_art.height());
            if (i > 0) {
                const double edge = side > 0 ? target.left() : target.right();
                const double reach = 0.12 * s;
                QLinearGradient shade(edge, 0, edge - side * reach, 0);
                shade.setColorAt(0, alpha(QColor(Qt::black), 0.45));
                shade.setColorAt(1, alpha(QColor(Qt::black), 0));
                p->fillRect(QRectF(std::min(edge, edge - side * reach), target.top(), reach, target.height()), shade);
            }
            p->drawImage(target, m_art, source);
            p->setPen(QPen(alpha(QColor(Qt::black), 0.55), std::max(1.0, 0.025 * s)));
            p->setBrush(Qt::NoBrush);
            p->drawRect(target.adjusted(0.5, 0.5, -0.5, -0.5));
        }
    }

    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setTransform(toScreen, true);
    // Strikes flash where the stops meet, up at the track.
    for (const auto &f : m_backend->flashes()) {
        const auto &st = f.strike;
        const double side = st.half == 0 ? -1 : 1;
        double x;
        if (st.panel < 0)
            x = 0;
        else if (st.panel >= n - 1)
            x = st.pickup ? d.closedPosition(n - 1) : d.openPosition() + w;
        else
            x = st.pickup ? d.position(st.half, st.panel + 1) : d.position(st.half, st.panel) + w;
        const double life = 1 - f.age / FlashTime;
        const double r = 0.15 + 0.25 * std::min(1.0, st.impulse / 40.0);
        QRadialGradient glow(QPointF(side * x, Tall - 0.2), r);
        glow.setColorAt(0, alpha(QColor(Qt::white), 0.9 * life));
        glow.setColorAt(0.4, alpha(Set::Gold, 0.6 * life));
        glow.setColorAt(1, alpha(Set::Gold, 0));
        p->setPen(Qt::NoPen);
        p->setBrush(glow);
        p->drawEllipse(QPointF(side * x, Tall - 0.2), r, r);
    }
    p->restore();

    // The curtains, the portal and the floor, drawn once.
    p->drawImage(QPointF(0, 0), m_front);

    // The glitter glints, and the lamps chase: two lit in every three, the
    // dark one stepping along nine times a second.
    for (const auto &t : m_twinkles) {
        const double glint = std::pow(std::max(0.0, std::sin(seconds * t.rate + t.phase)), 6);
        if (glint < 0.1)
            continue;
        p->setOpacity(glint);
        p->drawImage(toScreen.map(t.at) - QPointF(m_glint.width(), m_glint.height()) / ratio / 2, m_glint);
    }
    p->setOpacity(1);
    const int chase = int(std::floor(seconds * ChaseRate));
    for (std::size_t k = 0; k < m_lamps.size(); ++k) {
        if ((int(k) + chase) % 3 == 0)
            continue;
        p->drawImage(toScreen.map(m_lamps[k]) - QPointF(m_lampOn.width(), m_lampOn.height()) / ratio / 2, m_lampOn);
    }

    // The hauling line, hanging in the stage-right wing from its pulley:
    // its marks run down as the doors are hauled open, up as they are
    // hauled shut.
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setTransform(toScreen, true);
    {
        const double lx = H + 1.15;
        const double top = Tall + 0.55;
        const QColor rope = mix(QColor("#d8c79a"), m_foreground, 0.2);
        p->setPen(QPen(alpha(m_foreground, 0.5), 0.04));
        p->setBrush(mix(m_background, m_foreground, 0.25));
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
    p->restore();
}

void DoorView::paintPlan(QPainter *p) {
    const Doors &d = m_backend->doors();
    const int n = d.panels();
    const double w = d.panelWidth();
    const double margin = 10;
    // The whole track fits, with the stack open in the wings and the rope's
    // pulleys beyond it; wider panels need a longer track.
    const double pulley = H + w + 0.35;
    const double reach = pulley + 0.3;
    const double scale = (width() - 2 * margin) / (2 * reach);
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
    p->drawLine(QPointF(X(-reach), wall), QPointF(X(-H), wall));
    p->drawLine(QPointF(X(H), wall), QPointF(X(reach), wall));
    p->setPen(QPen(alpha(m_foreground, 0.3), 1, Qt::DashLine));
    p->drawLine(QPointF(X(-H), wall), QPointF(X(H), wall));
}
