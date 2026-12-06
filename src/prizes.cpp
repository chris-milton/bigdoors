#include "prizes.h"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QRadialGradient>
#include <array>
#include <cmath>
#include <cstdint>

namespace {

// Towards white (t > 0) or black (t < 0) by so much.
QColor shade(const QColor &c, double t) {
    const QColor to = t > 0 ? QColor(Qt::white) : QColor(Qt::black);
    const double k = std::abs(t);
    return QColor::fromRgbF(float(c.redF() + (to.redF() - c.redF()) * k), float(c.greenF() + (to.greenF() - c.greenF()) * k),
                            float(c.blueF() + (to.blueF() - c.blueF()) * k), c.alphaF());
}

QColor alpha(QColor c, double a) {
    c.setAlphaF(float(a));
    return c;
}

QPen stroke(const QColor &c, double width) { return QPen(c, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin); }

// A seeded scatter, the same every time it is drawn.
struct Scatter {
    std::uint32_t seed;
    double next() {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / double(1u << 24);
    }
};

// Something turned about a point, drawn by draw with that point as origin.
template <typename Draw> void turned(QPainter *p, QPointF at, double degrees, Draw draw) {
    p->save();
    p->translate(at);
    p->rotate(degrees);
    draw();
    p->restore();
}

// The top of the turntable, high enough that the lamps round its edge
// clear the stage floor in front.
constexpr double Deck = 0.3;

const QColor Gold("#ffc928");
const QColor Lamp("#fff4c8");
const QColor Wood("#7a4a26");
const QColor Shirt("#f4f1ea");

// A person standing to face the house: a model in a sequinned gown, or a
// host in a tuxedo. The head is drawn a touch large, as a set designer
// would, so a face reads from the back of the house.
struct Figure {
    double x = 0;
    double floor = 0.2;
    double height = 1.75;
    QColor skin;
    QColor hair;
    QColor outfit;
    QColor trim = Gold;
    bool gown = true;
    // Each arm, the house-left one and the house-right one: how far the
    // upper arm swings out from hanging straight down, and how much further
    // the forearm turns, in radians, out being away from the body.
    std::array<double, 2> houseLeft{0.15, 0.1};
    std::array<double, 2> houseRight{0.15, 0.1};
    bool microphone = false; // in the house-right hand
    std::uint32_t seed = 1;
};

// The poses an arm takes.
constexpr std::array<double, 2> Presenting{1.25, 0.3};
constexpr std::array<double, 2> OnHip{0.5, -1.2};
constexpr std::array<double, 2> Waving{2.3, 0.6};
constexpr std::array<double, 2> HoldingMic{0.35, -2.5};

void drawFigure(QPainter *p, const Figure &f) {
    const double h = f.height;
    auto at = [&](double dx, double dy) { return QPointF(f.x + dx * h, f.floor + dy * h); };
    p->save();
    p->setPen(Qt::NoPen);

    // Long hair falls behind the shoulders.
    if (f.gown) {
        QPainterPath back;
        back.moveTo(at(-0.066, 0.93));
        back.cubicTo(at(-0.095, 0.86), at(-0.105, 0.79), at(-0.09, 0.73));
        back.cubicTo(at(-0.05, 0.71), at(0.05, 0.71), at(0.09, 0.73));
        back.cubicTo(at(0.105, 0.79), at(0.095, 0.86), at(0.066, 0.93));
        back.closeSubpath();
        p->setBrush(shade(f.hair, -0.2));
        p->drawPath(back);
    }

    p->setBrush(shade(f.skin, -0.12));
    p->drawRect(QRectF(at(-0.022, 0.81), at(0.022, 0.88)));

    if (f.gown) {
        // Bare shoulders above a strapless bodice, and the gown flaring to a
        // little train.
        QPainterPath shoulders;
        shoulders.moveTo(at(-0.118, 0.77));
        shoulders.cubicTo(at(-0.122, 0.815), at(-0.07, 0.835), at(-0.024, 0.84));
        shoulders.lineTo(at(0.024, 0.84));
        shoulders.cubicTo(at(0.07, 0.835), at(0.122, 0.815), at(0.118, 0.77));
        shoulders.closeSubpath();
        p->setBrush(f.skin);
        p->drawPath(shoulders);

        QPainterPath gown;
        gown.moveTo(at(-0.1, 0.785));
        gown.cubicTo(at(-0.05, 0.805), at(0.05, 0.805), at(0.1, 0.785));
        gown.cubicTo(at(0.095, 0.7), at(0.065, 0.64), at(0.066, 0.6));
        gown.cubicTo(at(0.075, 0.55), at(0.1, 0.5), at(0.095, 0.42));
        gown.cubicTo(at(0.09, 0.25), at(0.15, 0.08), at(0.24, 0.0));
        gown.lineTo(at(-0.19, 0.0));
        gown.cubicTo(at(-0.12, 0.08), at(-0.085, 0.25), at(-0.095, 0.42));
        gown.cubicTo(at(-0.1, 0.5), at(-0.075, 0.55), at(-0.066, 0.6));
        gown.cubicTo(at(-0.065, 0.64), at(-0.095, 0.7), at(-0.1, 0.785));
        gown.closeSubpath();
        QLinearGradient cloth(at(-0.2, 0), at(0.24, 0));
        cloth.setColorAt(0, shade(f.outfit, -0.4));
        cloth.setColorAt(0.35, shade(f.outfit, 0.22));
        cloth.setColorAt(0.6, f.outfit);
        cloth.setColorAt(1, shade(f.outfit, -0.5));
        p->setBrush(cloth);
        p->drawPath(gown);
        // Sequins catching the light.
        Scatter r{f.seed};
        const QRectF box = gown.boundingRect();
        for (int k = 0; k < 160; ++k) {
            const QPointF s(box.left() + r.next() * box.width(), box.top() + r.next() * box.height());
            const double glint = r.next();
            if (!gown.contains(s))
                continue;
            p->setBrush(alpha(shade(f.outfit, 0.75), 0.25 + 0.65 * glint));
            p->drawEllipse(s, 0.005 * h, 0.005 * h);
        }
    } else {
        // Trousers and patent shoes.
        p->setBrush(QColor("#1c1b26"));
        p->drawPolygon(QPolygonF({at(-0.092, 0.5), at(-0.004, 0.5), at(-0.014, 0.025), at(-0.07, 0.025)}));
        p->drawPolygon(QPolygonF({at(0.004, 0.5), at(0.092, 0.5), at(0.07, 0.025), at(0.014, 0.025)}));
        p->setBrush(QColor("#0d0d10"));
        p->drawEllipse(at(-0.05, 0.014), 0.05 * h, 0.016 * h);
        p->drawEllipse(at(0.05, 0.014), 0.05 * h, 0.016 * h);

        // The jacket, the shirt in its V, satin lapels and a bow tie.
        QPainterPath jacket;
        jacket.moveTo(at(-0.03, 0.85));
        jacket.lineTo(at(-0.11, 0.83));
        jacket.cubicTo(at(-0.135, 0.82), at(-0.13, 0.78), at(-0.125, 0.74));
        jacket.lineTo(at(-0.112, 0.47));
        jacket.lineTo(at(0.112, 0.47));
        jacket.lineTo(at(0.125, 0.74));
        jacket.cubicTo(at(0.13, 0.78), at(0.135, 0.82), at(0.11, 0.83));
        jacket.lineTo(at(0.03, 0.85));
        jacket.closeSubpath();
        QLinearGradient cloth(at(-0.13, 0), at(0.13, 0));
        cloth.setColorAt(0, shade(f.outfit, -0.35));
        cloth.setColorAt(0.4, shade(f.outfit, 0.15));
        cloth.setColorAt(1, shade(f.outfit, -0.45));
        p->setBrush(cloth);
        p->drawPath(jacket);
        p->setBrush(Shirt);
        p->drawPolygon(QPolygonF({at(-0.036, 0.85), at(0.036, 0.85), at(0, 0.64)}));
        p->setBrush(f.trim);
        p->drawPolygon(QPolygonF({at(-0.036, 0.85), at(-0.076, 0.828), at(-0.012, 0.615), at(0, 0.64)}));
        p->drawPolygon(QPolygonF({at(0.036, 0.85), at(0.076, 0.828), at(0.012, 0.615), at(0, 0.64)}));
        p->drawPolygon(QPolygonF({at(-0.088, 0.73), at(-0.058, 0.73), at(-0.068, 0.752)}));
        p->drawEllipse(at(0, 0.575), 0.009 * h, 0.009 * h);
        p->drawEllipse(at(0, 0.535), 0.009 * h, 0.009 * h);
        p->setBrush(QColor("#111114"));
        p->drawPolygon(QPolygonF({at(0, 0.83), at(-0.034, 0.846), at(-0.034, 0.812)}));
        p->drawPolygon(QPolygonF({at(0, 0.83), at(0.034, 0.846), at(0.034, 0.812)}));
        p->drawEllipse(at(0, 0.83), 0.009 * h, 0.009 * h);
    }

    // The head: ears, face, and hair over the top.
    p->setBrush(shade(f.skin, -0.1));
    p->drawEllipse(at(-0.056, 0.91), 0.012 * h, 0.02 * h);
    p->drawEllipse(at(0.056, 0.91), 0.012 * h, 0.02 * h);
    p->setBrush(f.skin);
    p->drawEllipse(at(0, 0.915), 0.057 * h, 0.068 * h);
    p->setBrush(alpha(QColor("#ff7f7f"), 0.22));
    p->drawEllipse(at(-0.034, 0.897), 0.012 * h, 0.008 * h);
    p->drawEllipse(at(0.034, 0.897), 0.012 * h, 0.008 * h);
    p->setBrush(QColor("#24160f"));
    p->drawEllipse(at(-0.021, 0.92), 0.0065 * h, 0.008 * h);
    p->drawEllipse(at(0.021, 0.92), 0.0065 * h, 0.008 * h);
    p->setBrush(Qt::NoBrush);
    p->setPen(stroke(shade(f.hair, -0.2), 0.0055 * h));
    p->drawLine(at(-0.033, 0.94), at(-0.012, 0.944));
    p->drawLine(at(0.033, 0.94), at(0.012, 0.944));
    QPainterPath smile;
    smile.moveTo(at(-0.022, 0.893));
    smile.quadTo(at(0, 0.872), at(0.022, 0.893));
    p->setPen(stroke(f.gown ? QColor("#b0283e") : QColor("#6b2a22"), 0.0065 * h));
    p->drawPath(smile);
    p->setPen(Qt::NoPen);
    QPainterPath cap;
    if (f.gown) {
        cap.moveTo(at(-0.064, 0.86));
        cap.cubicTo(at(-0.085, 1.05), at(0.085, 1.05), at(0.064, 0.86));
        cap.cubicTo(at(0.06, 0.93), at(0.03, 0.965), at(-0.025, 0.955));
        cap.cubicTo(at(-0.05, 0.94), at(-0.058, 0.9), at(-0.064, 0.86));
    } else {
        cap.moveTo(at(-0.058, 0.92));
        cap.cubicTo(at(-0.07, 1.04), at(0.07, 1.04), at(0.058, 0.92));
        cap.cubicTo(at(0.05, 0.955), at(0.02, 0.968), at(-0.03, 0.958));
        cap.cubicTo(at(-0.045, 0.95), at(-0.052, 0.94), at(-0.058, 0.92));
    }
    cap.closeSubpath();
    p->setBrush(f.hair);
    p->drawPath(cap);

    // The arms, in front of the body.
    auto arm = [&](double side, const std::array<double, 2> &a, bool mic) {
        const QPointF shoulder = at(side * 0.098, 0.8);
        const QPointF elbow = shoulder + QPointF(side * std::sin(a[0]), -std::cos(a[0])) * (0.17 * h);
        const double b = a[0] + a[1];
        const QPointF along(side * std::sin(b), -std::cos(b));
        const QPointF hand = elbow + along * (0.155 * h);
        const QColor sleeve = f.gown ? f.skin : f.outfit;
        p->setBrush(Qt::NoBrush);
        p->setPen(stroke(sleeve, 0.05 * h));
        p->drawLine(shoulder, elbow);
        p->setPen(stroke(sleeve, 0.044 * h));
        p->drawLine(elbow, hand - along * (0.012 * h));
        if (!f.gown) {
            p->setPen(stroke(Shirt, 0.034 * h));
            p->drawLine(hand - along * (0.026 * h), hand - along * (0.016 * h));
        }
        if (mic) {
            // The long, thin microphone, held low with its head at the chin.
            const QPointF head = at(0.046, 0.866);
            p->setPen(stroke(QColor("#2b2b30"), 0.014 * h));
            p->drawLine(hand + QPointF(0, -0.05 * h), head);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor("#b9bcc4"));
            p->drawEllipse(head, 0.016 * h, 0.02 * h);
        }
        p->setPen(Qt::NoPen);
        p->setBrush(f.skin);
        p->drawEllipse(hand, 0.025 * h, 0.025 * h);
    };
    arm(-1, f.houseLeft, false);
    arm(1, f.houseRight, f.microphone);
    p->restore();
}

