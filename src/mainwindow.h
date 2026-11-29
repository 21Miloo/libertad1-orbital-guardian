#ifndef MAINWINDOW_H
#define MAINWINDOW_H
#include <QMainWindow>
#include <QSet>
#include <QKeyEvent>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGraphicsRectItem>
#include <QTimer>
#include <QGraphicsEllipseItem>
#include <QGraphicsTextItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsColorizeEffect>
#include <QPixmap>
#include "entities/labdrone.h"
#include "entities/door.h"
#include "entities/pickup.h"
struct Shot {
    QGraphicsEllipseItem *body;
    double velocityX;
    double velocityY;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

private:
    QSet<int> pressedKeys;
    QGraphicsScene *scene;
    QGraphicsView *view;
    QGraphicsRectItem *player;
    QTimer *timer;
    QList<QGraphicsRectItem*> obstacles;
    QList<Shot> shots;
    int facingDirection = 1;   // 1 right, -1 left
    const double restitution = 0.2;   // e for the furniture
    const int floorTop = 300;
    const int floorBottom = 600;
    QGraphicsEllipseItem *shadow;
    QList<LabDrone*> drones;
    int lives = 3;
    int hitCooldown = 0;
    QGraphicsPixmapItem *playerSprite;
    QPixmap playerSheet;
    QGraphicsColorizeEffect *seenEffect;
    int animTick = 0;
    int shootTimer = 0;
    QGraphicsTextItem *hudText;
    QList<QGraphicsRectItem*> walls;
    QList<Door> doors;
    bool hasRedCard = false;
    bool hasBlueCard = false;
    QGraphicsRectItem *redCard;
    QGraphicsRectItem *blueCard;
    QGraphicsTextItem *messageText;
    int messageTimer = 0;
    Inventory &inventory;   // shared with level 2
    QList<Pickup> pickups;
    QGraphicsRectItem *exitDoor;
signals:
    void levelCompleted();
private slots:
    void updateGame();
    void buildMap();
    void addRoom(int x, int width);
    void addDoor(int x, int toX, int toY, QString key);
    void showMessage(QString text);
    void loseLife();
    void updateSprite(bool moving);
    void addPart(int x, int y, SatellitePart part, QString name, QString icon);
    QGraphicsRectItem *addImage(QString file, int x, int y, int size);
    void addUpgrade(int x, int y, PlayerUpgrade upgrade, QString name);
    void addFurniture(QString name, int x, int feetY);
public:
    MainWindow(Inventory &playerInventory, QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
};
#endif // MAINWINDOW_H
