#include "vector2d.h"
#include <cmath>
#include <stdexcept>


Vector2D Vector2D::operator+(const Vector2D &other) const {

    Vector2D result(x + other.x, y + other.y);
    return result;
}

Vector2D Vector2D::operator-(const Vector2D &other) const {

    Vector2D result(x - other.x, y - other.y);
    return result;
}

Vector2D Vector2D::operator*(double scalar) const {

    Vector2D result(x * scalar, y * scalar);
    return result;
}

// Dividir entre 0 daría inf/NaN que se propagan callados por toda la órbita: mejor fallar aquí
Vector2D Vector2D::operator/(double scalar) const {

    if (scalar == 0.0){
        throw std::invalid_argument("Vector2D: division por cero");
    }

    Vector2D result(x / scalar, y / scalar);
    return result;
}

double Vector2D::length() const {

   return std::sqrt( (x*x) + (y * y) );

}