// The turntable the prize stands on, with a band of lamps round its edge.
void drawTurntable(QPainter *p, double rx) {
    const double ry = 0.2, top = Deck, depth = 0.1;
    p->setPen(Qt::NoPen);
    p->setBrush(QColor("#2c2638"));
    p->drawEllipse(QPointF(0, top - depth), rx, ry);
    p->drawRect(QRectF(-rx, top - depth, 2 * rx, depth));
    const int lamps = int(rx * 9);
    for (int k = 1; k < lamps; ++k) {
        const double a = M_PI + M_PI * k / lamps;
        p->setBrush(k % 2 ? Lamp : Gold);
        p->drawEllipse(QPointF(rx * std::cos(a), top - depth / 2 + ry * std::sin(a)), 0.03, 0.03);
    }
    QRadialGradient deck(QPointF(-rx * 0.3, top + ry), rx * 1.2);
    deck.setColorAt(0, QColor("#dfe2ea"));
    deck.setColorAt(1, QColor("#858a9b"));
    p->setBrush(deck);
    p->setPen(QPen(Gold, 0.035));
    p->drawEllipse(QPointF(0, top), rx, ry);
    p->setPen(Qt::NoPen);
}

// An oval rug, with a border.
void drawRug(QPainter *p, double x, double rx, const QColor &c) {
    p->setPen(Qt::NoPen);
    p->setBrush(c);
    p->drawEllipse(QPointF(x, 0.17), rx, 0.17);
    p->setBrush(Qt::NoBrush);
    p->setPen(QPen(shade(c, 0.35), 0.03));
    p->drawEllipse(QPointF(x, 0.17), rx - 0.15, 0.11);
    p->setPen(Qt::NoPen);
}

