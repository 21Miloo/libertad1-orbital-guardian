#include "mainwindow.h"
#include <QDebug>

MainWindow::MainWindow(Inventory &playerInventory, QWidget *parent)
    : QMainWindow(parent), inventory(playerInventory)
{
    // we just create the scene
    scene = new QGraphicsScene(this);
    scene->setSceneRect(0, 0, 6400, 600);
    scene->setBackgroundBrush(Qt::black);
    view = new QGraphicsView(scene,this);
    setCentralWidget(view);
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);



    shadow = scene->addEllipse(0, 0, 40, 10);
    shadow->setBrush(QColor(0, 0, 0, 90));
    shadow->setPen(Qt::NoPen);

    player = scene->addRect(0, 0, 40, 40);
    player->setPos(100,450);
    player->setTransformOriginPoint(20, 40);
    resize(820, 620);

    // the square is invisible now, it's just for collisions
    player->setPen(Qt::NoPen);
    player->setBrush(Qt::NoBrush);
    playerSheet = QPixmap(":/sprites/player_sheet.png");
    playerSprite = new QGraphicsPixmapItem(player);
    playerSprite->setPos(-12, -29);   // so the feet are at the bottom
    playerSprite->setTransformOriginPoint(32, 69);
    playerSprite->setScale(1.35);   // a bit bigger, it grows from the feet

    // turns red when a drone sees him
    seenEffect = new QGraphicsColorizeEffect();
    seenEffect->setColor(Qt::red);
    seenEffect->setStrength(0.6);
    seenEffect->setEnabled(false);
    playerSprite->setGraphicsEffect(seenEffect);
    updateSprite(false);

    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::updateGame);
    timer->start(16);




    buildMap();

}

MainWindow::~MainWindow() {
    qDeleteAll(drones);
}

void MainWindow::keyPressEvent(QKeyEvent *event){
    if (event->isAutoRepeat())return;
    pressedKeys.insert(event->key());

    if (event->key() == Qt::Key_Space) {
        Shot newShot;
        newShot.body = scene->addEllipse(player->x() + 15, player->y() + 15, 10, 10);
        newShot.body->setBrush(QColor(255, 140, 0));
        newShot.velocityX = 8 * facingDirection;
        newShot.velocityY = 0;
        shootTimer = 15;
        shots.append(newShot);
    }

    if (event->key() == Qt::Key_E) {
        if (exitDoor->isVisible() && player->sceneBoundingRect().intersects(exitDoor->sceneBoundingRect().adjusted(0, 0, 0, 15))) {
            int missing = 7 - int(inventory.collectedCount());
            if (inventory.isComplete()) {
                showMessage("¡Nivel completado!");
                exitDoor->hide();
                timer->stop();
                QTimer::singleShot(1500, this, [this]() { emit levelCompleted(); });   // wait a bit and go to level 2
            }
            else showMessage("Te faltan " + QString::number(missing) + " piezas");
        }
        for (Door &door : doors) {
            if (player->sceneBoundingRect().intersects(door.body->sceneBoundingRect().adjusted(0, 0, 0, 15))) {
                bool canOpen = door.key == "" || (door.key == "red" && hasRedCard) || (door.key == "blue" && hasBlueCard);

                if (canOpen) player->setPos(door.toX, door.toY);
                else showMessage(door.key == "red" ? "Necesitas la tarjeta roja" : "Necesitas la tarjeta azul");
                break;
            }
        }
    }

    qDebug() << pressedKeys;

}


void MainWindow::keyReleaseEvent(QKeyEvent *event){
    if (event->isAutoRepeat())return;
    pressedKeys.remove(event->key());
    qDebug() << pressedKeys;
}

