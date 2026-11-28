#ifndef SONICPULSE_H
#define SONICPULSE_H

#include <QGraphicsEllipseItem>
#include <QGraphicsScene>

#include "core/vector2d.h"

// Arma de Soundwave en la fase final: carga un instante (aviso justo) y suelta una onda
// que empuja todo lo que cruza. No hace daño: desvía órbitas, y la física hace el resto.
// Un solo pulso vivo a la vez: dos ítems creados una vez, cero new durante el juego.
class SonicPulse {

public:
    static constexpr double CHARGE_TIME = 1.0;   // s de aviso antes de soltarse
    static constexpr double SPEED = 260.0;       // px/s; más rápida que cualquier objeto: cruza a cada uno una sola vez
    static constexpr double MAX_RADIUS = 700.0;  // px; ya salió de la pantalla
    static constexpr double IMPULSE = 70.0;      // px/s de Δv; ~60 % de la velocidad orbital: obliga a corregir, no a morir

    explicit SonicPulse(QGraphicsScene &scene);

    void charge();                                      // empieza el aviso
    void update(double dt, const Vector2D &emitter);    // emitter: Soundwave, se sigue mientras carga
    void clear();

    bool isCharging() const { return state == State::Charging; }
    bool isExpanding() const { return state == State::Expanding; }

    // El frente pasó por point en el último paso: anillo [radio anterior, radio actual).
    // Distancias al cuadrado: sin raíz por objeto y sin banderas de "ya golpeado"
    bool sweeps(const Vector2D &point) const;

    // Δv radial desde el origen; solo se calcula para quien fue barrido
    Vector2D push(const Vector2D &point) const;

    void syncGraphics();   // una vez por tick

private:
    enum class State { Idle, Charging, Expanding };

    State state = State::Idle;
    Vector2D origin;
    double timer = 0.0;        // s cargando
    double radius = 0.0;       // px
    double previousRadius = 0.0;

    QGraphicsEllipseItem *ring;      // la onda
    QGraphicsEllipseItem *charger;   // anillo que se cierra sobre Soundwave
};

#endif // SONICPULSE_H
