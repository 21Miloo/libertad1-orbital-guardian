#include "mainwindow.h"
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QtMath>
#include <stdexcept>

// a missing sprite would just be invisible, better to say it
static QPixmap loadSprite(const QString &file)
{
    QPixmap image(file);
    if (image.isNull()) throw std::runtime_error(("sprite not found: " + file).toStdString());
    return image;
}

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
    view->setFrameShape(QFrame::NoFrame);
    view->scale(1.2, 1.2);   // 600 px of floor fill the 720 of the window

    // same size as level 2 so the change doesn't jump
    setFixedSize(1280, 720);
    setWindowTitle("Libertad-1");

    shadow = scene->addEllipse(0, 0, 40, 10);
    shadow->setBrush(QColor(0, 0, 0, 90));
    shadow->setPen(Qt::NoPen);

    player = scene->addRect(0, 0, 40, 40);
    player->setPos(100,450);
    player->setTransformOriginPoint(20, 40);

    // the square is invisible now, it's just for collisions
    player->setPen(Qt::NoPen);
    player->setBrush(Qt::NoBrush);
    // cut the sheet once: 4 rows (idle, walk, shoot, hit) of 4 columns
    QPixmap playerSheet = loadSprite(":/sprites/player_sheet.png");
    for (int row = 0; row < 4; row++) {
        for (int col = 0; col < 4; col++) playerFrames.append(playerSheet.copy(col * 109, row * 73, 109, 73));
    }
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

    buildMap();
    buildScreens();

    music.setAudioOutput(&musicOutput);
    music.setSource(QUrl("qrc:/audio/music_lab.wav"));
    music.setLoops(QMediaPlayer::Infinite);
    musicOutput.setVolume(0.4);

    timer = new QTimer(this);
    connect(timer, &QTimer::timeout, this, &MainWindow::updateGame);
    timer->start(16);

    setState(LabState::Title);
}

MainWindow::~MainWindow() {
    qDeleteAll(drones);
}

void MainWindow::keyPressEvent(QKeyEvent *event){
    if (event->isAutoRepeat())return;
    int key = event->key();
    pressedKeys.insert(key);

    bool up = key == Qt::Key_Up || key == Qt::Key_W;
    bool down = key == Qt::Key_Down || key == Qt::Key_S;
    bool enter = key == Qt::Key_Return || key == Qt::Key_Enter || key == Qt::Key_Space;
    bool left = key == Qt::Key_Left || key == Qt::Key_A;
    bool right = key == Qt::Key_Right || key == Qt::Key_D;

    if (state == LabState::Title) {
        if (up) menuIndex = (menuIndex + 3) % 4;
        if (down) menuIndex = (menuIndex + 1) % 4;
        // on the difficulty line left/right (or enter) changes it
        if (menuIndex == 1 && (left || right || enter)) {
            int d = static_cast<int>(difficulty);
            d = (d + (left ? 2 : 1)) % 3;
            difficulty = static_cast<Difficulty>(d);
            return;
        }
        if (enter) {
            if (menuIndex == 0) {
                applyDifficulty();
                setState(LabState::Intro);
            }
            if (menuIndex == 2) setState(LabState::Controls);
            if (menuIndex == 3) close();
        }
        return;
    }
    if (state == LabState::Controls) {
        if (key == Qt::Key_Escape || enter) setState(LabState::Title);
        return;
    }
    if (state == LabState::Intro) {
        if (enter) setState(LabState::Playing);
        return;
    }
    if (state == LabState::Paused) {
        if (key == Qt::Key_Escape || key == Qt::Key_P) setState(LabState::Playing);
        if (key == Qt::Key_Q) close();
        return;
    }
    if (state == LabState::GameOver) {
        if (stateTick < 60) return;   // so you don't skip it by accident
        if (enter) {
            resetLevel();
            setState(LabState::Playing);
        }
        if (key == Qt::Key_Escape) {
            resetLevel();
            setState(LabState::Title);
        }
        return;
    }
    if (state == LabState::Complete) {
        if (enter && stateTick > 60) setState(LabState::Transition);
        return;
    }
    if (state != LabState::Playing) return;

    if (key == Qt::Key_Escape || key == Qt::Key_P) {
        setState(LabState::Paused);
        return;
    }

    if (key == Qt::Key_Space && searchTimer == 0) {
        // take a free shot from the pool (if all are flying, no shot)
        for (Shot &shot : shots) {
            if (!shot.active) {
                shot.active = true;
                shot.body->setPos(player->x() + 15, player->y() + 15);
                shot.body->show();
                shot.velocityX = 8 * facingDirection;
                shot.velocityY = 0;
                shootTimer = 15;
                audio.play(GameAudio::Effect::Shot);
                break;
            }
        }
    }

    if (key == Qt::Key_Shift) startDash();
    if (key == Qt::Key_E) pressE();
}