void drawMystery(QPainter *p) {
    drawTurntable(p, 1.9);
    // Something under a velvet cloth, tied round with a gold cord.
    p->translate(0, Deck - 0.2);
    QPainterPath cloth;
    cloth.moveTo(-0.85, 0.2);
    cloth.cubicTo(-0.9, 1.05, -0.55, 1.55, 0, 1.6);
    cloth.cubicTo(0.55, 1.55, 0.9, 1.05, 0.85, 0.2);
    cloth.cubicTo(0.55, 0.13, 0.4, 0.26, 0.15, 0.17);
    cloth.cubicTo(-0.15, 0.1, -0.45, 0.25, -0.85, 0.2);
    cloth.closeSubpath();
    QLinearGradient velvet(-0.9, 0, 0.9, 0);
    velvet.setColorAt(0, QColor("#4e0a16"));
    velvet.setColorAt(0.35, QColor("#c42640"));
    velvet.setColorAt(0.65, QColor("#9b1c31"));
    velvet.setColorAt(1, QColor("#3e0812"));
    p->setBrush(velvet);
    p->drawPath(cloth);
    p->setBrush(Qt::NoBrush);
    p->setPen(stroke(alpha(QColor(Qt::black), 0.28), 0.035));
    for (double x : {-0.55, -0.2, 0.2, 0.55}) {
        QPainterPath fold;
        fold.moveTo(x * 0.35, 1.45);
        fold.quadTo(x * 0.9, 0.9, x, 0.24);
        p->drawPath(fold);
    }
    QPainterPath cord;
    cord.moveTo(-0.84, 0.6);
    cord.quadTo(0, 0.48, 0.84, 0.6);
    p->setPen(stroke(Gold, 0.045));
    p->drawPath(cord);
    p->drawLine(QPointF(0.25, 0.53), QPointF(0.28, 0.36));
    p->setPen(Qt::NoPen);
    p->setBrush(Gold);
    p->drawPolygon(QPolygonF({QPointF(0.25, 0.38), QPointF(0.31, 0.38), QPointF(0.34, 0.26), QPointF(0.22, 0.26)}));
}

void drawHost(QPainter *p) {
    drawTurntable(p, 1.5);
    Figure host;
    host.x = 0;
    host.floor = Deck;
    host.height = 1.84;
    host.gown = false;
    host.skin = QColor("#c68642");
    host.hair = QColor("#3b2417");
    host.outfit = QColor("#17968c");
    host.houseLeft = Waving;
    host.houseRight = HoldingMic;
    host.microphone = true;
    drawFigure(p, host);
}

