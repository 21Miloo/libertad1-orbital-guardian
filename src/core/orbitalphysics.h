#ifndef ORBITALPHYSICS_H
#define ORBITALPHYSICS_H

#include "vector2d.h"

// Gravedad de un solo cuerpo central, la Tierra, en unidades de pantalla
class OrbitalPhysics{

private:

    Vector2D center;
    double gm;   // G·M en px³/s²: el juego nunca necesita G ni M por separado

public:

    OrbitalPhysics(const Vector2D& orbitCenter, double gmValue): center(orbitCenter), gm(gmValue) {}

    // a = -GM · r / |r|³
    Vector2D gravityAt(const Vector2D& position) const;

    // Euler semi-implícito: primero la velocidad, luego la posición con la velocidad nueva.
    // Conserva la energía en promedio; el explícito haría crecer la órbita en cada vuelta.
    // extraAcceleration: motor u otra fuerza (px/s²); por defecto, solo gravedad
    void step(Vector2D& position, Vector2D& velocity, double dt,
              const Vector2D& extraAcceleration = Vector2D()) const;

    // Kepler, T² = 4π²r³ / GM: el nivel se diseña en segundos por vuelta, no en constantes físicas
    static double gmForOrbit(double radius, double period);

    double circularSpeed(double radius) const;   // v = √(GM / r)

};

#endif // ORBITALPHYSICS_H