void MainWindow::keyReleaseEvent(QKeyEvent *event){
    if (event->isAutoRepeat())return;
    pressedKeys.remove(event->key());
}

// E does different things depending on what is close
void MainWindow::pressE()
{
    if (searchTimer > 0) return;

    if (exitDoor->isVisible() && isNear(exitDoor->sceneBoundingRect())) {
        int missing = 7 - int(inventory.collectedCount());
        if (inventory.isComplete()) setState(LabState::Complete);
        else showMessage("Te faltan " + QString::number(missing) + " piezas");
        return;
    }

    for (Door &door : doors) {
        if (isNear(door.body->sceneBoundingRect())) {
            bool canOpen = door.key == "" || (door.key == "red" && hasRedCard) || (door.key == "blue" && hasBlueCard);

            if (canOpen) {
                player->setPos(door.toX, door.toY);
                audio.play(GameAudio::Effect::Phase);
            }
            else showMessage(door.key == "red" ? "Necesitas la tarjeta roja" : "Necesitas la tarjeta azul");
            return;
        }
    }

    for (int i = 0; i < spots.size(); i++) {
        if (!spots[i].searched && isNear(spots[i].furniture->sceneBoundingRect())) {
            searchTimer = 50;   // almost a second, the drones keep moving
            searchingSpot = i;
            return;
        }
    }
}

void MainWindow::startDash()
{
    if (dashCooldown > 0 || searchTimer > 0) return;

    dashX = 0;
    dashY = 0;
    if (pressedKeys.contains(Qt::Key_W)) dashY -= 1;
    if (pressedKeys.contains(Qt::Key_S)) dashY += 1;
    if (pressedKeys.contains(Qt::Key_A)) dashX -= 1;
    if (pressedKeys.contains(Qt::Key_D)) dashX += 1;
    if (dashX == 0 && dashY == 0) dashX = facingDirection;

    dashTimer = 10;
    dashCooldown = 60;   // one dash per second
}

void MainWindow::updateGame(){
    stateTick++;
    if (state == LabState::Playing) updatePlaying();
    updateSparks();
    updateScreens();
}

