#include "orbitalphysics.h"
#include <cmath>

Vector2D OrbitalPhysics::gravityAt(const Vector2D& position) const{

    Vector2D r(position-center);

    double d = r.length();

    return r * (-gm / (d * d * d));
}

void OrbitalPhysics::step(Vector2D& position, Vector2D& velocity, double dt,
                          const Vector2D& extraAcceleration) const {

    velocity = velocity + (gravityAt(position) + extraAcceleration) * dt;
    position = position + velocity * dt;

}

double OrbitalPhysics::gmForOrbit(double radius, double period){

    return (4 * ( M_PI * M_PI) * (radius * radius * radius)) / (period * period);

}

double OrbitalPhysics::circularSpeed(double radius) const {

   return std::sqrt(gm/radius);

}