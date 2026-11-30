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
#include <QGraphicsSimpleTextItem>
#include <QGraphicsPixmapItem>
#include <QGraphicsColorizeEffect>
#include <QPixmap>
#include "entities/labdrone.h"
#include "entities/door.h"
#include "entities/pickup.h"
#include "audio/gameaudio.h"
#include <QMediaPlayer>
#include <QAudioOutput>

struct Shot {
    QGraphicsEllipseItem *body;
    double velocityX;
    double velocityY;
    bool active;   // shots are reused, not created and deleted every time
};

// furniture you can search with E (part = -1 means there's nothing)
struct SearchSpot {
    QGraphicsRectItem *furniture;
    int part;
    bool searched;
};

// little dots for effects
struct Spark {
    QGraphicsEllipseItem *dot;
    double vx;
    double vy;
    int life;
};

struct Room {
    int x;
    int width;
    QString name;
    QColor tint;
};

enum class LabState { Title, Controls, Intro, Playing, Paused, GameOver, Complete, Transition };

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
    QList<QPixmap> playerFrames;   // cut once at the start, not every frame
    int currentFrame = -1;
    QGraphicsColorizeEffect *seenEffect;
    int animTick = 0;
    int shootTimer = 0;
    QList<QGraphicsRectItem*> walls;
    QList<Door> doors;
    bool hasRedCard = false;
    bool hasBlueCard = false;
    QGraphicsRectItem *redCard;
    QGraphicsRectItem *blueCard;
    int messageTimer = 0;
    Inventory &inventory;   // shared with level 2
    QList<Pickup> pickups;
    QGraphicsRectItem *exitDoor;

    // menus and screens
    LabState state = LabState::Title;
    int menuIndex = 0;
    Difficulty difficulty = Difficulty::Normal;
    int stateTick = 0;
    QGraphicsRectItem *overlay;
    QGraphicsSimpleTextItem *overlayTitle;
    QGraphicsSimpleTextItem *overlaySub;
    QGraphicsSimpleTextItem *overlayText;
    QList<QGraphicsSimpleTextItem*> menuItems;
    QList<QGraphicsRectItem*> titleFlag;   // colombian stripes under the title

    // hud
    QGraphicsSimpleTextItem *hudText;
    QString lastHud;   // only redraw the text when it changes
    QGraphicsSimpleTextItem *messageText;
    QGraphicsSimpleTextItem *hintText;
    QGraphicsSimpleTextItem *roomBanner;
    int bannerTimer = 0;
    int frames = 0;   // play time
    int stunnedCount = 0;

    // light and rooms
    QGraphicsRectItem *darkness;
    QList<Room> rooms;
    int currentRoom = -1;
    bool alarmOn = false;

    // dash
    int dashTimer = 0;
    int dashCooldown = 0;
    double dashX = 0;
    double dashY = 0;

    // searching furniture
    QList<SearchSpot> spots;
    int searchTimer = 0;
    int searchingSpot = -1;
    QGraphicsRectItem *searchBarBack;
    QGraphicsRectItem *searchBar;

    QList<Spark> sparks;
    GameAudio audio;   // camilo's sounds
    QAudioOutput musicOutput;
    QMediaPlayer music;   // our own music for the lab

signals:
    void levelCompleted();
private slots:
    void updateGame();
private:
    void buildMap();
    void buildScreens();
    void addRoom(int x, int width, QString name, QColor tint);
    void addDoor(int x, int toX, int toY, QString key);
    void showMessage(QString text);
    void loseLife();
    void resetLevel();
    void applyDifficulty();
    void updateSprite(bool moving);
    int addPart(int x, int y, SatellitePart part, QString name, QString icon);
    void addHiddenPart(QGraphicsRectItem *furniture, SatellitePart part, QString name, QString icon);
    QGraphicsRectItem *addImage(QString file, int x, int y, int size);
    void addUpgrade(int x, int y, PlayerUpgrade upgrade, QString name);
    QGraphicsRectItem *addFurniture(QString name, int x, int feetY);
    QGraphicsSimpleTextItem *makeText(int pixelSize, bool bold);
    void spawnSparks(QPointF where, QColor color, int count);
    void removeShot(Shot &shot);
    void addFlag(int x, int y, int width);
    void updateSparks();
    void updatePlaying();
    void updateScreens();
    void updateHud();
    void updateLight();
    void setState(LabState newState);
    void pressE();
    void startDash();
    int roomOf(double x);
    bool isNear(QRectF area);
    QRectF screenRect();
    QString clock(int totalFrames);
public:
    MainWindow(Inventory &playerInventory, QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
};
#endif // MAINWINDOW_H
