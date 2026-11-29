#ifndef LABDRONE_H
#define LABDRONE_H

#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsPolygonItem>
#include <QGraphicsPixmapItem>
#include <QPixmap>

enum DroneState { PATROL, CHASE };

class LabDrone
{
private:
    QGraphicsRectItem *body;
    double speed;
    int leftLimit;
    int rightLimit;
    QGraphicsPolygonItem *vision;
    DroneState state;
    int startX;
    int startY;
    QGraphicsPixmapItem *sprite;
    QPixmap sheet;
    int tick = 0;
public:
    LabDrone(QGraphicsScene *scene, int x, int y, int left, int right);
    void updatePosition(QGraphicsItem *player);
    bool canSee(QGraphicsItem *target);
    bool touches(QGraphicsItem *target);
    void reset();
};

#endif // LABDRONE_H
