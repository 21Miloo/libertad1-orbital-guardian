#ifndef DOOR_H
#define DOOR_H
#include <QGraphicsRectItem>
#include <QString>

struct Door{
    QGraphicsRectItem *body;
    int toX;
    int toY;
    QString key;   // "" , "red" or "blue"
};

#endif // DOOR_H