void drawCar(QPainter *p, double cx, double g, const QColor &paint) {
    auto at = [&](double u, double v) { return QPointF(cx + u, g + v); };
    const double wheelBase = 1.35, tyre = 0.33, arch = 0.42;
    p->setPen(Qt::NoPen);
    p->setBrush(alpha(QColor(Qt::black), 0.4));
    p->drawEllipse(at(0, 0.02), 2.35, 0.09);

    // The wheel wells, dark behind the wheels.
    p->setBrush(QColor("#121014"));
    for (double w : {wheelBase, -wheelBase}) {
        QPainterPath well;
        well.moveTo(at(w + arch, tyre - 0.05));
        for (int k = 0; k <= 14; ++k) {
            const double a = M_PI * k / 14;
            well.lineTo(at(w + arch * std::cos(a), tyre + arch * std::sin(a)));
        }
        well.lineTo(at(w - arch, tyre - 0.05));
        well.closeSubpath();
        p->drawPath(well);
    }

    // The body, a coupe facing house right.
    QPainterPath body;
    body.moveTo(at(-2.2, 0.36));
    body.cubicTo(at(-2.25, 0.45), at(-2.26, 0.62), at(-2.24, 0.72));
    body.cubicTo(at(-2.2, 0.82), at(-2.1, 0.88), at(-1.95, 0.9));
    body.lineTo(at(-1.25, 0.95));
    body.cubicTo(at(-1.0, 1.05), at(-0.85, 1.3), at(-0.6, 1.36));
    body.cubicTo(at(-0.3, 1.42), at(0.1, 1.42), at(0.35, 1.38));
    body.cubicTo(at(0.65, 1.3), at(0.85, 1.08), at(1.05, 0.98));
    body.cubicTo(at(1.4, 0.93), at(1.85, 0.88), at(2.05, 0.82));
    body.cubicTo(at(2.22, 0.76), at(2.26, 0.6), at(2.24, 0.48));
    body.cubicTo(at(2.23, 0.38), at(2.2, 0.32), at(2.15, 0.3));
    for (double w : {wheelBase, -wheelBase}) {
        body.lineTo(at(w + arch, 0.3));
        for (int k = 0; k <= 14; ++k) {
            const double a = M_PI * k / 14;
            body.lineTo(at(w + arch * std::cos(a), tyre + arch * std::sin(a)));
        }
        body.lineTo(at(w - arch, 0.3));
    }
    body.closeSubpath();
    QLinearGradient gloss(0, g + 1.42, 0, g + 0.28);
    gloss.setColorAt(0, shade(paint, 0.3));
    gloss.setColorAt(0.45, paint);
    gloss.setColorAt(0.55, shade(paint, 0.1));
    gloss.setColorAt(1, shade(paint, -0.45));
    p->setBrush(gloss);
    p->drawPath(body);

    // The glass, split by the pillar, with a streak of reflection.
    QPainterPath glass;
    glass.moveTo(at(-1.12, 0.99));
    glass.cubicTo(at(-0.95, 1.08), at(-0.8, 1.27), at(-0.6, 1.3));
    glass.cubicTo(at(-0.3, 1.35), at(0.1, 1.35), at(0.3, 1.32));
    glass.cubicTo(at(0.6, 1.25), at(0.8, 1.07), at(0.95, 1.0));
    glass.closeSubpath();
    QLinearGradient tint(0, g + 1.35, 0, g + 0.99);
    tint.setColorAt(0, QColor("#4b6576"));
    tint.setColorAt(1, QColor("#1a2731"));
    p->setBrush(tint);
    p->drawPath(glass);
    p->save();
    p->setClipPath(glass);
    p->setBrush(alpha(QColor(Qt::white), 0.18));
    p->drawPolygon(QPolygonF({at(-0.5, 0.95), at(-0.2, 0.95), at(0.15, 1.4), at(-0.15, 1.4)}));
    p->restore();
    p->setPen(stroke(shade(paint, -0.1), 0.07));
    p->drawLine(at(-0.13, 1.0), at(-0.1, 1.35));

    // Its lines: the shoulder catching the light, the doors and handles.
    p->setPen(stroke(alpha(QColor(Qt::white), 0.35), 0.03));
    QPainterPath shoulder;
    shoulder.moveTo(at(-2.0, 0.86));
    shoulder.cubicTo(at(-1.0, 0.92), at(1.0, 0.9), at(2.0, 0.8));
    p->drawPath(shoulder);
    p->setPen(stroke(alpha(QColor(Qt::black), 0.35), 0.014));
    p->drawLine(at(0.92, 0.97), at(0.9, 0.31));
    p->drawLine(at(-0.13, 0.98), at(-0.13, 0.28));
    p->drawLine(at(-1.05, 0.94), at(-0.93, 0.76));
    p->setPen(Qt::NoPen);
    p->setBrush(shade(paint, -0.5));
    p->drawRoundedRect(QRectF(at(0.52, 0.85), at(0.7, 0.885)), 0.015, 0.015);
    p->drawRoundedRect(QRectF(at(-0.6, 0.85), at(-0.42, 0.885)), 0.015, 0.015);
    p->drawPolygon(QPolygonF({at(0.86, 0.98), at(1.02, 1.05), at(1.04, 0.97)}));

    // Lamps and grille.
    p->setBrush(QColor("#fff8d8"));
    p->drawEllipse(at(2.12, 0.72), 0.1, 0.05);
    p->setBrush(QColor("#a5101e"));
    p->drawRoundedRect(QRectF(at(-2.25, 0.64), at(-2.1, 0.78)), 0.03, 0.03);
    p->setBrush(QColor("#1b1b1f"));
    p->drawRoundedRect(QRectF(at(2.16, 0.42), at(2.25, 0.58)), 0.02, 0.02);

    // The wheels.
    for (double w : {wheelBase, -wheelBase}) {
        const QPointF hub = at(w, tyre);
        p->setBrush(QColor("#141416"));
        p->drawEllipse(hub, tyre, tyre);
        QRadialGradient rim(hub + QPointF(-0.06, 0.06), 0.24);
        rim.setColorAt(0, QColor("#f3f4f7"));
        rim.setColorAt(1, QColor("#7d828c"));
        p->setBrush(rim);
        p->drawEllipse(hub, 0.21, 0.21);
        p->setPen(stroke(QColor("#5d626b"), 0.035));
        for (int k = 0; k < 5; ++k) {
            const double a = 0.3 + 2 * M_PI * k / 5;
            p->drawLine(hub, hub + QPointF(std::cos(a), std::sin(a)) * 0.19);
        }
        p->setPen(Qt::NoPen);
        p->setBrush(QColor("#c9ccd3"));
        p->drawEllipse(hub, 0.05, 0.05);
    }

    // A big gold bow on the roof.
    const QPointF knot = at(-0.12, 1.47);
    QLinearGradient ribbon(0, g + 1.75, 0, g + 1.2);
    ribbon.setColorAt(0, shade(Gold, 0.35));
    ribbon.setColorAt(1, shade(Gold, -0.3));
    p->setBrush(ribbon);
    p->drawPolygon(QPolygonF({knot, knot + QPointF(-0.32, -0.3), knot + QPointF(-0.2, -0.33), knot + QPointF(-0.04, -0.05)}));
    p->drawPolygon(QPolygonF({knot, knot + QPointF(0.3, -0.31), knot + QPointF(0.18, -0.34), knot + QPointF(0.04, -0.05)}));
    for (double side : {-1.0, 1.0}) {
        turned(p, knot + QPointF(side * 0.22, 0.08), side * 22, [&] {
            p->setBrush(ribbon);
            p->drawEllipse(QPointF(0, 0), 0.25, 0.12);
            p->setBrush(shade(Gold, -0.45));
            p->drawEllipse(QPointF(side * 0.06, 0), 0.12, 0.045);
        });
    }
    p->setBrush(shade(Gold, -0.1));
    p->drawEllipse(knot, 0.07, 0.07);
}

