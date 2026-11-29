#ifndef LABDRONE_H
#define LABDRONE_H

#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsPolygonItem>

enum DroneState { PATROL, CHASE };

class LabDrone
{
private:
    QGraphicsRectItem *body;   // the drone's rectangle in the scene
    double speed;
    int leftLimit;
    int rightLimit;
    QGraphicsPolygonItem *vision;
    DroneState state;
    int startX;
    int startY;
public:
    LabDrone(QGraphicsScene *scene, int x, int y, int left, int right);
    void updatePosition(QGraphicsItem *player);
    bool canSee(QGraphicsItem *target);
    bool touches(QGraphicsItem *target);
    void reset();
};

#endif // LABDRONE_H
