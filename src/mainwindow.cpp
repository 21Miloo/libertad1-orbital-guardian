#include "mainwindow.h"
#include <QDebug>

MainWindow::MainWindow(Inventory &playerInventory, QWidget *parent)
    : QMainWindow(parent), inventory(playerInventory)
{
    //we just create the Scene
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

    // the rectangle is only the hitbox now, the robot is drawn on top
    player->setPen(Qt::NoPen);
    player->setBrush(Qt::NoBrush);
    playerSheet = QPixmap(":/sprites/player_sheet.png");
    playerSprite = new QGraphicsPixmapItem(player);   // child: it moves and scales with the player
    playerSprite->setPos(-12, -29);                   // so the feet match the bottom of the hitbox

    // red tint when a drone sees you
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
        newShot.body->setBrush(QColor(255, 140, 0));   // orange
        newShot.velocityX = 8 * facingDirection;
        newShot.velocityY = 0;
        shootTimer = 15;   // show the shooting frames for a moment
        shots.append(newShot);
    }

    if (event->key() == Qt::Key_E) {
        if (exitDoor->isVisible() && player->sceneBoundingRect().intersects(exitDoor->sceneBoundingRect().adjusted(0, 0, 0, 15))) {
            int missing = 7 - int(inventory.collectedCount());
            if (inventory.isComplete()) {
                showMessage("¡Nivel completado!");
                exitDoor->hide();   // so it doesn't fire twice
                timer->stop();
                QTimer::singleShot(1500, this, [this]() { emit levelCompleted(); });   // 1.5 s and go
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
    const int speed = 5;   // pixels per frame
    int moveX = 0;
    int moveY = 0;

    if (pressedKeys.contains(Qt::Key_W)) moveY -= speed;   // up (Y grows downward)
    if (pressedKeys.contains(Qt::Key_S)) moveY += speed;   // down
    if (pressedKeys.contains(Qt::Key_A)) moveX -= speed;   // left
    if (pressedKeys.contains(Qt::Key_D)) moveX += speed;   // right

    if (moveX > 0) facingDirection = 1;
    if (moveX < 0) facingDirection = -1;

    player->moveBy(moveX, moveY);



    // 2.5D: only the feet collide with the obstacle's footprint on the floor
    QRectF body = player->sceneBoundingRect();
    QRectF feetBox(body.left(), body.bottom() - 10, body.width(), 10);   // the last 10 px (his feet)

    for (QGraphicsRectItem *obstacle : obstacles) {
        QRectF o = obstacle->sceneBoundingRect();
        QRectF base(o.left(), o.bottom() - 15, o.width(), 15);   // the last 15 px (its footprint)

        if (feetBox.intersects(base)) {
            player->moveBy(-moveX, -moveY);
            break;   // undo only once
        }
    }

    // walls block all of it, not only the bottom like furniture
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
    double depth = (feet - floorTop) / (floorBottom - floorTop);   // 0 = back, 1 = front
    player->setScale(0.7 + 0.3 * depth);
    double shadowWidth = 40 * (0.7 + 0.3 * depth);
    double centerX = player->sceneBoundingRect().center().x();
    shadow->setRect(centerX - shadowWidth / 2, feet - 5, shadowWidth, 10);
    shadow->setZValue(feet - 1);
    // move every shot; delete the ones that left the scene
    // (backwards, so removing one doesn't skip the next)
    for (int i = shots.size() - 1; i >= 0; i--) {
        Shot &shot = shots[i];
        shot.body->moveBy(shot.velocityX, shot.velocityY);

        for (int j = 0; j < obstacles.size(); j++) {
            if (shot.body->collidesWithItem(obstacles[j])) {
                // 1. undo the move (get it out of the obstacle)
                shot.body->moveBy(-shot.velocityX, -shot.velocityY);

                // 2. which side did it hit? try moving only in X
                shot.body->moveBy(shot.velocityX, 0);
                bool hitLeftOrRight = shot.body->collidesWithItem(obstacles[j]);
                shot.body->moveBy(-shot.velocityX, 0);   // undo the test

                // 3. bounce: v⊥' = -e · v⊥   (the parallel one stays the same)
                if (hitLeftOrRight) {
                    shot.velocityX = -restitution * shot.velocityX;
                } else {
                    shot.velocityY = -restitution * shot.velocityY;
                }
                break;   // already bounced, no need to check the other obstacles
            }
        }

        // delete it if it left the scene or is almost stopped < 1 px per frame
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

    // if a drone touches you, you lose a life
    // after a hit you get 2 seconds where they can't hurt you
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
    // create the obstacles
    obstacles.append(scene->addRect(150, 320, 120, 40));
    obstacles.append(scene->addRect(600, 350, 40, 150));
    obstacles.append(scene->addRect(300, 400, 200, 50));

    for (QGraphicsRectItem *obstacle : obstacles) {
        obstacle->setBrush(Qt::gray);
        obstacle->setZValue(obstacle->sceneBoundingRect().bottom());
    }

    // the 5 rooms
    addRoom(0, 1600);      // pasillo
    addRoom(2000, 800);    // oficinas
    addRoom(3200, 800);    // servidores
    addRoom(4400, 800);    // bodega
    addRoom(5600, 800);    // sala de pruebas

    // doors in the hallway
    addDoor(300, 2100, 450, "");        // oficinas
    addDoor(700, 3300, 450, "red");     // servidores
    addDoor(1100, 4500, 450, "red");    // bodega
    addDoor(1500, 5700, 450, "blue");   // sala de pruebas

    // doors to go back to the hallway
    addDoor(2040, 300, 320, "");
    addDoor(3240, 700, 320, "");
    addDoor(4440, 1100, 320, "");
    addDoor(5640, 1500, 320, "");


    for (QGraphicsRectItem *wall : walls) wall->setBrush(QColor(40, 40, 60));

    drones.append(new LabDrone(scene, 300, 330, 200, 600));     // pasillo
    drones.append(new LabDrone(scene, 2300, 400, 2100, 2700));  // oficinas
    drones.append(new LabDrone(scene, 3300, 350, 3250, 3700));  // servidores
    drones.append(new LabDrone(scene, 3600, 500, 3400, 3950));  // servidores
    drones.append(new LabDrone(scene, 4700, 450, 4450, 5150));  // bodega
    drones.append(new LabDrone(scene, 5800, 350, 5650, 6250));  // sala de pruebas

    // red card in oficinas, blue card in bodega
    redCard = scene->addRect(2600, 450, 20, 14);
    redCard->setBrush(Qt::red);
    blueCard = scene->addRect(5000, 500, 20, 14);
    blueCard->setBrush(Qt::blue);

    // the 7 satellite parts
    addPart(900, 480, SatellitePart::Structure, "Estructura");
    addPart(2350, 360, SatellitePart::OnboardComputer, "Computadora de a bordo");
    addPart(3450, 380, SatellitePart::CommunicationSystem, "Comunicaciones");
    addPart(3800, 520, SatellitePart::GuidanceSystem, "Guiado");
    addPart(4650, 370, SatellitePart::PowerSystem, "Energia");
    addPart(4900, 420, SatellitePart::ThermalSystem, "Sistema termico");
    addPart(5900, 400, SatellitePart::PropulsionSystem, "Propulsion");

    // upgrades for level 2
    addUpgrade(3600, 450, PlayerUpgrade::Blaster, "Blaster");
    addUpgrade(4600, 530, PlayerUpgrade::Shield, "Escudo");
    addUpgrade(6050, 520, PlayerUpgrade::Booster, "Booster");

    // exit of the level, in sala de pruebas
    exitDoor = scene->addRect(6300, floorTop - 80, 60, 80);
    exitDoor->setBrush(Qt::green);

    messageText = scene->addText("");
    messageText->setDefaultTextColor(Qt::white);
    messageText->setFont(QFont("Arial", 16));
    messageText->setZValue(1000);   // always on top

    hudText = scene->addText("");
    hudText->setDefaultTextColor(Qt::white);
    hudText->setFont(QFont("Arial", 16));
    hudText->setZValue(1000);

}

void MainWindow::addRoom(int x, int width)
{
    scene->addRect(x, 0, width, floorTop)->setBrush(QColor(90, 90, 110));
    scene->addRect(x, floorTop, width, floorBottom - floorTop)->setBrush(QColor(160, 160, 170));
    // side walls so you can't walk out of the room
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

    // the color tells you which card it needs
    if (key == "red") door.body->setBrush(Qt::red);
    else if (key == "blue") door.body->setBrush(Qt::blue);
    else door.body->setBrush(QColor(120, 80, 40));
    doors.append(door);
}

void MainWindow::showMessage(QString text)
{
    messageText->setPlainText(text);
    messageTimer = 120;   // ~2 seconds
}

void MainWindow::addPart(int x, int y, SatellitePart part, QString name)
{
    Pickup item;
    item.body = scene->addRect(x, y, 20, 20);
    item.body->setBrush(Qt::yellow);
    item.name = name;
    item.isUpgrade = false;
    item.part = part;
    item.upgrade = PlayerUpgrade::Total;   // not used
    pickups.append(item);
}

void MainWindow::addUpgrade(int x, int y, PlayerUpgrade upgrade, QString name)
{
    Pickup item;
    item.body = scene->addRect(x, y, 20, 20);
    item.body->setBrush(Qt::green);
    item.name = name;
    item.isUpgrade = true;
    item.part = SatellitePart::Total;   // not used
    item.upgrade = upgrade;
    pickups.append(item);
}

void MainWindow::loseLife()
{
    lives--;
    player->setPos(100, 450);   // back to the start of the hallway
    hitCooldown = 120;
    for (LabDrone *drone : drones) drone->reset();

    if (lives > 0) {
        showMessage("¡Te atrapo un dron! Te quedan " + QString::number(lives) + " vidas");
        return;
    }

    // game over: everything starts again
    showMessage("GAME OVER");
    lives = 3;
    inventory.reset();
    hasRedCard = false;
    hasBlueCard = false;
    redCard->show();
    blueCard->show();
    for (Pickup &item : pickups) item.body->show();
}

// picks the frame of the sheet depending on what the robot is doing
void MainWindow::updateSprite(bool moving)
{
    const int w = 109, h = 73;   // size of one frame in the sheet
    animTick++;
    int row = 0;
    int col = 0;

    if (hitCooldown > 90) {             // just got hit
        row = 3;
    } else if (shootTimer > 0) {
        row = 2;
        col = (shootTimer > 8) ? 1 : 0;   // first the flash, then the arm
        shootTimer--;
    } else if (moving) {
        row = 1;
        col = (animTick / 8) % 4;
    } else {
        col = (animTick / 30) % 2;    // idle, blinks slowly
    }
    playerSprite->setPixmap(playerSheet.copy(col * w, row * h, w, h));

    // looking left: flip it around the middle of the robot
    if (facingDirection == -1) playerSprite->setTransform(QTransform().translate(32, 0).scale(-1, 1).translate(-32, 0));
    else playerSprite->setTransform(QTransform());
}