void drawCarScene(QPainter *p) {
    drawTurntable(p, 2.75);
    drawCar(p, 0, Deck, QColor("#d32638"));
    Figure model;
    model.x = 3.1;
    model.floor = 0.12;
    model.skin = QColor("#8d5524");
    model.hair = QColor("#1a1110");
    model.outfit = QColor("#e0a526");
    model.houseLeft = Presenting;
    model.houseRight = OnHip;
    model.seed = 11;
    drawFigure(p, model);
}

void drawDinette(QPainter *p) {
    const double tx = 0.5;
    drawRug(p, tx, 2.0, QColor("#2f6f6a"));

    // A pendant lamp over the table.
    p->setPen(stroke(QColor("#222226"), 0.015));
    p->drawLine(QPointF(tx, 4.0), QPointF(tx, 2.25));
    p->setPen(Qt::NoPen);
    QRadialGradient glow(QPointF(tx, 1.95), 0.6);
    glow.setColorAt(0, alpha(Lamp, 0.7));
    glow.setColorAt(1, alpha(Lamp, 0));
    p->setBrush(glow);
    p->drawEllipse(QPointF(tx, 1.95), 0.6, 0.6);
    QLinearGradient brass(tx - 0.3, 0, tx + 0.3, 0);
    brass.setColorAt(0, shade(Gold, -0.4));
    brass.setColorAt(0.4, shade(Gold, 0.3));
    brass.setColorAt(1, shade(Gold, -0.45));
    p->setBrush(brass);
    p->drawPolygon(QPolygonF({QPointF(tx - 0.1, 2.25), QPointF(tx + 0.1, 2.25), QPointF(tx + 0.3, 2.0), QPointF(tx - 0.3, 2.0)}));

    // The two chairs across the table, their backs showing above it.
    for (double side : {-1.0, 1.0}) {
        const double cx = tx + side * 0.4;
        p->setPen(stroke(Wood, 0.04));
        p->drawLine(QPointF(cx - 0.2, 0.7), QPointF(cx - 0.2, 1.12));
        p->drawLine(QPointF(cx + 0.2, 0.7), QPointF(cx + 0.2, 1.12));
        for (double s : {-0.08, 0.0, 0.08})
            p->drawLine(QPointF(cx + s, 0.9), QPointF(cx + s, 1.1));
        p->setPen(Qt::NoPen);
        p->setBrush(Wood);
        p->drawRoundedRect(QRectF(cx - 0.23, 1.08, 0.46, 0.08), 0.03, 0.03);
        p->drawRect(QRectF(cx - 0.2, 0.88, 0.4, 0.035));
    }

    // The table: its far legs, the top, the apron and the near legs.
    p->setBrush(shade(Wood, -0.25));
    for (double side : {-1.0, 1.0})
        p->drawRect(QRectF(tx + side * 0.62 - 0.03, 0.24, 0.06, 0.48));
    p->setBrush(QColor("#c8925a"));
    p->drawPolygon(QPolygonF({QPointF(tx - 0.78, 0.76), QPointF(tx + 0.78, 0.76), QPointF(tx + 0.7, 0.84), QPointF(tx - 0.7, 0.84)}));
    p->setBrush(QColor("#8b5a2b"));
    p->drawRect(QRectF(tx - 0.78, 0.7, 1.56, 0.06));
    p->setBrush(Wood);
    for (double side : {-1.0, 1.0})
        p->drawPolygon(QPolygonF({QPointF(tx + side * 0.72 - 0.04, 0.7), QPointF(tx + side * 0.72 + 0.04, 0.7),
                                  QPointF(tx + side * 0.72 + 0.025, 0.16), QPointF(tx + side * 0.72 - 0.025, 0.16)}));

    // Set for two: plates, glasses, and flowers in a vase.
    for (double side : {-1.0, 1.0}) {
        p->setBrush(QColor("#fbfbf7"));
        p->drawEllipse(QPointF(tx + side * 0.42, 0.8), 0.13, 0.025);
        p->setBrush(QColor("#d7d4ca"));
        p->drawEllipse(QPointF(tx + side * 0.42, 0.8), 0.07, 0.012);
        p->setBrush(alpha(QColor("#cfe8f5"), 0.75));
        p->drawRect(QRectF(tx + side * 0.22 - 0.025, 0.8, 0.05, 0.11));
    }
    p->setPen(stroke(QColor("#3c7a3a"), 0.012));
    const std::array<QPointF, 5> blooms{QPointF(tx - 0.09, 1.04), QPointF(tx, 1.1), QPointF(tx + 0.08, 1.05),
                                        QPointF(tx - 0.035, 0.99), QPointF(tx + 0.04, 0.98)};
    for (const QPointF &b : blooms)
        p->drawLine(QPointF(tx, 0.9), b);
    p->setPen(Qt::NoPen);
    const std::array<QColor, 5> petals{QColor("#ff6fa8"), QColor("#ffc928"), QColor("#ffffff"), QColor("#e8384f"), QColor("#b77dff")};
    for (std::size_t k = 0; k < blooms.size(); ++k) {
        p->setBrush(petals[k]);
        p->drawEllipse(blooms[k], 0.04, 0.04);
    }
    p->setBrush(QColor("#2c6fb7"));
    p->drawEllipse(QPointF(tx, 0.87), 0.055, 0.075);

    // A chair at each end, side on, facing the table.
    for (double side : {-1.0, 1.0}) {
        auto at = [&](double u, double v) { return QPointF(tx + side * u, v); };
        p->setPen(stroke(Wood, 0.045));
        p->drawLine(at(1.25, 0.16), at(1.27, 1.06));
        p->drawLine(at(0.88, 0.16), at(0.88, 0.44));
        p->setPen(Qt::NoPen);
        p->setBrush(Wood);
        p->drawRect(QRectF(at(1.27, 0.42), at(0.86, 0.45)).normalized());
        p->setBrush(QColor("#b23a48"));
        p->drawRoundedRect(QRectF(at(1.27, 0.45), at(0.86, 0.51)).normalized(), 0.025, 0.025);
        p->drawRoundedRect(QRectF(at(1.31, 0.62), at(1.21, 1.02)).normalized(), 0.035, 0.035);
    }

    Figure model;
    model.x = -2.15;
    model.floor = 0.12;
    model.skin = QColor("#f1c9a5");
    model.hair = QColor("#e6c35c");
    model.outfit = QColor("#c0213a");
    model.houseLeft = OnHip;
    model.houseRight = Presenting;
    model.seed = 23;
    drawFigure(p, model);
}

