#ifndef SPRITELIBRARY_H
#define SPRITELIBRARY_H

#include <QAbstractGraphicsShapeItem>
#include <QGraphicsPixmapItem>
#include <QPixmap>

#include <array>
#include <cstddef>
#include <vector>

enum class Sprite {
    Ship, Soundwave, Drone, DroneHit, Satellite,
    Debris1, Debris2, Debris3, Explosion,
    IconBlaster, IconShield, IconBooster, Earth,
    Count
};

// Dueña única de los pixmaps del juego.
// Carga, recorta los sheets y preescala una sola vez al arrancar: en el juego solo se comparten.
// QPixmap es implicit sharing: los 6 drones del pool apuntan a los mismos píxeles.
// Sin imagen = sin frames: quien la pida conserva su forma vectorial (el juego nunca se rompe por un PNG).
class SpriteLibrary {

public:
    SpriteLibrary();

    bool has(Sprite id) const { return !frames[index(id)].empty(); }
    int frameCount(Sprite id) const { return static_cast<int>(frames[index(id)].size()); }
    const QPixmap &frame(Sprite id, int frameIndex = 0) const { return frames[index(id)][frameIndex]; }

    // Sprite centrado como hijo de parent: hereda posición, giro, escala, opacidad y visibilidad.
    // El padre deja de pintarse pero sigue siendo el ítem lógico. nullptr si no hay imagen.
    QGraphicsPixmapItem *attach(QAbstractGraphicsShapeItem *parent, Sprite id) const;

private:
    static constexpr std::size_t COUNT = static_cast<std::size_t>(Sprite::Count);
    static constexpr std::size_t index(Sprite id) { return static_cast<std::size_t>(id); }

    std::array<std::vector<QPixmap>, COUNT> frames;
};

#endif // SPRITELIBRARY_H
