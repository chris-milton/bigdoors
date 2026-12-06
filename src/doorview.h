#pragma once

#include <QColor>
#include <QImage>
#include <QPointer>
#include <QQuickPaintedItem>
#include <QVariantMap>

class Backend;
class QPainter;

// The doors drawn from their state: from the house, as the audience sees
// them (the panels, their picture, the proscenium that hides the stack in
// the wings, and the hauling line), or from above, as a plan of the tracks,
// the panels on them and the rope loop. Repainted each time the doors step.
class DoorView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(Backend *source READ backend WRITE setBackend NOTIFY changed)
    Q_PROPERTY(bool plan READ plan WRITE setPlan NOTIFY changed)
    Q_PROPERTY(QColor accent MEMBER m_accent NOTIFY changed)
    Q_PROPERTY(QColor foreground MEMBER m_foreground NOTIFY changed)
    Q_PROPERTY(QColor background MEMBER m_background NOTIFY changed)
    Q_PROPERTY(QVariantMap colors MEMBER m_colors NOTIFY changed)

public:
    explicit DoorView(QQuickItem *parent = nullptr);

    Backend *backend() const { return m_backend; }
    void setBackend(Backend *backend);
    bool plan() const { return m_plan; }
    void setPlan(bool plan);

    void paint(QPainter *painter) override;

signals:
    void changed();

private:
    QColor color(const char *name, const QColor &fallback) const;
    void paintFront(QPainter *p);
    void paintPlan(QPainter *p);
    // The picture on the shut doors, in metres, centred on the centre line
    // with the floor at y = 0 and y upward.
    void paintArt(QPainter *p) const;

    QPointer<Backend> m_backend;
    bool m_plan = false;
    QColor m_accent = QColor("#FFD60A");
    QColor m_foreground = QColor("#e6e6e6");
    QColor m_background = QColor("#1e1e1e");
    QVariantMap m_colors;
    // The proscenium's glitter, made once.
    mutable QImage m_glitter;
};