void MainWindow::updatePlaying(){
    frames++;
    const int speed = 5;
    int moveX = 0;
    int moveY = 0;

    if (pressedKeys.contains(Qt::Key_W)) moveY -= speed;
    if (pressedKeys.contains(Qt::Key_S)) moveY += speed;
    if (pressedKeys.contains(Qt::Key_A)) moveX -= speed;
    if (pressedKeys.contains(Qt::Key_D)) moveX += speed;

    // dash: fast move for a moment
    if (dashCooldown > 0) dashCooldown--;
    if (dashTimer > 0) {
        dashTimer--;
        moveX = dashX * 14;
        moveY = dashY * 10;
        spawnSparks(player->sceneBoundingRect().center(), QColor(120, 220, 255), 1);
    }

    // can't move while searching
    if (searchTimer > 0) {
        moveX = 0;
        moveY = 0;
    }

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
    double shadowWidth = 50 * (0.7 + 0.3 * depth);
    double centerX = player->sceneBoundingRect().center().x();
    shadow->setRect(centerX - shadowWidth / 2, feet - 5, shadowWidth, 10);
    shadow->setZValue(feet - 1);

    // move the shots
    for (Shot &shot : shots) {
        if (!shot.active) continue;
        shot.body->moveBy(shot.velocityX, shot.velocityY);

        // a shot stuns the drone it hits
        bool hitDrone = false;
        for (LabDrone *drone : drones) {
            if (!drone->isStunned() && shot.body->collidesWithItem(drone->getBody())) {
                drone->stun();
                stunnedCount++;
                spawnSparks(drone->getBody()->sceneBoundingRect().center(), QColor(255, 240, 120), 18);
                audio.play(GameAudio::Effect::Explosion);
                hitDrone = true;
                break;
            }
        }

        if (!hitDrone) {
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
                    spawnSparks(shot.body->sceneBoundingRect().center(), QColor(255, 160, 60), 4);
                    break;
                }
            }
        }

        // delete it if it hit a drone, it's out or almost stopped
        bool outOfScene = !scene->sceneRect().intersects(shot.body->sceneBoundingRect());
        bool tooSlow = qAbs(shot.velocityX) < 1 && qAbs(shot.velocityY) < 1;

        if (hitDrone || outOfScene || tooSlow) removeShot(shot);
    }

    // drones, and if one sees him the others in the room come too
    bool seen = false;
    bool chasing = false;
    int myRoom = roomOf(player->x());
    // only the drones of his room move, the rest are not on screen
    for (LabDrone *drone : drones) {
        if (roomOf(drone->getStartX()) != myRoom) continue;
        drone->updatePosition(player);
        if (drone->canSee(player)) seen = true;
    }
    if (seen && labSettingsFor(difficulty).alarm) {
        for (LabDrone *drone : drones) {
            if (roomOf(drone->getStartX()) == myRoom) drone->alert();
        }
    }
    for (LabDrone *drone : drones) {
        if (drone->isChasing()) chasing = true;
    }
    if (chasing && !alarmOn) audio.play(GameAudio::Effect::Pulse);
    alarmOn = chasing;
    seenEffect->setEnabled(seen);
    updateSprite(moveX != 0 || moveY != 0);

    // if a drone touches him he loses a life
    // and he gets 2 seconds where nothing hurts him (also while dashing)
    if (hitCooldown > 0) {
        hitCooldown--;
        player->setVisible(hitCooldown % 10 < 5);   // blink
    } else if (dashTimer == 0) {
        for (LabDrone *drone : drones) {
            if (drone->touches(player)) {
                loseLife();
                break;
            }
        }
    }

    // searching a furniture
    if (searchTimer > 0) {
        searchTimer--;
        if (searchTimer == 0) {
            SearchSpot &spot = spots[searchingSpot];
            spot.searched = true;
            if (spot.part >= 0) {
                pickups[spot.part].body->show();
                spawnSparks(pickups[spot.part].body->sceneBoundingRect().center(), QColor(255, 220, 80), 20);
                showMessage("¡Encontraste algo!");
            } else {
                showMessage("Aqui no hay nada");
            }
            searchingSpot = -1;
        }
    }

    if (redCard->isVisible() && player->collidesWithItem(redCard)) {
        hasRedCard = true;
        redCard->hide();
        showMessage("¡Tienes la tarjeta roja!");
        spawnSparks(redCard->sceneBoundingRect().center(), QColor(255, 80, 80), 16);
        audio.play(GameAudio::Effect::Phase);
    }
    if (blueCard->isVisible() && player->collidesWithItem(blueCard)) {
        hasBlueCard = true;
        blueCard->hide();
        showMessage("¡Tienes la tarjeta azul!");
        spawnSparks(blueCard->sceneBoundingRect().center(), QColor(80, 140, 255), 16);
        audio.play(GameAudio::Effect::Phase);
    }

    for (Pickup &item : pickups) {
        if (item.body->isVisible() && player->collidesWithItem(item.body)) {
            item.body->hide();
            spawnSparks(item.body->sceneBoundingRect().center(), QColor(255, 220, 80), 20);
            audio.play(GameAudio::Effect::Phase);
            if (item.isUpgrade) {
                inventory.unlockUpgrade(item.upgrade);
                showMessage("Mejora: " + item.name);
            } else {
                inventory.collectPart(item.part);
                showMessage("Pieza: " + item.name + " (" + QString::number(inventory.collectedCount()) + "/7)");
            }
        }
    }

    // new room -> show its name
    if (myRoom != currentRoom && myRoom >= 0) {
        currentRoom = myRoom;
        roomBanner->setText(rooms[myRoom].name);
        bannerTimer = 120;
    }

    view->centerOn(player);
}

