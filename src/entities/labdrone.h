#ifndef LABDRONE_H
#define LABDRONE_H

#include <QGraphicsRectItem>
#include <QGraphicsScene>
#include <QGraphicsPolygonItem>
#include <QGraphicsPixmapItem>
#include <QPixmap>
#include "core/labdifficulty.h"

enum DroneState { PATROL, CHASE };

class LabDrone
{
private:
    QGraphicsRectItem *body;
    double speed;
    double patrolSpeed = 2;
    double chaseSpeed = 2.5;
    int stunFrames = 180;
    int leftLimit;
    int rightLimit;
    QGraphicsPolygonItem *vision;
    DroneState state;
    int startX;
    int startY;
    QGraphicsPixmapItem *sprite;
    QPixmap frames[3];   // cut once in the constructor
    int currentFrame = -1;
    int tick = 0;
    int stunTimer = 0;    // frames it stays stunned after a shot
    int alarmTimer = 0;   // frames it keeps chasing because another drone saw him
public:
    LabDrone(QGraphicsScene *scene, int x, int y, int left, int right);
    void updatePosition(QGraphicsItem *player);
    bool canSee(QGraphicsItem *target);
    bool touches(QGraphicsItem *target);
    void reset();
    void setDifficulty(const LabSettings &settings);
    void stun();
    void alert();
    bool isStunned();
    bool isChasing();
    QGraphicsItem *getBody();
    int getStartX();
};

#endif // LABDRONE_H
