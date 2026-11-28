#include "spacebackdrop.h"

#include <QPainter>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <algorithm>

#include "core/constants.h"

namespace {
constexpr int LAYER_WIDTH = config::WINDOW_WIDTH + 2 * static_cast<int>(SpaceBackdrop::MARGIN);
constexpr int LAYER_HEIGHT = config::WINDOW_HEIGHT + 2 * static_cast<int>(SpaceBackdrop::MARGIN);

// Semilla fija: el cielo es el mismo en cada partida
constexpr quint32 FAR_SEED = 27;
constexpr quint32 NEAR_SEED = 2026;

void paintStars(QPainter &painter, QRandomGenerator &rng, int count,
                double minRadius, double maxRadius, int minAlpha, int maxAlpha)
{
    painter.setPen(Qt::NoPen);
    for (int i = 0; i < count; ++i) {
        const double x = rng.bounded(LAYER_WIDTH);
        const double y = rng.bounded(LAYER_HEIGHT);
        const double r = minRadius + (maxRadius - minRadius) * rng.generateDouble();
        const int alpha = minAlpha + rng.bounded(maxAlpha - minAlpha + 1);
        // Leve tinte azul o cálido: temperatura de color de estrellas reales
        const int tint = rng.bounded(3);
        const QColor color = tint == 0 ? QColor(200, 215, 255, alpha)
                           : tint == 1 ? QColor(255, 235, 210, alpha)
                                       : QColor(255, 255, 255, alpha);
        painter.setBrush(color);
        painter.drawEllipse(QPointF(x, y), r, r);
    }
}

void paintNebula(QPainter &painter, QPointF center, double radius, QColor color)
{
    QRadialGradient glow(center, radius);
    glow.setColorAt(0.0, color);
    color.setAlpha(0);
    glow.setColorAt(1.0, color);
    painter.setPen(Qt::NoPen);
    painter.setBrush(glow);
    painter.drawEllipse(center, radius, radius);
}
}


SpaceBackdrop::SpaceBackdrop(QGraphicsScene &scene)
{
    farLayer = scene.addPixmap(paintFarLayer());
    nearLayer = scene.addPixmap(paintNearLayer());
    farLayer->setZValue(-20);
    nearLayer->setZValue(-19);
    follow(Vector2D(), 0.0);
}


// Desplazamiento opuesto a la nave, proporcional a la cercanía de la capa:
// lo cercano se mueve más que lo lejano. Así percibe el ojo la profundidad.
void SpaceBackdrop::follow(const Vector2D &offset, double dt)
{
    const double blend = std::min(1.0, SMOOTHING * dt);
    camera = camera + (offset - camera) * (dt > 0.0 ? blend : 1.0);

    farLayer->setPos(-MARGIN - camera.x * FAR_FACTOR, -MARGIN - camera.y * FAR_FACTOR);
    nearLayer->setPos(-MARGIN - camera.x * NEAR_FACTOR, -MARGIN - camera.y * NEAR_FACTOR);
}


// Capa lejana, opaca: fondo negro, nebulosas tenues y estrellas pequeñas
QPixmap SpaceBackdrop::paintFarLayer()
{
    QPixmap pixmap(LAYER_WIDTH, LAYER_HEIGHT);
    pixmap.fill(Qt::black);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    paintNebula(painter, QPointF(260, 180), 320, QColor(90, 50, 150, 40));
    paintNebula(painter, QPointF(1120, 640), 360, QColor(30, 80, 140, 45));

    QRandomGenerator rng(FAR_SEED);
    paintStars(painter, rng, 260, 0.4, 1.0, 60, 160);
    return pixmap;
}


// Capa cercana, transparente: la Luna y estrellas más brillantes
QPixmap SpaceBackdrop::paintNearLayer()
{
    QPixmap pixmap(LAYER_WIDTH, LAYER_HEIGHT);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);

    QRandomGenerator rng(NEAR_SEED);
    paintStars(painter, rng, 70, 0.9, 1.7, 150, 255);

    // Luna, iluminada desde arriba a la izquierda (misma luz que la Tierra)
    const QPointF moon(1150 + MARGIN, 590 + MARGIN);
    const double moonRadius = 34.0;
    QRadialGradient light(moon + QPointF(-12, -12), moonRadius * 1.5);
    light.setColorAt(0.0, QColor(225, 225, 218));
    light.setColorAt(0.6, QColor(150, 150, 150));
    light.setColorAt(1.0, QColor(45, 45, 52));
    painter.setPen(Qt::NoPen);
    painter.setBrush(light);
    painter.drawEllipse(moon, moonRadius, moonRadius);

    // Cráteres: más oscuros que la superficie
    painter.setBrush(QColor(90, 90, 95, 110));
    painter.drawEllipse(moon + QPointF(-10, 6), 7, 6);
    painter.drawEllipse(moon + QPointF(9, -9), 5, 5);
    painter.drawEllipse(moon + QPointF(12, 12), 4, 3.5);
    return pixmap;
}