// everything that sits on the screen and not on the map
void MainWindow::updateScreens()
{
    if (state != LabState::Playing && state != LabState::Paused) view->centerOn(player);
    updateLight();
    updateHud();

    QRectF screen = screenRect();
    overlay->setRect(screen);
    double cx = screen.center().x();
    double top = screen.top();

    bool showOverlay = state != LabState::Playing;
    overlay->setVisible(showOverlay);
    overlayTitle->setVisible(showOverlay);
    overlaySub->setVisible(showOverlay);
    overlayText->setVisible(showOverlay);
    for (QGraphicsSimpleTextItem *item : menuItems) item->setVisible(state == LabState::Title);
    for (QGraphicsRectItem *stripe : titleFlag) stripe->setVisible(state == LabState::Title);
    if (!showOverlay) return;

    QString title, sub, text;
    int alpha = 190;

    if (state == LabState::Title) {
        title = "LIBERTAD-1";
        sub = "NIVEL 1  -  EL LABORATORIO";
        QString level = QString("DIFICULTAD: ") + labSettingsFor(difficulty).name;
        if (menuIndex == 1) level = "<  " + level + "  >";
        QStringList options = {"JUGAR", level, "CONTROLES", "SALIR"};
        for (int i = 0; i < menuItems.size(); i++) {
            bool selected = i == menuIndex;
            menuItems[i]->setText(selected && i != 1 ? "> " + options[i] + " <" : options[i]);
            menuItems[i]->setBrush(selected ? QColor(255, 210, 60) : QColor(200, 200, 210));
            menuItems[i]->setPos(cx - menuItems[i]->boundingRect().width() / 2, top + 310 + i * 45);
        }
        text = "Flechas para elegir, <- -> dificultad, ENTER para aceptar";
        // flag under the title: yellow is double
        titleFlag[0]->setRect(cx - 150, top + 250, 300, 12);
        titleFlag[1]->setRect(cx - 150, top + 262, 300, 6);
        titleFlag[2]->setRect(cx - 150, top + 268, 300, 6);
    }
    else if (state == LabState::Controls) {
        title = "CONTROLES";
        text = "W A S D        moverse\n"
               "ESPACIO        disparar (aturde a los drones)\n"
               "SHIFT          esquivar\n"
               "E              entrar / buscar / salir\n"
               "ESC            pausa\n\n"
               "[ESC] volver";
    }
    else if (state == LabState::Intro) {
        title = "MISION";
        QString full = "Laboratorio secreto, 3:17 AM.\n\n"
                       "El satelite Libertad-1 fue desarmado y sus 7 piezas\n"
                       "quedaron repartidas por todo el laboratorio.\n"
                       "Algunas estan escondidas dentro de los muebles.\n\n"
                       "Recuperalas y llega a la salida verde para lanzarlo.\n"
                       "Cuidado: si un dron te ve, da la alarma a los demas.\n\n"
                       "Tarjeta roja: Servidores y Bodega.   Tarjeta azul: Sala de pruebas.\n\n"
                       "[ENTER] comenzar";
        text = full.left(stateTick * 2);   // typewriter
    }
    else if (state == LabState::GameOver) {
        title = "GAME OVER";
        sub = "LOS DRONES TE ATRAPARON";
        text = "Piezas recogidas   " + QString::number(inventory.collectedCount()) + " / 7\n"
               "Tiempo             " + clock(frames) + "\n\n"
               "[ENTER] reintentar        [ESC] menu";
        alpha = qMin(200, stateTick * 6);
    }
    else if (state == LabState::Paused) {
        title = "PAUSA";
        text = "[ESC] seguir        [Q] salir del juego";
    }
    else if (state == LabState::Complete) {
        title = "LABORATORIO COMPLETADO";
        int upgrades = 0;
        if (inventory.hasUpgrade(PlayerUpgrade::Blaster)) upgrades++;
        if (inventory.hasUpgrade(PlayerUpgrade::Shield)) upgrades++;
        if (inventory.hasUpgrade(PlayerUpgrade::Booster)) upgrades++;
        text = "Tiempo             " + clock(frames) + "\n"
               "Dificultad         " + labSettingsFor(difficulty).name + "\n"
               "Vidas              " + QString::number(lives) + " / " + QString::number(labSettingsFor(difficulty).lives) + "\n"
               "Piezas             7 / 7\n"
               "Mejoras            " + QString::number(upgrades) + " / 3\n"
               "Drones aturdidos   " + QString::number(stunnedCount) + "\n\n"
               "[ENTER] despegar al nivel 2";
    }
    else if (state == LabState::Transition) {
        // fade to black and then level 2
        alpha = qMin(255, stateTick * 5);
        if (stateTick > 60) {
            title = "NIVEL 2";
            sub = "ORBITA";
        }
        if (stateTick == 160) {
            timer->stop();
            emit levelCompleted();
        }
    }

    overlay->setBrush(QColor(0, 0, 0, alpha));
    overlayTitle->setText(title);
    overlaySub->setText(sub);
    overlayText->setText(text);
    overlayTitle->setPos(cx - overlayTitle->boundingRect().width() / 2, top + 120);
    overlaySub->setPos(cx - overlaySub->boundingRect().width() / 2, top + 200);
    double textY = state == LabState::Title ? top + 515 : top + 250;
    overlayText->setPos(cx - overlayText->boundingRect().width() / 2, textY);
}

void MainWindow::updateHud()
{
    QRectF screen = screenRect();
    bool playing = state == LabState::Playing || state == LabState::Paused;
    hudText->setVisible(playing);
    messageText->setVisible(playing);
    roomBanner->setVisible(playing && bannerTimer > 0);
    hintText->setVisible(false);
    searchBar->setVisible(false);
    searchBarBack->setVisible(false);
    if (!playing) return;

    QString hearts;
    for (int i = 0; i < labSettingsFor(difficulty).lives; i++) hearts += (i < lives) ? "♥ " : "♡ ";
    QString cards;
    if (hasRedCard) cards += "  [ROJA]";
    if (hasBlueCard) cards += "  [AZUL]";
    QString hud = hearts + "   Piezas " + QString::number(inventory.collectedCount()) + "/7   " + clock(frames) + cards;
    if (hud != lastHud) {
        hudText->setText(hud);
        lastHud = hud;
    }
    hudText->setPos(screen.left() + 20, screen.top() + 14);

    messageText->setPos(screen.center().x() - messageText->boundingRect().width() / 2, screen.bottom() - 60);
    if (messageTimer > 0) {
        messageTimer--;
        if (messageTimer == 0) messageText->setText("");
    }

    if (bannerTimer > 0) {
        bannerTimer--;
        roomBanner->setOpacity(qMin(1.0, bannerTimer / 30.0));
        roomBanner->setPos(screen.center().x() - roomBanner->boundingRect().width() / 2, screen.top() + 60);
    }

    // [E] hint over his head
    QString hint;
    if (exitDoor->isVisible() && isNear(exitDoor->sceneBoundingRect())) hint = "[E] Salir";
    for (Door &door : doors) {
        if (isNear(door.body->sceneBoundingRect())) hint = "[E] Entrar";
    }
    for (SearchSpot &spot : spots) {
        if (!spot.searched && isNear(spot.furniture->sceneBoundingRect())) hint = "[E] Buscar";
    }
    QRectF body = player->sceneBoundingRect();
    if (hint != "" && searchTimer == 0 && state == LabState::Playing) {
        hintText->setText(hint);
        hintText->setPos(body.center().x() - hintText->boundingRect().width() / 2, body.top() - 75);
        hintText->setVisible(true);
    }

    // search progress bar
    if (searchTimer > 0) {
        double progress = 1.0 - searchTimer / 50.0;
        searchBarBack->setRect(body.center().x() - 30, body.top() - 65, 60, 8);
        searchBar->setRect(body.center().x() - 30, body.top() - 65, 60 * progress, 8);
        searchBarBack->setVisible(true);
        searchBar->setVisible(true);
    }
}

