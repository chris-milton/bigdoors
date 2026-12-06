#pragma once

#include <QColor>
#include <QElapsedTimer>
#include <QImage>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QTransform>
#include <QVariantMap>
#include <vector>

class Backend;
class QPainter;
class QWindow;

// The doors drawn from their state: from the house, as the audience sees
// them (the panels, their picture, the show portal that hides the stack in
// the wings, and the hauling line), or from above, as a plan of the tracks,
// the panels on them and the rope loop. Repainted each time the doors step,
// and, from the house, each time the portal's lamps step along.
//
// From the house, everything that doesn't move is drawn once, into images
// kept until the view's size or colours change: the stage behind the doors,
// the doors' picture, and the curtains, portal and floor in front of them.
// A frame only places the panels' slices of the picture between the two and
// adds what moves: the shadows, the flashes, the lamps and the rope.
class DoorView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *source READ backend WRITE setBackend NOTIFY changed)
    Q_PROPERTY(bool plan READ plan WRITE setPlan NOTIFY changed)
    Q_PROPERTY(QColor accent MEMBER m_accent NOTIFY changed)
    Q_PROPERTY(QColor foreground MEMBER m_foreground NOTIFY changed)
    Q_PROPERTY(QColor background MEMBER m_background NOTIFY changed)
    Q_PROPERTY(QVariantMap colors MEMBER m_colors NOTIFY changed)
    // Whether the portal's lamps are chasing: while the view is shown in a
    // window that isn't minimised.
    Q_PROPERTY(bool chasing READ chasing NOTIFY chasingChanged)

public:
    explicit DoorView(QQuickItem *parent = nullptr);

    Backend *backend() const { return m_backend; }
    void setBackend(Backend *backend);
    bool plan() const { return m_plan; }
    void setPlan(bool plan);
    bool chasing() const { return m_chase.isActive(); }

    void paint(QPainter *painter) override;

signals:
    void changed();
    void chasingChanged();

protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void itemChange(ItemChange change, const ItemChangeData &value) override;

private:
    QColor color(const char *name, const QColor &fallback) const;
    void paintFront(QPainter *p);
    void paintPlan(QPainter *p);
    // In metres, centred on the centre line with the floor at y = 0 and y
    // upward: the picture on the shut doors, the stage behind them, and
    // what stands in front of them.
    void paintArt(QPainter *p) const;
    void paintBackdrop(QPainter *p) const;
    void paintSurround(QPainter *p);
    // How many pixels a metre is, and metres to the item's pixels.
    double scale() const;
    QTransform world() const;
    void rebuild(double ratio);
    void updateChase();

    QPointer<Backend> m_backend;
    bool m_plan = false;
    QColor m_accent = QColor("#FFD60A");
    QColor m_foreground = QColor("#e6e6e6");
    QColor m_background = QColor("#1e1e1e");
    QVariantMap m_colors;

    // What is drawn once, and for what size.
    bool m_stale = true;
    QSizeF m_builtSize;
    double m_builtRatio = 0;
    QImage m_back;
    QImage m_art;
    QImage m_front;
    // A lit lamp with its glow, and a glint of the glitter.
    QImage m_lampOn;
    QImage m_glint;
    QImage m_glitter;
    std::vector<QPointF> m_lamps;
    struct Twinkle {
        QPointF at;
        double phase;
        double rate;
    };
    std::vector<Twinkle> m_twinkles;

    // The lamps chase on the clock, not with the doors.
    QTimer m_chase;
    QElapsedTimer m_clock;
    QPointer<QWindow> m_window;
};
