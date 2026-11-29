#ifndef VECTOR2D_H
#define VECTOR2D_H

// Valor pequeño: se pasa por const& y se devuelve por copia, nunca vive en el heap
struct Vector2D{

    double x;
    double y;

    Vector2D(double xValue=0.0, double yValue=0.0): x(xValue), y(yValue){}

    // Solo la aritmética que pide la física
    Vector2D operator+(const Vector2D &other) const;

    Vector2D operator-(const Vector2D &other) const;

    Vector2D operator*(double scalar) const;

    Vector2D operator/(double scalar) const;   // lanza invalid_argument si scalar == 0

    double length() const;   // √(x² + y²); en hot paths mejor comparar al cuadrado

};

#endif // VECTOR2D_H