void MainWindow::updateGame(){
    const int speed = 5;
    int moveX = 0;
    int moveY = 0;

    if (pressedKeys.contains(Qt::Key_W)) moveY -= speed;
    if (pressedKeys.contains(Qt::Key_S)) moveY += speed;
    if (pressedKeys.contains(Qt::Key_A)) moveX -= speed;
    if (pressedKeys.contains(Qt::Key_D)) moveX += speed;

    if (moveX > 0) facingDirection = 1;
    if (moveX < 0) facingDirection = -1;

    player->moveBy(moveX, moveY);



    // only the feet hit the bottom of the furniture
    QRectF body = player->sceneBoundingRect();
    QRectF feetBox(body.left(), body.bottom() - 10, body.width(), 10);

    for (QGraphicsRectItem *obstacle : obstacles) {
        QRectF o = obstacle->sceneBoundingRect();
        double baseHeight = qMax(15.0, o.height() * 0.35);   // the part that touches the floor
        QRectF base(o.left(), o.bottom() - baseHeight, o.width(), baseHeight);

        if (feetBox.intersects(base)) {
            player->moveBy(-moveX, -moveY);
            break;
        }
    }

    // walls block all of it
    for (QGraphicsRectItem *wall : walls) {
        if (feetBox.intersects(wall->sceneBoundingRect())) {
            player->moveBy(-moveX, -moveY);
            break;
        }
    }

    double feet = player->sceneBoundingRect().bottom();
    if (feet < floorTop || feet > floorBottom) {
        player->moveBy(-moveX, -moveY);
    }

    player->setZValue(feet);
    double depth = (feet - floorTop) / (floorBottom - floorTop);   // 0 back, 1 front
    player->setScale(0.7 + 0.3 * depth);
    double shadowWidth = 40 * (0.7 + 0.3 * depth);
    double centerX = player->sceneBoundingRect().center().x();
    shadow->setRect(centerX - shadowWidth / 2, feet - 5, shadowWidth, 10);
    shadow->setZValue(feet - 1);
    // move the shots
    for (int i = shots.size() - 1; i >= 0; i--) {
        Shot &shot = shots[i];
        shot.body->moveBy(shot.velocityX, shot.velocityY);

        for (int j = 0; j < obstacles.size(); j++) {
            if (shot.body->collidesWithItem(obstacles[j])) {
                // take it out of the furniture
                shot.body->moveBy(-shot.velocityX, -shot.velocityY);

                // try moving only in x to know which side it hit
                shot.body->moveBy(shot.velocityX, 0);
                bool hitLeftOrRight = shot.body->collidesWithItem(obstacles[j]);
                shot.body->moveBy(-shot.velocityX, 0);

                // bounce: v perpendicular = -e * v
                if (hitLeftOrRight) {
                    shot.velocityX = -restitution * shot.velocityX;
                } else {
                    shot.velocityY = -restitution * shot.velocityY;
                }
                break;
            }
        }

        // delete it if it's out or almost stopped
        bool outOfScene = !scene->sceneRect().intersects(shot.body->sceneBoundingRect());
        bool tooSlow = qAbs(shot.velocityX) < 1 && qAbs(shot.velocityY) < 1;

        if (outOfScene || tooSlow) {
            scene->removeItem(shot.body);
            delete shot.body;
            shots.removeAt(i);
        }
    }

    bool seen = false;
    for (LabDrone *drone : drones) {
        drone->updatePosition(player);
        if (drone->canSee(player)) seen = true;
    }
    seenEffect->setEnabled(seen);
    updateSprite(moveX != 0 || moveY != 0);

    // if a drone touches him he loses a life
    // and he gets 2 seconds where nothing hurts him
    if (hitCooldown > 0) {
        hitCooldown--;
        player->setVisible(hitCooldown % 10 < 5);   // blink
    } else {
        for (LabDrone *drone : drones) {
            if (drone->touches(player)) {
                loseLife();
                break;
            }
        }
    }

    if (redCard->isVisible() && player->collidesWithItem(redCard)) {
        hasRedCard = true;
        redCard->hide();
        showMessage("¡Tienes la tarjeta roja!");
    }
    if (blueCard->isVisible() && player->collidesWithItem(blueCard)) {
        hasBlueCard = true;
        blueCard->hide();
        showMessage("¡Tienes la tarjeta azul!");
    }

    for (Pickup &item : pickups) {
        if (item.body->isVisible() && player->collidesWithItem(item.body)) {
            item.body->hide();
            if (item.isUpgrade) {
                inventory.unlockUpgrade(item.upgrade);
                showMessage("Mejora: " + item.name);
            } else {
                inventory.collectPart(item.part);
                showMessage("Pieza: " + item.name + " (" + QString::number(inventory.collectedCount()) + "/7)");
            }
        }
    }

    view->centerOn(player);

    // the text follows the camera
    messageText->setPos(view->mapToScene(20, 20));
    hudText->setPlainText("Vidas: " + QString::number(lives) + "   Piezas: " + QString::number(inventory.collectedCount()) + "/7");
    hudText->setPos(view->mapToScene(view->viewport()->width() - 240, 20));
    if (messageTimer > 0) {
        messageTimer--;
        if (messageTimer == 0) messageText->setPlainText("");
    }
}


