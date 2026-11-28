#ifndef SPACEBACKDROP_H
#define SPACEBACKDROP_H

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>
#include <QPixmap>

#include "core/vector2d.h"

// Fondo 2.5D por parallax: dos capas a distinta profundidad que se desplazan
// en contra de la nave, cada una a su ritmo. El plano de juego no se mueve:
// la física y las colisiones no se enteran.
//
// Costo: cada capa se pinta una sola vez en un QPixmap al arrancar.
// Por frame: 2 setPos y un suavizado exponencial. Cero redibujo de estrellas.
class SpaceBackdrop {

public:
    static constexpr double FAR_FACTOR = 0.03;   // estrellas lejanas: casi fijas
    static constexpr double NEAR_FACTOR = 0.09;  // Luna y estrellas cercanas
    static constexpr double MARGIN = 40.0;       // px extra por lado: el borde nunca entra en pantalla
    static constexpr double SMOOTHING = 3.0;     // 1/s; evita saltos cuando la nave reaparece

    explicit SpaceBackdrop(QGraphicsScene &scene);

    // offset = posición de la nave respecto al centro de la Tierra
    void follow(const Vector2D &offset, double dt);

private:
    QGraphicsPixmapItem *farLayer;
    QGraphicsPixmapItem *nearLayer;
    Vector2D camera;   // offset suavizado

    static QPixmap paintFarLayer();
    static QPixmap paintNearLayer();
};

#endif // SPACEBACKDROP_H
