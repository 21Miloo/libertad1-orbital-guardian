#ifndef ORBITWINDOW_H
#define ORBITWINDOW_H

#include <QMainWindow>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QGraphicsEllipseItem>
#include <QGraphicsPolygonItem>
#include <QGraphicsPathItem>
#include <QGraphicsRectItem>
#include <QGraphicsSimpleTextItem>
#include <QPainterPath>
#include <QTimer>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QColor>

#include <array>
#include <memory>
#include <vector>

#include "core/orbitalphysics.h"
#include "core/constants.h"
#include "core/difficulty.h"
#include "core/inventory.h"
#include "core/phases.h"
#include "core/matchstats.h"
#include "core/recordbook.h"
#include "objects/projectile.h"
#include "objects/debris.h"
#include "objects/drone.h"
#include "objects/sonicpulse.h"
#include "agent/soundwaveagent.h"
#include "agent/soundwavememory.h"
#include "audio/gameaudio.h"
#include "graphics/spacebackdrop.h"
#include "graphics/spritelibrary.h"
#include "graphics/explosionpool.h"
#include "graphics/resultspanel.h"



class OrbitWindow : public QMainWindow{

    Q_OBJECT

private:

    static constexpr double ORBIT_RADIUS = 300.0; // px
    static constexpr double ORBIT_PERIOD = 20.0; // segundos por vuelta
    static constexpr double EARTH_RADIUS = 80.0; // px
    static constexpr double SATELLITE_RADIUS = 8.0; // px
    static constexpr double SHIP_ORBIT_RADIUS = 200.0; // px, órbita inicial de la nave
    static constexpr double SHIP_ROTATION_SPEED = 180.0; // grados por segundo
    static constexpr double SHIP_THRUST = 40.0;          // px/s², menor que la gravedad a 200 px (~67)

    // Predicción de trayectoria: 120 pasos de 1/30 s = 4 s hacia adelante,
    // suficiente para ver hacia dónde va la nave sin llenar la pantalla
    static constexpr int PREDICTION_STEPS = 120;
    static constexpr double PREDICTION_DT = 1.0 / 30.0;  // s

    // Centro de la Tierra = centro de la ventana
    static constexpr double EARTH_X = config::WINDOW_WIDTH / 2.0;
    static constexpr double EARTH_Y = config::WINDOW_HEIGHT / 2.0;

    // Disparos
    static constexpr int MAX_PROJECTILES = 64;           // tamaño del pool; cubre el disparo doble
    static constexpr double FIRE_COOLDOWN = 0.2;         // s entre disparos (5 por segundo)

    // Basura espacial
    static constexpr int MAX_DEBRIS = 12;                 // tamaño del pool
    static constexpr double DEBRIS_MIN_ORBIT = 240.0;     // px, cerca de la órbita del satélite
    static constexpr double DEBRIS_MAX_ORBIT = 360.0;     // px
    static constexpr double SAFE_SPAWN_DISTANCE = 150.0;  // px, no aparecer encima del satélite

    // Mejoras de Bumblebee (vienen del inventario del nivel 1)
    static constexpr double BLASTER_FIRE_COOLDOWN = 0.16; // s; dos balas por ráfaga
    static constexpr double BLASTER_SPREAD = 6.0;         // grados a cada lado
    static constexpr double BOOSTER_THRUST = 80.0;        // px/s²; supera la gravedad a 200 px (~67)
    static constexpr double SHIELD_RADIUS = 21.0;         // px; envuelve el sprite de la nave
    static constexpr double SHIELD_RECHARGE = 15.0;       // s

    // Drones: su comportamiento lo define la dificultad
    static constexpr int MAX_DRONES = 6;                  // tamaño del pool

    // Victoria por tiempo
    static constexpr double TRANSMISSION_TIME = 90.0;     // s
    static constexpr double TRANSMISSION_BAR_WIDTH = 300.0; // px

