#ifndef EXPLOSIONPOOL_H
#define EXPLOSIONPOOL_H

#include <QGraphicsPixmapItem>
#include <QGraphicsScene>

#include <array>

#include "core/vector2d.h"
#include "graphics/spritelibrary.h"

// Efecto puramente visual: no tiene física ni choca, por eso no es un SpaceObject.
// Pool fijo creado al inicio; animar = cambiar de pixmap solo cuando cambia el frame.
class ExplosionPool {

public:
    static constexpr int SIZE = 8;               // explosiones simultáneas
    static constexpr double FRAME_TIME = 0.07;   // s por frame: 6 frames ≈ 0.4 s

    ExplosionPool(QGraphicsScene &scene, const SpriteLibrary &library);

    void spawn(const Vector2D &position);   // pool lleno: se descarta, nunca se aloca
    void update(double dt);                 // una vez por tick, no por paso de física
    void clear();

private:
    struct Slot {
        QGraphicsPixmapItem *item = nullptr;
        double age = 0.0;
        int frame = -1;
        bool active = false;
    };

    const SpriteLibrary &sprites;
    std::array<Slot, SIZE> entries;
    int frameCount;
};

#endif // EXPLOSIONPOOL_H