void drawLounge(QPainter *p) {
    const double sx = -0.5;

    // A papered wall behind, with a painting on it.
    const QRectF wall(sx - 2.6, 0.2, 4.9, 2.7);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor("#efe3cf"));
    p->drawRect(wall);
    p->setBrush(QColor("#e4d3b8"));
    for (double x = wall.left() + 0.08; x < wall.right(); x += 0.32)
        p->drawRect(QRectF(x, wall.top(), 0.14, wall.height()));
    p->setBrush(QColor("#cdb894"));
    p->drawRect(QRectF(wall.left(), wall.top(), wall.width(), 0.12));
    p->drawRect(QRectF(wall.left(), wall.bottom() - 0.08, wall.width(), 0.08));
    const QRectF art(sx - 0.6, 1.55, 1.2, 0.7);
    p->setBrush(Gold);
    p->drawRect(art.adjusted(-0.06, -0.06, 0.06, 0.06));
    QLinearGradient dusk(0, art.bottom(), 0, art.top());
    dusk.setColorAt(0, QColor("#f7a35c"));
    dusk.setColorAt(1, QColor("#7b4dff"));
    p->setBrush(dusk);
    p->drawRect(art);
    QPainterPath hills;
    hills.moveTo(art.left(), art.top());
    hills.cubicTo(art.left() + 0.3, art.top() + 0.35, art.left() + 0.6, art.top() + 0.1, art.center().x(), art.top() + 0.25);
    hills.cubicTo(art.center().x() + 0.3, art.top() + 0.4, art.right() - 0.2, art.top() + 0.15, art.right(), art.top() + 0.2);
    hills.lineTo(art.right(), art.top());
    hills.closeSubpath();
    p->setBrush(QColor("#3b2a5c"));
    p->drawPath(hills);

    drawRug(p, sx, 2.3, QColor("#8c3d5a"));

    // A plant in a pot.
    const double px = sx - 2.15;
    for (int k = 0; k < 9; ++k) {
        const double theta = (40 + 100.0 * k / 8) * M_PI / 180;
        const QPointF centre = QPointF(px, 0.55) + QPointF(std::cos(theta), std::sin(theta)) * 0.3;
        turned(p, centre, theta * 180 / M_PI - 90, [&] {
            p->setBrush(k % 2 ? QColor("#2f8a4a") : QColor("#3fa860"));
            p->drawEllipse(QPointF(0, 0), 0.07, 0.3);
        });
    }
    p->setBrush(QColor("#c0623b"));
    p->drawPolygon(QPolygonF({QPointF(px - 0.15, 0.17), QPointF(px + 0.15, 0.17), QPointF(px + 0.2, 0.55), QPointF(px - 0.2, 0.55)}));

    // The sofa: its back, back cushions, arms, seat and two pillows.
    const QColor velvet("#2f5d8a");
    p->setBrush(shade(QColor("#4a3020"), 0));
    for (double side : {-1.0, 1.0})
        p->drawRect(QRectF(sx + side * 1.12 - 0.04, 0.16, 0.08, 0.14));
    p->setBrush(shade(velvet, -0.18));
    p->drawRoundedRect(QRectF(sx - 1.15, 0.5, 2.3, 0.52), 0.12, 0.12);
    p->setBrush(shade(velvet, 0.08));
    for (int k = -1; k <= 1; ++k)
        p->drawRoundedRect(QRectF(sx + k * 0.74 - 0.36, 0.6, 0.72, 0.38), 0.08, 0.08);
    p->setBrush(shade(velvet, -0.1));
    p->drawRoundedRect(QRectF(sx - 1.2, 0.28, 2.4, 0.24), 0.06, 0.06);
    p->setBrush(shade(velvet, 0.04));
    for (int k = -1; k <= 1; ++k)
        p->drawRoundedRect(QRectF(sx + k * 0.74 - 0.36, 0.48, 0.72, 0.14), 0.05, 0.05);
    p->setBrush(shade(velvet, -0.04));
    for (double side : {-1.0, 1.0})
        p->drawRoundedRect(QRectF(sx + side * 1.175 - 0.13, 0.28, 0.26, 0.5), 0.1, 0.1);
    turned(p, QPointF(sx - 0.72, 0.76), 12, [&] {
        p->setBrush(Gold);
        p->drawRoundedRect(QRectF(-0.16, -0.16, 0.32, 0.32), 0.07, 0.07);
    });
    turned(p, QPointF(sx + 0.74, 0.75), -12, [&] {
        p->setBrush(QColor("#19a89c"));
        p->drawRoundedRect(QRectF(-0.16, -0.16, 0.32, 0.32), 0.07, 0.07);
    });

    // A coffee table before it, with books and a bowl of fruit.
    p->setBrush(QColor("#3e271b"));
    for (double side : {-1.0, 1.0})
        p->drawRect(QRectF(sx + side * 0.55 - 0.025, 0.1, 0.05, 0.31));
    p->setBrush(QColor("#5b3a29"));
    p->drawRect(QRectF(sx - 0.62, 0.38, 1.24, 0.05));
    p->setBrush(QColor("#7a5038"));
    p->drawRect(QRectF(sx - 0.6, 0.43, 1.2, 0.03));
    p->setBrush(QColor("#d94f3d"));
    p->drawRect(QRectF(sx - 0.45, 0.46, 0.32, 0.05));
    p->setBrush(QColor("#2a6fb0"));
    p->drawRect(QRectF(sx - 0.42, 0.51, 0.26, 0.045));
    for (const auto &[dx, c] : {std::pair{0.22, QColor("#ffb52e")}, {0.3, QColor("#e8384f")}, {0.38, QColor("#7cc242")}}) {
        p->setBrush(c);
        p->drawEllipse(QPointF(sx + dx, 0.55), 0.05, 0.05);
    }
    QPainterPath bowl;
    bowl.moveTo(sx + 0.14, 0.54);
    bowl.quadTo(sx + 0.3, 0.42, sx + 0.46, 0.54);
    bowl.closeSubpath();
    p->setBrush(QColor("#e9e4da"));
    p->drawPath(bowl);

    // A floor lamp, lit.
    const double lx = sx + 1.75;
    QRadialGradient glow(QPointF(lx, 1.62), 0.75);
    glow.setColorAt(0, alpha(Lamp, 0.55));
    glow.setColorAt(1, alpha(Lamp, 0));
    p->setBrush(glow);
    p->drawEllipse(QPointF(lx, 1.62), 0.75, 0.75);
    p->setBrush(shade(Gold, -0.35));
    p->drawEllipse(QPointF(lx, 0.17), 0.17, 0.04);
    p->setPen(stroke(shade(Gold, -0.35), 0.03));
    p->drawLine(QPointF(lx, 0.17), QPointF(lx, 1.55));
    p->setPen(Qt::NoPen);
    QLinearGradient shadeCloth(lx - 0.24, 0, lx + 0.24, 0);
    shadeCloth.setColorAt(0, QColor("#d9c89f"));
    shadeCloth.setColorAt(0.5, QColor("#fbf2d8"));
    shadeCloth.setColorAt(1, QColor("#cbb98e"));
    p->setBrush(shadeCloth);
    p->drawPolygon(QPolygonF({QPointF(lx - 0.14, 1.82), QPointF(lx + 0.14, 1.82), QPointF(lx + 0.24, 1.5), QPointF(lx - 0.24, 1.5)}));

    Figure model;
    model.x = 2.6;
    model.floor = 0.12;
    model.skin = QColor("#e0ac69");
    model.hair = QColor("#8a3b12");
    model.outfit = QColor("#1f8a5b");
    model.houseLeft = Presenting;
    model.houseRight = OnHip;
    model.seed = 37;
    drawFigure(p, model);
}

