#ifndef PICKUP_H
#define PICKUP_H
#include <QGraphicsRectItem>
#include <QString>
#include "core/inventory.h"

// something you can grab: a satellite part or an upgrade
struct Pickup {
    QGraphicsRectItem *body;
    QString name;
    bool isUpgrade;
    SatellitePart part;
    PlayerUpgrade upgrade;
};

#endif // PICKUP_H