void MainWindow::buildMap()
{
    // furniture (name, x, floor y)
    addFurniture("crate", 150, 380);   // pasillo
    addFurniture("arm", 450, 400);
    addFurniture("boxes", 1250, 560);

    addFurniture("desk", 2150, 360);   // oficinas
    addFurniture("desk", 2380, 580);
    addFurniture("cabinet", 2700, 360);

    addFurniture("server", 3350, 345);   // servidores
    addFurniture("server", 3600, 345);
    addFurniture("server", 3850, 345);
    addFurniture("console", 3380, 590);

    addFurniture("crate", 4750, 570);   // bodega
    addFurniture("boxes", 5050, 400);
    addFurniture("crate", 5080, 590);

    addFurniture("labtable", 5750, 590);   // sala de pruebas
    addFurniture("console", 5880, 330);
    addFurniture("arm", 6120, 380);

    // rooms
    addRoom(0, 1600);   // pasillo
    addRoom(2000, 800);   // oficinas
    addRoom(3200, 800);   // servidores
    addRoom(4400, 800);   // bodega
    addRoom(5600, 800);   // sala de pruebas

    // hallway doors
    addDoor(300, 2100, 450, "");   // oficinas
    addDoor(700, 3300, 450, "red");   // servidores
    addDoor(1100, 4500, 450, "red");   // bodega
    addDoor(1500, 5700, 450, "blue");   // sala de pruebas

    // doors back to the hallway
    addDoor(2040, 300, 320, "");
    addDoor(3240, 700, 320, "");
    addDoor(4440, 1100, 320, "");
    addDoor(5640, 1500, 320, "");


    for (QGraphicsRectItem *wall : walls) wall->setBrush(QColor(40, 40, 60));

    drones.append(new LabDrone(scene, 300, 330, 200, 600));   // pasillo
    drones.append(new LabDrone(scene, 2300, 400, 2100, 2700));   // oficinas
    drones.append(new LabDrone(scene, 3300, 350, 3250, 3700));   // servidores
    drones.append(new LabDrone(scene, 3600, 500, 3400, 3950));   // servidores
    drones.append(new LabDrone(scene, 4700, 450, 4450, 5150));   // bodega
    drones.append(new LabDrone(scene, 5800, 350, 5650, 6250));   // sala de pruebas

    // cards
    redCard = addImage(":/sprites/item_card_red.png", 2600, 450, 32);
    blueCard = addImage(":/sprites/item_card_blue.png", 5000, 500, 32);

    // satellite parts
    addPart(900, 480, SatellitePart::Structure, "Estructura", "structure");
    addPart(2350, 360, SatellitePart::OnboardComputer, "Computadora de a bordo", "computer");
    addPart(3450, 380, SatellitePart::CommunicationSystem, "Comunicaciones", "comms");
    addPart(3800, 520, SatellitePart::GuidanceSystem, "Guiado", "guidance");
    addPart(4650, 370, SatellitePart::PowerSystem, "Energia", "power");
    addPart(4900, 420, SatellitePart::ThermalSystem, "Sistema termico", "thermal");
    addPart(5900, 400, SatellitePart::PropulsionSystem, "Propulsion", "propulsion");

    // upgrades for level 2
    addUpgrade(3600, 450, PlayerUpgrade::Blaster, "Blaster");
    addUpgrade(4600, 530, PlayerUpgrade::Shield, "Escudo");
    addUpgrade(6050, 520, PlayerUpgrade::Booster, "Booster");

    // exit
    exitDoor = addImage(":/sprites/tile_door_exit.png", 6300, floorTop - 80, 0);

    messageText = scene->addText("");
    messageText->setDefaultTextColor(Qt::white);
    messageText->setFont(QFont("Arial", 16));
    messageText->setZValue(1000);

    hudText = scene->addText("");
    hudText->setDefaultTextColor(Qt::white);
    hudText->setFont(QFont("Arial", 16));
    hudText->setZValue(1000);

}

void MainWindow::addRoom(int x, int width)
{
    // QBrush repeats the image by itself
    QGraphicsRectItem *backWall = scene->addRect(x, 0, width, floorTop);
    backWall->setBrush(QBrush(QPixmap(":/sprites/tile_wall.png")));
    backWall->setPen(Qt::NoPen);
    QGraphicsRectItem *floor = scene->addRect(x, floorTop, width, floorBottom - floorTop);
    floor->setBrush(QBrush(QPixmap(":/sprites/tile_floor.png")));
    floor->setPen(Qt::NoPen);
    // side walls
    walls.append(scene->addRect(x - 20, floorTop, 20, floorBottom - floorTop));
    walls.append(scene->addRect(x + width, floorTop, 20, floorBottom - floorTop));
}