// A palm, from where it stands to its crown.
void drawPalm(QPainter *p, QPointF base, QPointF crown) {
    QPainterPath trunk;
    trunk.moveTo(base);
    trunk.cubicTo(base + QPointF(0, 1.0), crown + QPointF((base.x() - crown.x()) * 0.6, -0.8), crown);
    p->setBrush(Qt::NoBrush);
    p->setPen(stroke(QColor("#6e4a2c"), 0.17));
    p->drawPath(trunk);
    p->setPen(stroke(QColor("#946640"), 0.09));
    p->drawPath(trunk);
    p->setPen(stroke(alpha(QColor("#3e2716"), 0.6), 0.02));
    for (double t = 0.06; t < 0.96; t += 0.07) {
        const QPointF at = trunk.pointAtPercent(t);
        p->drawLine(at + QPointF(-0.075, 0.02), at + QPointF(0.075, -0.02));
    }
    p->setPen(Qt::NoPen);
    for (int k = 0; k < 8; ++k) {
        const double a = (-20 + 220.0 * k / 7) * M_PI / 180;
        const QPointF dir(std::cos(a), std::sin(a));
        const QPointF normal(-dir.y(), dir.x());
        const double length = 1.05 + 0.15 * (k % 2);
        const QPointF tip = crown + dir * length + QPointF(0, -0.4);
        const QPointF mid = crown + dir * (length * 0.55) + QPointF(0, 0.22);
        QPainterPath leaf;
        leaf.moveTo(crown);
        leaf.quadTo(mid + normal * 0.14, tip);
        leaf.quadTo(mid - normal * 0.14, crown);
        p->setBrush(k % 2 ? QColor("#2e8b57") : QColor("#3aa86b"));
        p->drawPath(leaf);
    }
    p->setBrush(QColor("#5a3a1e"));
    for (const QPointF &d : {QPointF(-0.07, -0.08), QPointF(0.06, -0.1), QPointF(0, -0.16)})
        p->drawEllipse(crown + d, 0.07, 0.07);
}

// A suitcase standing on its end, with straps and travel stickers.
void drawCase(QPainter *p, double x, double w, double h, const QColor &c, std::uint32_t seed) {
    const double y = 0.22;
    p->setBrush(Qt::NoBrush);
    p->setPen(stroke(shade(c, -0.5), 0.035));
    p->drawRoundedRect(QRectF(x - 0.09, y + h - 0.01, 0.18, 0.09), 0.03, 0.03);
    p->setPen(Qt::NoPen);
    p->setBrush(QColor("#222226"));
    p->drawEllipse(QPointF(x - w / 2 + 0.07, y - 0.01), 0.03, 0.03);
    p->drawEllipse(QPointF(x + w / 2 - 0.07, y - 0.01), 0.03, 0.03);
    QLinearGradient side(x - w / 2, 0, x + w / 2, 0);
    side.setColorAt(0, shade(c, 0.2));
    side.setColorAt(1, shade(c, -0.3));
    p->setBrush(side);
    p->drawRoundedRect(QRectF(x - w / 2, y, w, h), 0.05, 0.05);
    p->setBrush(shade(c, -0.35));
    for (double s : {-0.28, 0.28})
        p->drawRect(QRectF(x + s * w - 0.02, y, 0.04, h));
    Scatter r{seed};
    const std::array<QColor, 4> stickers{QColor("#ffffff"), QColor("#ffc928"), QColor("#ff4fa3"), QColor("#7b4dff")};
    for (int k = 0; k < 3; ++k) {
        p->setBrush(stickers[std::size_t(k + int(seed)) % stickers.size()]);
        const double radius = 0.045 + 0.03 * r.next();
        p->drawEllipse(QPointF(x + (r.next() - 0.5) * (w - 0.2), y + 0.12 + r.next() * (h - 0.25)), radius, radius);
    }
}