// dark lab: light around him, the edges take the color of the room (red with alarm)
void MainWindow::updateLight()
{
    QRectF screen = screenRect().adjusted(-50, -50, 50, 50);
    darkness->setRect(screen);

    QColor edge(5, 5, 15);
    int room = roomOf(player->x());
    if (room >= 0) edge = rooms[room].tint;
    if (alarmOn && state == LabState::Playing) {
        double pulse = (qSin(stateTick * 0.15) + 1) / 2;
        edge = QColor(80 + int(80 * pulse), 0, 0);
    }

    QPointF center = player->sceneBoundingRect().center();
    QRadialGradient light(center, 380);
    QColor clear = edge;
    clear.setAlpha(0);
    QColor mid = edge;
    mid.setAlpha(70);
    QColor dark = edge;
    dark.setAlpha(225);
    light.setColorAt(0.0, clear);
    light.setColorAt(0.35, clear);
    light.setColorAt(0.7, mid);
    light.setColorAt(1.0, dark);
    darkness->setBrush(QBrush(light));
}

void MainWindow::setState(LabState newState)
{
    state = newState;
    stateTick = 0;
    pressedKeys.clear();   // so nothing stays pressed between screens

    if (newState == LabState::Title || newState == LabState::Playing) music.play();
    if (newState == LabState::Paused) music.pause();
    if (newState == LabState::GameOver) {
        music.stop();
        audio.play(GameAudio::Effect::Defeat);
    }
    if (newState == LabState::Complete) {
        music.stop();
        audio.play(GameAudio::Effect::Victory);
    }
}