void MainWindow::addDoor(int x, int toX, int toY, QString key)
{
    Door door;
    door.body = scene->addRect(x, floorTop - 80, 60, 80);
    door.toX = toX;
    door.toY = toY;
    door.key = key;

    QString file = ":/sprites/tile_door.png";
    if (key == "red") file = ":/sprites/tile_door_red.png";
    else if (key == "blue") file = ":/sprites/tile_door_blue.png";
    door.body->setPen(Qt::NoPen);
    QGraphicsPixmapItem *picture = new QGraphicsPixmapItem(QPixmap(file), door.body);
    picture->setPos(x, floorTop - 80);
    doors.append(door);
}

void MainWindow::showMessage(QString text)
{
    messageText->setPlainText(text);
    messageTimer = 120;   // about 2 seconds
}

void MainWindow::addPart(int x, int y, SatellitePart part, QString name, QString icon)
{
    Pickup item;
    item.body = addImage(":/sprites/item_" + icon + ".png", x, y, 32);
    item.name = name;
    item.isUpgrade = false;
    item.part = part;
    item.upgrade = PlayerUpgrade::Total;
    pickups.append(item);
}

void MainWindow::addUpgrade(int x, int y, PlayerUpgrade upgrade, QString name)
{
    // same icons as level 2
    QString icon = "blaster";
    if (upgrade == PlayerUpgrade::Shield) icon = "shield";
    if (upgrade == PlayerUpgrade::Booster) icon = "booster";

    Pickup item;
    item.body = addImage(":/sprites/icon_" + icon + ".png", x, y, 32);
    item.name = name;
    item.isUpgrade = true;
    item.part = SatellitePart::Total;
    item.upgrade = upgrade;
    pickups.append(item);
}

void MainWindow::loseLife()
{
    lives--;
    player->setPos(100, 450);   // back to the start
    hitCooldown = 120;
    for (LabDrone *drone : drones) drone->reset();

    if (lives > 0) {
        showMessage("¡Te atrapo un dron! Te quedan " + QString::number(lives) + " vidas");
        return;
    }

    // game over, start again
    showMessage("GAME OVER");
    lives = 3;
    inventory.reset();
    hasRedCard = false;
    hasBlueCard = false;
    redCard->show();
    blueCard->show();
    for (Pickup &item : pickups) item.body->show();
}

// changes the image depending on what he's doing
void MainWindow::updateSprite(bool moving)
{
    const int w = 109, h = 73;   // size of each frame
    animTick++;
    int row = 0;
    int col = 0;

    if (hitCooldown > 90) {
        row = 3;
    } else if (shootTimer > 0) {
        row = 2;
        col = (shootTimer > 8) ? 1 : 0;
        shootTimer--;
    } else if (moving) {
        row = 1;
        col = (animTick / 8) % 4;
    } else {
        col = (animTick / 30) % 2;   // idle
    }
    playerSprite->setPixmap(playerSheet.copy(col * w, row * h, w, h));

    // flip it if he looks left
    if (facingDirection == -1) playerSprite->setTransform(QTransform().translate(32, 0).scale(-1, 1).translate(-32, 0));
    else playerSprite->setTransform(QTransform());
}

void MainWindow::addFurniture(QString name, int x, int feetY)
{
    QPixmap image(":/sprites/lab_" + name + ".png");
    image = image.scaled(image.width() * 0.7, image.height() * 0.7, Qt::KeepAspectRatio, Qt::SmoothTransformation);   // they were too big
    QGraphicsRectItem *box = scene->addRect(x, feetY - image.height(), image.width(), image.height());
    box->setPen(Qt::NoPen);
    QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(image, box);
    sprite->setPos(x, feetY - image.height());
    box->setZValue(feetY);
    obstacles.append(box);
}

// invisible square with the image on top
QGraphicsRectItem *MainWindow::addImage(QString file, int x, int y, int size)
{
    QPixmap image(file);
    if (size > 0) image = image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QGraphicsRectItem *box = scene->addRect(x, y, image.width(), image.height());
    box->setPen(Qt::NoPen);
    QGraphicsPixmapItem *picture = new QGraphicsPixmapItem(image, box);
    picture->setPos(x, y);
    return box;
}