    // Cinemática de victoria (s desde que se completa la transmisión)
    static constexpr double CLEAR_END = 1.5;        // drones, basura y Soundwave se retiran
    static constexpr double SIGNAL_START = 3.5;     // el satélite transmite
    static constexpr int SIGNAL_RINGS = 4;
    static constexpr double RING_INTERVAL = 0.5;
    static constexpr double RING_LIFE = 1.5;
    static constexpr double CAMERA_END = 7.0;       // cámara de vuelta: aparece el título
    static constexpr double TITLE_FADE = 0.6;
    static constexpr double TYPE_SPEED = 45.0;      // caracteres/s del dato de Libertad 1

    // Fases: el aviso se lee antes de que llegue el primer pulso
    static constexpr double BANNER_TIME = 2.8;      // s en pantalla
    static constexpr double BANNER_FADE = 0.6;      // s de salida

    // Sacudida de cámara: el golpe se siente antes de leerse en la trayectoria
    static constexpr double SHAKE_TIME = 0.35;      // s
    static constexpr double SHAKE_AMPLITUDE = 8.0;  // px al inicio; decae lineal a 0

    // Resultados: debajo del dato de Libertad 1 al ganar, pegados al título al perder
    static constexpr double RESULTS_Y_VICTORY = 385.0;   // px
    static constexpr double RESULTS_Y_DEFEAT = 290.0;
    static constexpr double HINT_GAP = 15.0;

    // Vida y choques
    static constexpr double SHIP_RADIUS = 9.0;            // px, círculo que envuelve el triángulo
    static constexpr int SATELLITE_MAX_HEALTH = 5;
    static constexpr int SHIP_MAX_HEALTH = 3;


    // Antes que todo lo que dibuja: los pools la reciben en el constructor
    SpriteLibrary sprites;

    QGraphicsScene *scene;
    std::unique_ptr<SpaceBackdrop> backdrop;  // necesita la escena: se crea en el constructor
    std::unique_ptr<ExplosionPool> explosions;
    std::unique_ptr<SonicPulse> pulse;
    std::unique_ptr<ResultsPanel> results;

    // Sprites hijos de los ítems lógicos; nullptr = forma vectorial (fallback)
    QGraphicsPixmapItem *shipSprite = nullptr;
    QGraphicsPixmapItem *satelliteSprite = nullptr;
    QGraphicsPixmapItem *earthSprite = nullptr;
    static constexpr double COLOMBIA_X = -1.0;   // px desde el centro, medido sobre earth.png
    static constexpr double COLOMBIA_Y = -17.0;
    double signalReach = 0.0;   // px del satélite a Colombia; fijo durante la cinemática
    int shipFrame = 0;          // dirty check de la llama
    double flameTime = 0.0;     // s; reloj del parpadeo
    static constexpr double FLAME_FLICKER = 0.08;  // s entre llama corta y larga
    std::array<QGraphicsPixmapItem*, 3> upgradeIcons{};  // Blaster, Shield, Booster
    QGraphicsView *view;
    QGraphicsEllipseItem *earth;
    QGraphicsEllipseItem *satellite;
    QGraphicsPolygonItem *ship;
    QGraphicsEllipseItem *shieldItem;     // hijo de la nave: la sigue sin setPos propio
    QGraphicsPolygonItem *soundwaveItem;  // dibujo de Soundwave
    QGraphicsPathItem *trajectory;  // línea de predicción de la nave
    QPainterPath trajectoryPath;    // se reutiliza cada frame: clear() conserva la memoria

    // Solo lectura: el nivel 2 consulta, el nivel 1 es el dueño
    const Inventory &inventory;

    // Mejoras resueltas una vez por partida: el hot path lee valores, no consulta el inventario
    double shipThrust = SHIP_THRUST;
    double fireInterval = FIRE_COOLDOWN;
    bool doubleShot = false;
    bool hasShield = false;
    bool shieldCharged = false;
    double shieldTimer = 0.0;   // s hasta recargar