void MainWindow::buildMap()
{
    // rooms (name and the color of the dark around)
    addRoom(0, 1600, "PASILLO", QColor(5, 8, 20));
    addRoom(2000, 800, "OFICINAS", QColor(25, 15, 5));
    addRoom(3200, 800, "SERVIDORES", QColor(0, 12, 35));
    addRoom(4400, 800, "BODEGA", QColor(30, 18, 0));
    addRoom(5600, 800, "SALA DE PRUEBAS", QColor(0, 25, 12));

    // colombian flags on the walls, Libertad-1 was the first colombian satellite
    addFlag(560, 120, 90);
    addFlag(1320, 120, 90);
    addFlag(2450, 110, 80);
    addFlag(3420, 100, 70);
    addFlag(4700, 110, 80);
    addFlag(5950, 90, 110);

    // furniture (name, x, floor y)
    addFurniture("crate", 150, 380);   // pasillo
    addFurniture("arm", 450, 400);
    QGraphicsRectItem *hallBoxes = addFurniture("boxes", 1250, 560);

    QGraphicsRectItem *desk1 = addFurniture("desk", 2150, 360);   // oficinas
    addFurniture("desk", 2380, 580);
    QGraphicsRectItem *cabinet = addFurniture("cabinet", 2700, 360);

    addFurniture("server", 3350, 345);   // servidores
    QGraphicsRectItem *server2 = addFurniture("server", 3600, 345);
    addFurniture("server", 3850, 345);
    QGraphicsRectItem *console1 = addFurniture("console", 3380, 590);

    QGraphicsRectItem *crate1 = addFurniture("crate", 4750, 570);   // bodega
    QGraphicsRectItem *boxes2 = addFurniture("boxes", 5050, 400);
    addFurniture("crate", 5080, 590);

    QGraphicsRectItem *labtable = addFurniture("labtable", 5750, 590);   // sala de pruebas
    addFurniture("console", 5880, 330);
    addFurniture("arm", 6120, 380);

    // hallway doors
    addDoor(300, 2100, 450, "");   // oficinas
    addDoor(700, 3300, 450, "red");   // servidores
    addDoor(1100, 4500, 450, "red");   // bodega
    addDoor(1500, 5700, 450, "blue");   // sala de pruebas

    // doors back to the hallway
    addDoor(2040, 300, 330, "");
    addDoor(3240, 700, 330, "");
    addDoor(4440, 1100, 330, "");
    addDoor(5640, 1500, 330, "");

    for (QGraphicsRectItem *wall : walls) wall->setBrush(QColor(40, 40, 60));

    drones.append(new LabDrone(scene, 300, 330, 200, 600));   // pasillo
    drones.append(new LabDrone(scene, 2300, 400, 2100, 2700));   // oficinas
    drones.append(new LabDrone(scene, 3300, 350, 3250, 3700));   // servidores
    drones.append(new LabDrone(scene, 3600, 500, 3400, 3950));   // servidores
    drones.append(new LabDrone(scene, 4700, 450, 4450, 5150));   // bodega
    drones.append(new LabDrone(scene, 5800, 350, 5650, 6250));   // sala de pruebas

    // cards
    redCard = addImage(":/sprites/item_card_red.png", 2600, 450, 44);
    redCard->setZValue(860);
    blueCard = addImage(":/sprites/item_card_blue.png", 5000, 500, 44);
    blueCard->setZValue(860);

    // satellite parts on the floor
    addPart(900, 480, SatellitePart::Structure, "Estructura", "structure");
    addPart(3800, 520, SatellitePart::GuidanceSystem, "Guiado", "guidance");
    addPart(4900, 420, SatellitePart::ThermalSystem, "Sistema termico", "thermal");
    addPart(5900, 400, SatellitePart::PropulsionSystem, "Propulsion", "propulsion");

    // parts hidden in furniture, you have to search
    addHiddenPart(desk1, SatellitePart::OnboardComputer, "Computadora de a bordo", "computer");
    addHiddenPart(server2, SatellitePart::CommunicationSystem, "Comunicaciones", "comms");
    addHiddenPart(crate1, SatellitePart::PowerSystem, "Energia", "power");

    // furniture with nothing inside, just to make you look
    for (QGraphicsRectItem *empty : {hallBoxes, cabinet, console1, boxes2, labtable}) {
        spots.append({empty, -1, false});
    }

    // upgrades for level 2
    addUpgrade(3600, 450, PlayerUpgrade::Blaster, "Blaster");
    addUpgrade(4600, 530, PlayerUpgrade::Shield, "Escudo");
    addUpgrade(6050, 520, PlayerUpgrade::Booster, "Booster");

    // exit
    exitDoor = addImage(":/sprites/tile_door_exit.png", 6290, floorTop - 120, 120);

    // the dark goes over the map but under the drones and the items
    darkness = scene->addRect(0, 0, 10, 10);
    darkness->setPen(Qt::NoPen);
    darkness->setZValue(850);
}

void MainWindow::buildScreens()
{
    // pools: everything is created once here
    for (int i = 0; i < 20; i++) {
        Shot shot;
        shot.body = scene->addEllipse(0, 0, 10, 10, Qt::NoPen, QColor(120, 220, 255));
        shot.body->setZValue(900);
        shot.body->hide();
        shot.velocityX = 0;
        shot.velocityY = 0;
        shot.active = false;
        shots.append(shot);
    }
    for (int i = 0; i < 150; i++) {
        Spark spark;
        spark.dot = scene->addEllipse(0, 0, 5, 5, Qt::NoPen, Qt::white);
        spark.dot->setZValue(1200);
        spark.dot->hide();
        spark.vx = 0;
        spark.vy = 0;
        spark.life = 0;
        sparks.append(spark);
    }

    hudText = makeText(20, true);
    messageText = makeText(22, true);
    messageText->setBrush(QColor(255, 230, 120));
    hintText = makeText(16, true);
    roomBanner = makeText(34, true);
    roomBanner->setBrush(QColor(220, 230, 255));

    searchBarBack = scene->addRect(0, 0, 60, 8, Qt::NoPen, QColor(0, 0, 0, 160));
    searchBarBack->setZValue(1500);
    searchBar = scene->addRect(0, 0, 0, 8, Qt::NoPen, QColor(255, 210, 60));
    searchBar->setZValue(1501);

    overlay = scene->addRect(0, 0, 10, 10, Qt::NoPen, QColor(0, 0, 0, 190));
    overlay->setZValue(2000);
    overlayTitle = makeText(64, true);
    overlayTitle->setBrush(QColor(255, 210, 60));
    overlaySub = makeText(22, true);
    overlaySub->setBrush(QColor(150, 200, 255));
    overlayText = makeText(20, false);
    for (int i = 0; i < 4; i++) menuItems.append(makeText(30, true));
    for (QColor color : {QColor(252, 209, 22), QColor(0, 56, 147), QColor(206, 17, 38)}) {
        QGraphicsRectItem *stripe = scene->addRect(0, 0, 10, 10, Qt::NoPen, color);
        stripe->setZValue(2001);
        titleFlag.append(stripe);
    }
    for (QGraphicsSimpleTextItem *item : {overlayTitle, overlaySub, overlayText}) item->setZValue(2001);
    for (QGraphicsSimpleTextItem *item : menuItems) item->setZValue(2001);
}

