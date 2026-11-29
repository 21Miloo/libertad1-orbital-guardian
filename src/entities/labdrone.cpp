#include "labdrone.h"
#include <QtMath>

LabDrone::LabDrone(QGraphicsScene *scene, int x, int y, int left, int right) {
    body = scene->addRect(0, 0, 40, 25);
    body->setPos(x, y);
    startX = x;
    startY = y;
    body->setPen(Qt::NoPen);
    body->setZValue(900);   // it flies so it goes on top
    sheet = QPixmap(":/sprites/lab_drone_sheet.png");
    sprite = new QGraphicsPixmapItem(body);
    sprite->setPos(-12, -14);
    leftLimit=left;
    rightLimit=right;
    speed=2;

    // the cone looks right, then we rotate it
    QPolygonF cone;
    cone << QPointF(0, 0) << QPointF(160, -50) << QPointF(160, 50);
    vision = scene->addPolygon(cone);
    vision->setBrush(QColor(255, 255, 0, 60));
    vision->setPen(Qt::NoPen);
    state = PATROL;
}

void LabDrone::updatePosition(QGraphicsItem *player)
{
    // if he sees him he chases, if not he patrols
    if (canSee(player)) state = CHASE;
    else state = PATROL;

    if (state == PATROL) {
        if (body->x() <= leftLimit) speed = 2;
        if (body->x() >= rightLimit) speed = -2;
        body->moveBy(speed, 0);
    }
    else if (state == CHASE) {
        if (player->x() > body->x()) speed = 2.5;
        else speed = -2.5;

        int moveY = 0;
        if (player->y() > body->y()) moveY = 1;
        if (player->y() < body->y()) moveY = -1;

        body->moveBy(speed, moveY);
    }

    // like a flashlight
    vision->setPos(body->x() + 20, body->y() + 12);

    double angle = 0;
    if (speed < 0) angle = 180;

    if (state == CHASE) {
        double dx = player->sceneBoundingRect().center().x() - vision->x();
        double dy = player->sceneBoundingRect().center().y() - vision->y();
        angle = qRadiansToDegrees(qAtan2(dy, dx));
    }

    // turn slowly, 2 degrees max
    double turn = angle - vision->rotation();
    if (turn > 180) turn -= 360;
    if (turn < -180) turn += 360;
    if (turn > 2) turn = 2;
    if (turn < -2) turn = -2;
    vision->setRotation(vision->rotation() + turn);

    // propellers, red eye when chasing
    tick++;
    int frame = (tick / 6) % 2;
    if (state == CHASE) frame = 2;
    sprite->setPixmap(sheet.copy(frame * 64, 0, 64, 52));
    if (speed < 0) sprite->setTransform(QTransform().translate(32, 0).scale(-1, 1).translate(-32, 0));
    else sprite->setTransform(QTransform());

}


bool LabDrone::canSee(QGraphicsItem *target)
{
    return vision->collidesWithItem(target);
}

bool LabDrone::touches(QGraphicsItem *target)
{
    return body->collidesWithItem(target);
}

// back to where it started
void LabDrone::reset()
{
    body->setPos(startX, startY);
    state = PATROL;
}