    //traemos nuestra fisica de la orbita la cual incluye la clase vector tambien. Son atributos de la clase
    OrbitalPhysics physics;
    Vector2D satellitePosition;
    Vector2D satelliteVelocity;
    SoundwaveAgent soundwave; // agente inteligente: decide desde dónde atacar
    SoundwaveMemory memory;   // lo aprendido, entre sesiones
    RecordBook records;       // mejor puntaje por dificultad
    MatchStats stats;         // contadores de la partida en curso
    Difficulty currentDifficulty = Difficulty::Normal;
    Vector2D shipPosition;   // px
    Vector2D shipVelocity;   // px/s
    double shipAngle = 90.0; // grados; 0 = derecha, 90 = abajo (y crece hacia abajo)

    // Teclas de la nave. Solo son 3 y fijas: 3 bool en vez de un QSet
    // (sin heap ni hash, lectura directa)
    bool rotatingLeft = false;   // A
    bool rotatingRight = false;  // D
    bool thrusting = false;      // W
    bool firing = false;         // Espacio (mantener = disparo continuo)

    // Pools de objetos. Cada objeto se crea con new una sola vez al iniciar
    // (memoria dinámica, necesaria para el polimorfismo) y vive hasta que se
    // cierra la ventana. unique_ptr lo libera solo: sin delete a mano ni fugas.
    std::array<std::unique_ptr<Projectile>, MAX_PROJECTILES> projectiles;
    std::array<std::unique_ptr<Debris>, MAX_DEBRIS> debris;
    std::array<std::unique_ptr<Drone>, MAX_DRONES> drones;

    // Todos los objetos anteriores vistos como su clase base. No es dueño de nada:
    // sirve para moverlos, dibujarlos y revisarlos contra la Tierra en un solo
    // ciclo, sin importar de qué tipo sea cada uno (polimorfismo).
    std::vector<SpaceObject*> spaceObjects;

    double fireCooldown = 0.0;                   // s que faltan para poder volver a disparar
    double debrisInterval = PHASES[0].debrisInterval;  // s; lo cambia la fase
    double debrisTimer = PHASES[0].debrisInterval;     // s que faltan para la siguiente basura

    // Fase de la transmisión: índice en PHASES, avanza solo hacia adelante
    std::size_t phaseIndex = 0;
    double pulseTimer = 0.0;    // s hasta el próximo pulso
    double bannerTime = 0.0;    // s que le quedan al aviso; 0 = escondido
    double shakeTime = 0.0;     // s de sacudida restantes; 0 = cámara quieta
    QGraphicsSimpleTextItem *phaseBanner;
    QGraphicsSimpleTextItem *phaseHint;   // hijo del aviso: se desvanece con él

    int satelliteHealth = SATELLITE_MAX_HEALTH;
    int shipHealth = SHIP_MAX_HEALTH;

    // Máquina de estados: gobierna input y loop
    enum class GameState { Menu, Playing, Paused, Victory, Over };
    GameState state = GameState::Menu;

    // Cinemática: reutiliza los ítems del juego; solo estos son propios y se crean una vez
    double cinematicTime = 0.0;   // s
    int typedChars = -1;          // dirty check del texto que se va escribiendo
    QGraphicsEllipseItem *satelliteGlow;
    QGraphicsEllipseItem *colombiaSpot;
    QGraphicsRectItem *screenShade;  // velo bajo los textos finales y la pausa: legibilidad sobre la Tierra
    std::array<QGraphicsEllipseItem*, SIGNAL_RINGS> signalRings;
    std::vector<QGraphicsItem*> hudItems;  // se esconden con el zoom: escalarían con la escena

    // Apunta a la tabla constexpr: cambiar de dificultad no copia nada
    const DifficultySettings *difficulty = &settingsFor(Difficulty::Normal);

    double transmissionTime = 0.0;  // s
    int transmissionPercent = -1;   // caché del HUD; -1 invalida