QGraphicsSimpleTextItem *MainWindow::makeText(int pixelSize, bool bold)
{
    QGraphicsSimpleTextItem *text = scene->addSimpleText("");
    QFont font("Consolas");
    font.setPixelSize(pixelSize);
    font.setBold(bold);
    text->setFont(font);
    text->setBrush(Qt::white);
    text->setZValue(1500);
    return text;
}

void MainWindow::addRoom(int x, int width, QString name, QColor tint)
{
    rooms.append({x, width, name, tint});

    // QBrush repeats the image by itself
    QGraphicsRectItem *backWall = scene->addRect(x, 0, width, floorTop);
    backWall->setBrush(QBrush(loadSprite(":/sprites/tile_wall.png")));
    backWall->setPen(Qt::NoPen);
    QGraphicsRectItem *floor = scene->addRect(x, floorTop, width, floorBottom - floorTop);
    floor->setBrush(QBrush(loadSprite(":/sprites/tile_floor.png")));
    floor->setPen(Qt::NoPen);
    // side walls
    walls.append(scene->addRect(x - 20, floorTop, 20, floorBottom - floorTop));
    walls.append(scene->addRect(x + width, floorTop, 20, floorBottom - floorTop));
}

void MainWindow::addDoor(int x, int toX, int toY, QString key)
{
    Door door;
    door.body = scene->addRect(x, floorTop - 120, 90, 120);
    door.toX = toX;
    door.toY = toY;
    door.key = key;

    QString file = ":/sprites/tile_door.png";
    if (key == "red") file = ":/sprites/tile_door_red.png";
    else if (key == "blue") file = ":/sprites/tile_door_blue.png";
    door.body->setPen(Qt::NoPen);
    QPixmap image = loadSprite(file).scaled(90, 120, Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    QGraphicsPixmapItem *picture = new QGraphicsPixmapItem(image, door.body);
    picture->setPos(x, floorTop - 120);
    doors.append(door);
}

void MainWindow::showMessage(QString text)
{
    messageText->setText(text);
    messageTimer = 120;   // about 2 seconds
}

int MainWindow::addPart(int x, int y, SatellitePart part, QString name, QString icon)
{
    Pickup item;
    item.body = addImage(":/sprites/item_" + icon + ".png", x, y, 44);
    item.body->setZValue(860);   // over the dark so they shine
    item.name = name;
    item.isUpgrade = false;
    item.part = part;
    item.upgrade = PlayerUpgrade::Total;
    pickups.append(item);
    return pickups.size() - 1;
}

// the part appears in front of the furniture after searching it
void MainWindow::addHiddenPart(QGraphicsRectItem *furniture, SatellitePart part, QString name, QString icon)
{
    QRectF f = furniture->sceneBoundingRect();
    int index = addPart(f.center().x() - 22, f.bottom() - 30, part, name, icon);
    pickups[index].body->hide();
    spots.append({furniture, index, false});
}

void MainWindow::addUpgrade(int x, int y, PlayerUpgrade upgrade, QString name)
{
    // same icons as level 2
    QString icon = "blaster";
    if (upgrade == PlayerUpgrade::Shield) icon = "shield";
    if (upgrade == PlayerUpgrade::Booster) icon = "booster";

    Pickup item;
    item.body = addImage(":/sprites/icon_" + icon + ".png", x, y, 44);
    item.body->setZValue(860);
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
    searchTimer = 0;
    dashTimer = 0;
    for (LabDrone *drone : drones) drone->reset();
    audio.play(GameAudio::Effect::Hit);

    if (lives > 0) {
        showMessage("¡Te atrapo un dron! Te quedan " + QString::number(lives) + " vidas");
        return;
    }

    setState(LabState::GameOver);
}

// drones and lives follow the chosen difficulty
void MainWindow::applyDifficulty()
{
    const LabSettings &settings = labSettingsFor(difficulty);
    for (LabDrone *drone : drones) drone->setDifficulty(settings);
    lives = settings.lives;
}

// game over, start again
void MainWindow::resetLevel()
{
    player->setPos(100, 450);
    player->setVisible(true);
    hitCooldown = 0;
    for (LabDrone *drone : drones) drone->reset();
    for (Shot &shot : shots) removeShot(shot);
    messageText->setText("");
    messageTimer = 0;
    alarmOn = false;
    lives = labSettingsFor(difficulty).lives;
    frames = 0;
    stunnedCount = 0;
    inventory.reset();
    hasRedCard = false;
    hasBlueCard = false;
    redCard->show();
    blueCard->show();
    for (Pickup &item : pickups) item.body->show();
    for (SearchSpot &spot : spots) {
        spot.searched = false;
        if (spot.part >= 0) pickups[spot.part].body->hide();
    }
}

// changes the image depending on what he's doing
void MainWindow::updateSprite(bool moving)
{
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
    int frame = row * 4 + col;
    if (frame != currentFrame) {   // only change it when it's a different one
        playerSprite->setPixmap(playerFrames[frame]);
        currentFrame = frame;
    }

    // flip it if he looks left
    if (facingDirection == -1) playerSprite->setTransform(QTransform().translate(32, 0).scale(-1, 1).translate(-32, 0));
    else playerSprite->setTransform(QTransform());
}

QGraphicsRectItem *MainWindow::addFurniture(QString name, int x, int feetY)
{
    QPixmap image = loadSprite(":/sprites/lab_" + name + ".png");
    image = image.scaled(image.width() * 0.7, image.height() * 0.7, Qt::KeepAspectRatio, Qt::SmoothTransformation);   // they were too big
    QGraphicsRectItem *box = scene->addRect(x, feetY - image.height(), image.width(), image.height());
    box->setPen(Qt::NoPen);
    QGraphicsPixmapItem *sprite = new QGraphicsPixmapItem(image, box);
    sprite->setPos(x, feetY - image.height());
    box->setZValue(feetY);
    obstacles.append(box);
    return box;
}

// invisible square with the image on top
QGraphicsRectItem *MainWindow::addImage(QString file, int x, int y, int size)
{
    QPixmap image = loadSprite(file);
    if (size > 0) image = image.scaled(size, size, Qt::KeepAspectRatio, Qt::SmoothTransformation);

    QGraphicsRectItem *box = scene->addRect(x, y, image.width(), image.height());
    box->setPen(Qt::NoPen);
    QGraphicsPixmapItem *picture = new QGraphicsPixmapItem(image, box);
    picture->setPos(x, y);
    return box;
}

// sparks also come from a pool: dead ones (life 0) get reused
void MainWindow::spawnSparks(QPointF where, QColor color, int count)
{
    for (Spark &spark : sparks) {
        if (count == 0) break;
        if (spark.life > 0) continue;
        spark.dot->setBrush(color);
        spark.dot->setPos(where);
        spark.dot->show();
        spark.vx = QRandomGenerator::global()->bounded(-30, 31) / 10.0;
        spark.vy = QRandomGenerator::global()->bounded(-40, 11) / 10.0;
        spark.life = 30;
        count--;
    }
}

void MainWindow::updateSparks()
{
    for (Spark &spark : sparks) {
        if (spark.life <= 0) continue;
        spark.dot->moveBy(spark.vx, spark.vy);
        spark.vy += 0.15;   // a bit of gravity
        spark.life--;
        spark.dot->setOpacity(spark.life / 30.0);
        if (spark.life == 0) spark.dot->hide();
    }
}

void MainWindow::removeShot(Shot &shot)
{
    shot.active = false;
    shot.body->hide();
}

int MainWindow::roomOf(double x)
{
    for (int i = 0; i < rooms.size(); i++) {
        if (x >= rooms[i].x - 40 && x <= rooms[i].x + rooms[i].width + 40) return i;
    }
    return -1;
}

// true if his feet are close to the bottom of that thing
bool MainWindow::isNear(QRectF area)
{
    QRectF body = player->sceneBoundingRect();
    QRectF feetBox(body.left(), body.bottom() - 10, body.width(), 10);
    QRectF front(area.left() - 20, area.bottom() - 40, area.width() + 40, 70);
    return feetBox.intersects(front);
}

QRectF MainWindow::screenRect()
{
    return view->mapToScene(view->viewport()->rect()).boundingRect();
}

QString MainWindow::clock(int totalFrames)
{
    int seconds = totalFrames / 60;
    return QString("%1:%2").arg(seconds / 60, 2, 10, QChar('0')).arg(seconds % 60, 2, 10, QChar('0'));
}

// flag of Colombia: yellow half, then blue and red
void MainWindow::addFlag(int x, int y, int width)
{
    int height = width * 2 / 3;
    scene->addRect(x - 4, y - 6, 3, height + 30, Qt::NoPen, QColor(160, 160, 170));   // pole
    scene->addRect(x, y, width, height / 2, Qt::NoPen, QColor(252, 209, 22));
    scene->addRect(x, y + height / 2, width, height / 4, Qt::NoPen, QColor(0, 56, 147));
    scene->addRect(x, y + height * 3 / 4, width, height / 4, Qt::NoPen, QColor(206, 17, 38));
}
