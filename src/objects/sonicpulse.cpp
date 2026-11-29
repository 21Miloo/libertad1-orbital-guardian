#include "sonicpulse.h"

#include <QPen>

namespace {
const QColor PULSE_COLOR(190, 120, 255);
constexpr double CHARGER_RADIUS = 40.0;   // px; se cierra hasta el cuerpo de Soundwave
}


SonicPulse::SonicPulse(QGraphicsScene &scene)
{
    QPen ringPen(PULSE_COLOR);
    ringPen.setWidthF(4.0);
    ring = scene.addEllipse(0, 0, 0, 0, ringPen, Qt::NoBrush);
    ring->setZValue(2.0);
    ring->hide();

    QPen chargerPen(PULSE_COLOR);
    chargerPen.setWidthF(2.0);
    charger = scene.addEllipse(0, 0, 0, 0, chargerPen, QColor(190, 120, 255, 40));
    charger->setZValue(2.0);
    charger->hide();
}


void SonicPulse::charge()
{
    state = State::Charging;
    timer = 0.0;
    charger->show();
}


void SonicPulse::update(double dt, const Vector2D &emitter)
{
    switch (state) {
    case State::Charging:
        origin = emitter;   // Soundwave sigue moviéndose: la onda sale de donde está al soltarla
        timer += dt;
        if (timer >= CHARGE_TIME) {
            state = State::Expanding;
            radius = previousRadius = 0.0;
            charger->hide();
            ring->setPos(origin.x, origin.y);
            ring->show();
        }
        break;
    case State::Expanding:
        previousRadius = radius;
        radius += SPEED * dt;
        if (radius >= MAX_RADIUS) clear();
        break;
    case State::Idle:
        break;
    }
}


void SonicPulse::clear()
{
    state = State::Idle;
    radius = previousRadius = 0.0;
    ring->hide();
    charger->hide();
}


bool SonicPulse::sweeps(const Vector2D &point) const
{
    if (state != State::Expanding) return false;

    const double dx = point.x - origin.x;
    const double dy = point.y - origin.y;
    const double d2 = dx * dx + dy * dy;
    return d2 >= previousRadius * previousRadius && d2 < radius * radius;
}


Vector2D SonicPulse::push(const Vector2D &point) const
{
    const Vector2D away = point - origin;
    const double length = away.length();
    if (length < 1e-6) return Vector2D();
    return away * (IMPULSE / length);
}


// Carga: anillo que se cierra (cuenta regresiva visible). Onda: crece y se apaga con la distancia
void SonicPulse::syncGraphics()
{
    if (state == State::Charging) {
        const double r = CHARGER_RADIUS * (1.0 - 0.7 * timer / CHARGE_TIME);
        charger->setPos(origin.x, origin.y);
        charger->setRect(-r, -r, 2.0 * r, 2.0 * r);
    } else if (state == State::Expanding) {
        ring->setRect(-radius, -radius, 2.0 * radius, 2.0 * radius);
        ring->setOpacity(1.0 - radius / MAX_RADIUS);
    }
}