    // HUD: una barrita por cada punto de vida. Se crean al iniciar y solo
    // cambian de color al recibir daño; no se crea ni se escribe texto por frame.
    std::array<QGraphicsRectItem*, SATELLITE_MAX_HEALTH> satelliteBars;
    std::array<QGraphicsRectItem*, SHIP_MAX_HEALTH> shipBars;
    // Memoria de Soundwave dibujada sobre su órbita: un arco por sector, más grueso
    // y brillante cuanto mejor le ha ido atacando desde ahí. La forma de cada arco
    // se calcula una sola vez; después solo cambia el lápiz (grosor y color), y
    // solo cuando el agente decide o aprende, no cada frame.
    std::array<QGraphicsPathItem*, SoundwaveAgent::SECTORS> memoryArcs;
    // HUD con dirty check: ~100 redibujos por partida, no por paso
    QGraphicsRectItem *transmissionFill;
    QGraphicsSimpleTextItem *transmissionLabel;
    QGraphicsSimpleTextItem *difficultyLabel;
    QGraphicsSimpleTextItem *upgradesLabel;

    // Panel padre: un hide() apaga el menú entero; Qt libera los hijos
    QGraphicsRectItem *menuPanel;
    static constexpr double MENU_OPTION_GAP = 34.0;  // px entre opciones
    std::array<QGraphicsSimpleTextItem*, 3> menuOptions{};
    QGraphicsRectItem *menuMarker;
    QGraphicsSimpleTextItem *menuDescription;
    QGraphicsSimpleTextItem *menuMemory;
    std::size_t selectedDifficulty = 1;  // Normal; se recuerda al volver al menú

    QGraphicsSimpleTextItem *gameOverTitle;
    QGraphicsSimpleTextItem *gameOverHint;
    QGraphicsSimpleTextItem *missionFact;  // dato real de Libertad 1: premio de la victoria
    QGraphicsSimpleTextItem *pauseLabel;

    GameAudio audio;

    // Bucle del juego. Por valor: sin heap, se destruyen con la ventana
    QTimer timer;              // despierta al juego cada TICK_MS
    QElapsedTimer clock;       // mide el tiempo real entre ticks
    double accumulator = 0.0;  // tiempo real pendiente de simular (s)

    void updateTrajectory();
    void fireProjectile();
    void launchProjectile(double angleDegrees);
    void applyUpgrades();
    void updateShield(double dt);
    void setShieldCharged(bool charged);
    void spawnDebris();
    void spawnDrone();
    void updateSpawners(double dt);
    void updateSoundwave(double dt);
    void checkCollisions();
    void damageSatellite(int amount = 1);
    void damageShip();
    void resetShip();
    void resetSatellite();
    void updateTransmission(double dt);
    void enterPhase(std::size_t index);
    void updatePulse(double dt);
    void updateBanner(double dt);
    void shake();
    void updateShake(double dt);
    void endGame(bool victory);
    void showResult(bool victory);
    void createCinematic();
    void startVictory();
    void updateVictory(double dt);
    void updateVictoryCamera(double t);
    void resetCinematic();
    void setHudVisible(bool visible);
    void updateShipFlame(double dt);
    void startGame(Difficulty chosen);
    void restartGame();
    void showMenu();
    void setPaused(bool paused);
    void releaseControls();
    void createHud();
    void createMenu();
    void selectDifficulty(std::size_t index);
    void updateHealthBars();
    void updateTransmissionHud();
    void syncSoundwaveItem();
    void createMemoryArcs();
    void updateMemoryArcs();

    static bool isInsideEarth(const Vector2D &position);
    static std::filesystem::path dataFile(const char *name);
    static bool circlesOverlap(const Vector2D &a, double radiusA,
                               const Vector2D &b, double radiusB);
    static double randomRange(double min, double max);
    static QColor colorForHealth(const QColor &healthy, int health, int maxHealth);

private slots:
    void updateGame();

protected:
    void keyPressEvent(QKeyEvent *event) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void changeEvent(QEvent *event) override;  // Alt+Tab: el release nunca llega

public:
    explicit OrbitWindow(const Inventory &playerInventory, QWidget *parent = nullptr);

};

#endif // ORBITWINDOW_H