void drawTrip(QPainter *p, double halfWidth, double height) {
    // A painted backdrop: a tropical sunset over the sea.
    const QRectF flat(-halfWidth + 0.2, 0.2, 2 * halfWidth - 0.4, height - 0.45);
    p->setPen(Qt::NoPen);
    QLinearGradient sky(0, flat.bottom(), 0, 1.3);
    sky.setColorAt(0, QColor("#ff8a5c"));
    sky.setColorAt(0.55, QColor("#ffc47e"));
    sky.setColorAt(1, QColor("#ffe7b3"));
    p->setBrush(sky);
    p->drawRect(flat);
    QRadialGradient sunGlow(QPointF(1.3, 1.75), 1.1);
    sunGlow.setColorAt(0, alpha(QColor("#fff6c0"), 0.9));
    sunGlow.setColorAt(1, alpha(QColor("#fff6c0"), 0));
    p->setBrush(sunGlow);
    p->drawEllipse(QPointF(1.3, 1.75), 1.1, 1.1);
    p->setBrush(QColor("#fff3b0"));
    p->drawEllipse(QPointF(1.3, 1.75), 0.42, 0.42);
    QPainterPath island;
    island.moveTo(-3.1, 1.33);
    island.cubicTo(-2.8, 1.62, -1.9, 1.64, -1.4, 1.33);
    island.closeSubpath();
    p->setBrush(QColor("#2f6b5e"));
    p->drawPath(island);
    QLinearGradient sea(0, 1.35, 0, 0.95);
    sea.setColorAt(0, QColor("#2aa3c7"));
    sea.setColorAt(1, QColor("#1b7fa3"));
    p->setBrush(sea);
    p->drawRect(QRectF(flat.left(), 0.95, flat.width(), 0.4));
    p->setBrush(alpha(QColor("#fff3b0"), 0.7));
    for (int k = 0; k < 6; ++k) {
        const double w = 0.5 - 0.06 * k;
        p->drawRect(QRectF(1.3 - w / 2, 1.3 - 0.065 * k, w, 0.018));
    }
    // A sail on the horizon, and gulls.
    p->setBrush(QColor("#3b2a2a"));
    p->drawPolygon(QPolygonF({QPointF(-0.45, 1.2), QPointF(0.0, 1.2), QPointF(-0.06, 1.14), QPointF(-0.4, 1.14)}));
    p->setBrush(QColor("#fffaf0"));
    p->drawPolygon(QPolygonF({QPointF(-0.24, 1.22), QPointF(-0.24, 1.62), QPointF(-0.02, 1.24)}));
    p->setBrush(Qt::NoBrush);
    p->setPen(stroke(QColor("#5a3d3d"), 0.025));
    for (const QPointF &g : {QPointF(-0.9, 2.75), QPointF(-0.45, 2.95), QPointF(-0.6, 2.55)}) {
        QPainterPath gull;
        gull.moveTo(g + QPointF(-0.12, 0.04));
        gull.quadTo(g + QPointF(-0.06, 0.08), g);
        gull.quadTo(g + QPointF(0.06, 0.08), g + QPointF(0.12, 0.04));
        p->drawPath(gull);
    }
    p->setPen(Qt::NoPen);
    QLinearGradient sand(0, 0.98, 0, 0.2);
    sand.setColorAt(0, QColor("#f6d89a"));
    sand.setColorAt(1, QColor("#e2b56c"));
    p->setBrush(sand);
    QPainterPath beach;
    beach.moveTo(flat.left(), 0.2);
    beach.lineTo(flat.left(), 0.92);
    for (double x = flat.left(); x < flat.right(); x += 0.8)
        beach.quadTo(x + 0.4, 1.02, std::min(flat.right(), x + 0.8), 0.95);
    beach.lineTo(flat.right(), 0.2);
    beach.closeSubpath();
    p->drawPath(beach);
    p->setBrush(Qt::NoBrush);
    p->setPen(stroke(alpha(QColor(Qt::white), 0.8), 0.03));
    QPainterPath foam;
    foam.moveTo(flat.left(), 0.94);
    for (double x = flat.left(); x < flat.right(); x += 0.8)
        foam.quadTo(x + 0.4, 1.04, std::min(flat.right(), x + 0.8), 0.97);
    p->drawPath(foam);
    p->setPen(Qt::NoPen);

    drawPalm(p, QPointF(-3.15, 0.35), QPointF(-2.55, 3.05));
    drawPalm(p, QPointF(3.2, 0.35), QPointF(2.65, 2.75));

    // Luggage packed and waiting, and a beach ball.
    drawCase(p, 1.0, 0.55, 0.78, QColor("#19a89c"), 3);
    drawCase(p, 1.55, 0.45, 0.58, QColor("#e0a526"), 5);
    drawCase(p, 1.98, 0.36, 0.42, QColor("#e0457b"), 8);
    const QPointF ball(0.2, 0.36);
    const std::array<QColor, 6> stripes{QColor("#e8384f"), QColor("#ffffff"), QColor("#2a6fb0"),
                                        QColor("#ffffff"), QColor("#ffc928"), QColor("#ffffff")};
    for (std::size_t k = 0; k < stripes.size(); ++k) {
        p->setBrush(stripes[k]);
        p->drawPie(QRectF(ball.x() - 0.15, ball.y() - 0.15, 0.3, 0.3), int(k * 60 * 16), 60 * 16);
    }
    p->setBrush(alpha(QColor(Qt::white), 0.35));
    p->drawEllipse(ball + QPointF(-0.05, 0.06), 0.04, 0.03);

    Figure model;
    model.x = -1.45;
    model.floor = 0.12;
    model.skin = QColor("#c68642");
    model.hair = QColor("#2b1b12");
    model.outfit = QColor("#e8559a");
    model.houseLeft = Waving;
    model.houseRight = OnHip;
    model.seed = 41;
    drawFigure(p, model);
}

} // namespace

namespace Prizes {

bool spotlit(const QString &key) { return key != "trip"; }

QStringList keys() { return {"mystery", "host", "car", "dinette", "lounge", "trip", "empty"}; }

void paint(QPainter *p, const QString &key, double halfWidth, double height) {
    p->save();
    if (key == "mystery")
        drawMystery(p);
    else if (key == "host")
        drawHost(p);
    else if (key == "car")
        drawCarScene(p);
    else if (key == "dinette")
        drawDinette(p);
    else if (key == "lounge")
        drawLounge(p);
    else if (key == "trip")
        drawTrip(p, halfWidth, height);
    else if (key == "empty")
        drawTurntable(p, 1.9);
    p->restore();
}

} // namespace Prizes
