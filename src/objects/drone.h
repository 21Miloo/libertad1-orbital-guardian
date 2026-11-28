#ifndef DRONE_H
#define DRONE_H

#include <QGraphicsScene>
#include <QPolygonF>

#include "spaceobject.h"
#include "graphics/spritelibrary.h"

// Dron de Soundwave. Además de la gravedad tiene un motor que lo empuja
// hacia su objetivo (seek steering) y aguanta varios disparos.
class Drone : public SpaceObject {

private:
    const Vector2D &target;  // posición que persigue (la del satélite); la actualiza la ventana
    int health = 0;
    int originSector = -1;   // sector de Soundwave desde el que salió (para que aprenda)
    double maxSpeed = 110.0; // px/s
    double thrust = 60.0;    // px/s²
    double age = 0.0;        // s desde el lanzamiento

    // Dos looks precalculados y compartidos: recibir daño = cambiar de pixmap
    QGraphicsPixmapItem *sprite = nullptr;  // nullptr: se dibuja la flecha vectorial
    QPixmap normalLook;
    QPixmap hitLook;

    static QPolygonF arrowShape();
    Vector2D seek() const;
    void setDamagedLook(bool damaged);

public:
    static constexpr double RADIUS = 9.0;        // px
    static constexpr int MAX_HEALTH = 2;         // disparos que aguanta
    static constexpr int DAMAGE = 2;             // vida que le quita al satélite
    static constexpr double APPROACH_TIME = 1.2; // s en llegar desde el fondo al plano de juego
    static constexpr double FAR_SCALE = 0.4;     // tamaño aparente al salir de Soundwave

    Drone(QGraphicsScene &scene, const Vector2D &targetPosition, const SpriteLibrary &sprites);

    // Aparece quieto en la posición dada, con la vida llena
    void launch(const Vector2D &startPosition, int sector);

    // Inyectado por la dificultad. Lanza invalid_argument si <= 0
    void setPerformance(double maxSpeedValue, double thrustValue);

    int getOriginSector() const { return originSector; }

    // Recibe un disparo. Devuelve true si quedó destruido.
    bool takeHit();

    void update(double dt, const OrbitalPhysics &physics) override;
    void syncGraphics() override;
};

#endif // DRONE_H
