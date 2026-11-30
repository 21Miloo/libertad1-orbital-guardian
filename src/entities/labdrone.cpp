#include "labdrone.h"
#include <QtMath>
#include <stdexcept>

LabDrone::LabDrone(QGraphicsScene *scene, int x, int y, int left, int right) {
    if (left >= right) throw std::invalid_argument("LabDrone: the patrol needs left < right");
    body = scene->addRect(0, 0, 40, 25);
    body->setPos(x, y);
    startX = x;
    startY = y;
    body->setPen(Qt::NoPen);
    body->setZValue(900);   // it flies so it goes on top
    QPixmap sheet(":/sprites/lab_drone_sheet.png");
    if (sheet.isNull()) throw std::runtime_error("LabDrone: lab_drone_sheet.png not found");
    for (int i = 0; i < 3; i++) frames[i] = sheet.copy(i * 64, 0, 64, 52);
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
    vision->setZValue(899);   // over the darkness so you can always see it
    vision->setPos(x + 20, y + 12);   // start on the drone, not on the corner of the map
    state = PATROL;
}

void LabDrone::updatePosition(QGraphicsItem *player)
{
    // stunned: it doesn't move or see, just shakes a bit
    if (stunTimer > 0) {
        stunTimer--;
        sprite->setOpacity(stunTimer % 10 < 5 ? 0.4 : 1.0);
        body->moveBy(0, stunTimer % 20 < 10 ? 0.4 : -0.4);
        if (stunTimer == 0) {
            vision->show();
            sprite->setOpacity(1.0);
        }
        return;
    }
    if (alarmTimer > 0) alarmTimer--;

    // if he sees him (or the alarm is on) he chases, if not he patrols
    if (canSee(player) || alarmTimer > 0) state = CHASE;
    else state = PATROL;

    if (state == PATROL) {
        if (body->x() <= leftLimit) speed = patrolSpeed;
        if (body->x() >= rightLimit) speed = -patrolSpeed;
        body->moveBy(speed, 0);
        vision->setBrush(QColor(255, 255, 0, 60));
    }
    else if (state == CHASE) {
        if (player->x() > body->x()) speed = chaseSpeed;
        else speed = -chaseSpeed;

        int moveY = 0;
        if (player->y() > body->y()) moveY = 1;
        if (player->y() < body->y()) moveY = -1;

        body->moveBy(speed, moveY);
        vision->setBrush(QColor(255, 40, 40, 80));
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
    if (frame != currentFrame) {
        sprite->setPixmap(frames[frame]);
        currentFrame = frame;
    }
    if (speed < 0) sprite->setTransform(QTransform().translate(32, 0).scale(-1, 1).translate(-32, 0));
    else sprite->setTransform(QTransform());
}


bool LabDrone::canSee(QGraphicsItem *target)
{
    return stunTimer == 0 && vision->collidesWithItem(target);
}

bool LabDrone::touches(QGraphicsItem *target)
{
    return stunTimer == 0 && body->collidesWithItem(target);
}

// back to where it started
void LabDrone::reset()
{
    body->setPos(startX, startY);
    vision->setPos(startX + 20, startY + 12);
    state = PATROL;
    stunTimer = 0;
    alarmTimer = 0;
    vision->show();
    sprite->setOpacity(1.0);
}

void LabDrone::setDifficulty(const LabSettings &settings)
{
    if (settings.patrolSpeed <= 0 || settings.chaseSpeed <= 0 || settings.stunFrames <= 0 || settings.visionLength <= 0)
        throw std::invalid_argument("LabDrone: speeds, stun time and vision must be positive");
    patrolSpeed = settings.patrolSpeed;
    chaseSpeed = settings.chaseSpeed;
    stunFrames = settings.stunFrames;
    speed = speed < 0 ? -patrolSpeed : patrolSpeed;
    // longer cone, same shape
    double half = settings.visionLength * 50.0 / 160.0;
    QPolygonF cone;
    cone << QPointF(0, 0) << QPointF(settings.visionLength, -half) << QPointF(settings.visionLength, half);
    vision->setPolygon(cone);
}

void LabDrone::stun()
{
    stunTimer = stunFrames;
    alarmTimer = 0;
    state = PATROL;
    vision->hide();
}

void LabDrone::alert()
{
    if (stunTimer == 0) alarmTimer = 180;
}

bool LabDrone::isStunned() { return stunTimer > 0; }
bool LabDrone::isChasing() { return stunTimer == 0 && state == CHASE; }
QGraphicsItem *LabDrone::getBody() { return body; }
int LabDrone::getStartX() { return startX; }
