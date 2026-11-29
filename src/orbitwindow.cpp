#include "orbitwindow.h"
#include "core/constants.h"

#include <QPainter>
#include <QPen>
#include <QtMath>
#include <QRandomGenerator>
#include <QFont>
#include <QRadialGradient>
#include <QLinearGradient>
#include <QTransform>
#include <QStandardPaths>
#include <algorithm>
#include <cmath>

// Colores que se usan en varias funciones. En un namespace sin nombre:
// solo existen dentro de este .cpp y se construyen una sola vez al arrancar.
namespace {
const QColor SATELLITE_COLOR(250, 200, 40);  // amarillo
const QColor SHIP_COLOR(220, 220, 230);      // gris claro
const QColor HUD_TEXT_COLOR(200, 200, 210);
const QColor BAR_EMPTY_COLOR(60, 60, 70);    // barrita de vida perdida
const QColor TRANSMISSION_COLOR(120, 200, 255);

const QString MISSION_FACT = QStringLiteral(
    "Libertad 1 fue el primer satélite colombiano: un CubeSat de 10 cm y 1 kg\n"
    "construido por la Universidad Sergio Arboleda y lanzado el 17 de abril\n"
    "de 2007 desde Baikonur, Kazajistán. Hoy su señal llegó a casa.");

// Guion de cámara como datos: retocar la cinemática es editar esta tabla
enum class Focus { Screen, Satellite, Midpoint };
struct CameraKey { double time; double zoom; Focus focus; };
constexpr std::array<CameraKey, 5> CAMERA_KEYS = {{
    { 0.0, 1.0, Focus::Screen },
    { 1.5, 1.0, Focus::Screen },     // espera el despeje
    { 3.5, 1.8, Focus::Satellite },  // acercamiento al satélite
    { 6.0, 1.3, Focus::Midpoint },   // abre para ver la señal llegar a la Tierra
    { 7.0, 1.0, Focus::Screen },     // vuelve al plano completo
}};

// Smoothstep: sale y llega con velocidad cero, sin tirones de cámara
double progress(double t, double start, double end)
{
    const double x = std::clamp((t - start) / (end - start), 0.0, 1.0);
    return x * x * (3.0 - 2.0 * x);
}
}

// Constructor
OrbitWindow::OrbitWindow(const Inventory &playerInventory, QWidget *parent): QMainWindow{parent},
              inventory(playerInventory),
              physics(Vector2D(config:: WINDOW_WIDTH / 2.0, config::WINDOW_HEIGHT / 2.0),
              OrbitalPhysics::gmForOrbit(ORBIT_RADIUS, ORBIT_PERIOD)),
              soundwave(Vector2D(EARTH_X, EARTH_Y), settingsFor(Difficulty::Normal).learningRate),
              memory(dataFile("soundwave_memory.txt")),
              records(dataFile("records.txt")) {

    scene = new QGraphicsScene(this);
    scene->setItemIndexMethod(QGraphicsScene::NoIndex); //Optimizamos procesamiento -> Sin Arbol BSP
    scene->setSceneRect(0, 0, config::WINDOW_WIDTH, config::WINDOW_HEIGHT); // Tamaño del mundo
    scene->setBackgroundBrush(Qt::black); // fondo de la escena negro
    backdrop = std::make_unique<SpaceBackdrop>(*scene);  // estrellas y Luna, 2.5D por parallax
    explosions = std::make_unique<ExplosionPool>(*scene, sprites);
    pulse = std::make_unique<SonicPulse>(*scene);

    // Centro de la tierra = es el centro de la escena
    const double centerX = config::WINDOW_WIDTH / 2.0;
    const double centerY = config::WINDOW_HEIGHT / 2.0;


    // Guia de la orbita (circulo punteado)
    QPen guidePen(QColor(255, 255, 255, 40)); // RGB. le damos un color blanco con transparencia
    guidePen.setStyle(Qt::DashLine); // Seteamos el estilo de la linea en punteado

    QGraphicsEllipseItem *guide = scene->addEllipse(
        -ORBIT_RADIUS, -ORBIT_RADIUS,            // esquina superior izquierda
        2 * ORBIT_RADIUS, 2 * ORBIT_RADIUS,      // ancho y alto = diámetro
        guidePen, Qt::NoBrush);                  // borde punteado, sin relleno
    guide->setPos(centerX, centerY);

    // --- Tierra ---
    earth = scene->addEllipse(-EARTH_RADIUS, -EARTH_RADIUS, 2 * EARTH_RADIUS, 2 * EARTH_RADIUS, Qt::NoPen, Qt::NoBrush);
    earth->setPos(centerX, centerY);

    // Volumen por iluminación: luz desde arriba a la izquierda, terminador oscuro abajo a la derecha.
    // El degradado vive en coordenadas del ítem: se calcula una vez, no por frame.
    QRadialGradient earthLight(QPointF(-EARTH_RADIUS * 0.35, -EARTH_RADIUS * 0.35), EARTH_RADIUS * 1.35);
    earthLight.setColorAt(0.0, QColor(110, 185, 245));
    earthLight.setColorAt(0.45, QColor(40, 110, 200));
    earthLight.setColorAt(0.85, QColor(15, 45, 110));
    earthLight.setColorAt(1.0, QColor(5, 15, 45));
    earth->setBrush(earthLight);

    // Atmósfera: halo que se desvanece hacia afuera, detrás de la Tierra
    const double atmosphere = EARTH_RADIUS + 12.0;
    QRadialGradient haze(QPointF(0, 0), atmosphere);
    haze.setColorAt(EARTH_RADIUS / atmosphere, QColor(110, 190, 255, 110));
    haze.setColorAt(1.0, QColor(110, 190, 255, 0));
    QGraphicsEllipseItem *halo = scene->addEllipse(-atmosphere, -atmosphere, 2 * atmosphere, 2 * atmosphere,
                                                   Qt::NoPen, haze);
    halo->setPos(centerX, centerY);
    halo->setZValue(-0.5);

    // Sprite del mapa + velo de terminador encima: la imagen viene plana, la noche la pone el juego
    // con la misma luz que la Luna y los sprites. Ambos hijos estáticos: costo cero por frame.
    earthSprite = sprites.attach(earth, Sprite::Earth);
    if (earthSprite) {
        QRadialGradient night(QPointF(-EARTH_RADIUS * 0.35, -EARTH_RADIUS * 0.35), EARTH_RADIUS * 1.45);
        night.setColorAt(0.55, QColor(0, 0, 20, 0));
        night.setColorAt(1.0, QColor(0, 0, 20, 170));
        QGraphicsEllipseItem *terminator = new QGraphicsEllipseItem(
            -EARTH_RADIUS, -EARTH_RADIUS, 2 * EARTH_RADIUS, 2 * EARTH_RADIUS, earth);
        terminator->setPen(Qt::NoPen);
        terminator->setBrush(night);
    }

    // --- Satelite ---
    satellite = scene->addEllipse(-SATELLITE_RADIUS, -SATELLITE_RADIUS, 2 * SATELLITE_RADIUS, 2 * SATELLITE_RADIUS, Qt::NoPen, SATELLITE_COLOR);
    satelliteSprite = sprites.attach(satellite, Sprite::Satellite);
    resetSatellite(); // estado inicial (la misma función se usa al reintentar)

    // --- Línea de predicción ---
    // Se crea antes que la nave y con Z menor para que quede dibujada debajo.
    QPen trajectoryPen(QColor(120, 200, 255, 150)); // azul claro semitransparente
    trajectoryPen.setWidthF(1.5);
    trajectoryPen.setStyle(Qt::DashLine);
    trajectory = scene->addPath(QPainterPath(), trajectoryPen, Qt::NoBrush);
    trajectory->setZValue(-1);
    trajectoryPath.reserve(PREDICTION_STEPS + 1); // reservar una sola vez: cero new por frame

    // --- Nave de Bumblebee ---
    // Triángulo centrado en el origen y apuntando a la derecha (ángulo 0).
    // Así setRotation lo gira sobre su centro.
    QPolygonF shipShape;
    shipShape << QPointF(12, 0) << QPointF(-8, -7) << QPointF(-8, 7);
    ship = scene->addPolygon(shipShape, Qt::NoPen, SHIP_COLOR);

    // Escudo: burbuja hija de la nave. Visible = cargado
    QPen shieldPen(QColor(120, 220, 255, 200));
    shieldPen.setWidthF(1.5);
    shieldItem = new QGraphicsEllipseItem(-SHIELD_RADIUS, -SHIELD_RADIUS,
                                          2 * SHIELD_RADIUS, 2 * SHIELD_RADIUS, ship);
    shieldItem->setPen(shieldPen);
    shieldItem->setBrush(QColor(120, 220, 255, 35));
    shieldItem->hide();

    shipSprite = sprites.attach(ship, Sprite::Ship);
    if (shipSprite) shipSprite->setZValue(-1.0);  // bajo su hermano el escudo: la burbuja va por encima
    resetShip(); // posición y velocidad iniciales (la misma función se usa al reaparecer)


    view = new QGraphicsView(scene, this);
    view->setFrameShape(QFrame::NoFrame);  // La vista sin borde
    view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff); // Quitamos las barras de desplazamiento de la vista.
    view->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff); //
    view->setFocusPolicy(Qt::NoFocus);  // sin foco la vista no se come las flechas para hacer scroll

    //Antialiasing
    view->setRenderHint(QPainter:: Antialiasing);
    view->setRenderHint(QPainter::SmoothPixmapTransform);  // sprites rotados sin dientes de sierra
    // El fondo se mueve cada frame: toda la pantalla cambia igual.
    // Repintar completo ahorra calcular la unión de regiones sucias.
    view->setViewportUpdateMode(QGraphicsView::FullViewportUpdate); //Cuesta procesamiento, hace que los objetos no se vean con bordes de escalera. perdemos un poco de eficiencia por calidad Visual

    setCentralWidget(view); // pone la vista como contenido de la ventan
    setFixedSize(config:: WINDOW_WIDTH, config::WINDOW_HEIGHT); // El jugador no puede cambiar el tamaño de la ventana
    setWindowTitle(QStringLiteral("Libertad-1 · Nivel 2: Órbita")); // texto de la barra del titulo

    // --- Pools de objetos ---
    // Cada objeto se crea con new (make_unique) una sola vez, aquí, escondido.
    // Durante el juego solo se activan y desactivan: cero new/delete por frame.
    spaceObjects.reserve(MAX_PROJECTILES + MAX_DEBRIS + MAX_DRONES);  // una sola reserva

    for (std::unique_ptr<Projectile> &projectile : projectiles) {
        projectile = std::make_unique<Projectile>(*scene);
        spaceObjects.push_back(projectile.get());
    }
    for (std::size_t i = 0; i < debris.size(); ++i) {
        debris[i] = std::make_unique<Debris>(*scene, sprites, static_cast<int>(i));  // variantes en rotación
        spaceObjects.push_back(debris[i].get());
    }
    for (std::unique_ptr<Drone> &drone : drones) {
        // El dron guarda una referencia a la posición del satélite: siempre ve
        // la posición actual sin que la ventana tenga que pasársela cada paso
        drone = std::make_unique<Drone>(*scene, satellitePosition, sprites);
        spaceObjects.push_back(drone.get());
    }

    // --- Memoria de Soundwave (arcos sobre su órbita) ---
    createMemoryArcs();

    // --- Soundwave ---
    // Hexágono alargado apuntando a la derecha (ángulo 0); se gira para mirar a la Tierra
    QPolygonF soundwaveShape;
    soundwaveShape << QPointF(18, 0) << QPointF(8, 12) << QPointF(-12, 12)
                   << QPointF(-18, 0) << QPointF(-12, -12) << QPointF(8, -12);
    soundwaveItem = scene->addPolygon(soundwaveShape, Qt::NoPen, QColor(110, 60, 180));
    soundwaveItem->setZValue(1);  // encima de la basura que pase por su órbita
    sprites.attach(soundwaveItem, Sprite::Soundwave);
    syncSoundwaveItem();

    createHud();
    results = std::make_unique<ResultsPanel>(*scene);
    createCinematic();
    memory.load();         // antes del menú: los arcos muestran lo que ya sabe
    records.load();
    createMenu();
    setHudVisible(false);  // el briefing ocupa la esquina del HUD
    applyUpgrades();     // HUD de mejoras visible ya desde el menú
    updateTrajectory();  // escena completa detrás del menú

    // Loop conectado pero detenido: arranca en startGame
    timer.setTimerType(Qt::PreciseTimer); // CoarseTimer puede atrasarse hasta un 5%
    connect(&timer, &QTimer::timeout, this, &OrbitWindow::updateGame);

    audio.playMenuMusic();
}


// Se llama en cada tick del timer.
// Paso fijo con acumulador: la física avanza al ritmo del tiempo real y siempre
// con pasos de DT, sin importar si el PC es lento o rápido.
void OrbitWindow::updateGame()
{
    // Tiempo real desde el último tick, en segundos (ns para no perder precisión)
    double elapsed = clock.nsecsElapsed() / 1e9;
    clock.restart();

    // Si el juego se congeló, no intentar recuperar todo de golpe
    if (elapsed > config::MAX_FRAME_TIME) {
        elapsed = config::MAX_FRAME_TIME;
    }

    // Mundo congelado: la cinemática solo anima, no simula
    if (state == GameState::Victory) {
        updateVictory(elapsed);
        explosions->update(elapsed);
        return;
    }

    accumulator += elapsed;
    while (accumulator >= config::DT) {
        physics.step(satellitePosition, satelliteVelocity, config::DT);

        // Rotación de la nave: en pantalla, ángulo positivo = sentido horario
        if (rotatingLeft)  shipAngle -= SHIP_ROTATION_SPEED * config::DT;
        if (rotatingRight) shipAngle += SHIP_ROTATION_SPEED * config::DT;

        // Empuje en la dirección a la que apunta la nave.
        // cos/sin solo se calculan si el motor está encendido.
        Vector2D thrust;
        if (thrusting) {
            const double radians = qDegreesToRadians(shipAngle);
            thrust = Vector2D(std::cos(radians), std::sin(radians)) * shipThrust;
        }

        physics.step(shipPosition, shipVelocity, config::DT, thrust);

        // Disparo continuo mientras se mantenga Espacio, con un tiempo mínimo entre tiros
        if (fireCooldown > 0.0) fireCooldown -= config::DT;
        if (firing && fireCooldown <= 0.0) {
            fireProjectile();
            fireCooldown = fireInterval;
        }

        updateShield(config::DT);

        updateSpawners(config::DT);
        updateSoundwave(config::DT);
        updatePulse(config::DT);

        // Un solo ciclo para todos: cada objeto se mueve a su manera
        // (proyectil, roca o dron) según la clase real a la que apunta
        for (SpaceObject *object : spaceObjects) {
            if (object->isActive()) object->update(config::DT, physics);
        }

        checkCollisions();

        // Derrota tiene prioridad sobre victoria en el mismo paso
        if (state == GameState::Playing) updateTransmission(config::DT);

        accumulator -= config::DT;

        if (state != GameState::Playing) break;
    }

    // Dibujar una sola vez por tick, con la posición final
    satellite->setPos(satellitePosition.x, satellitePosition.y);
    ship->setPos(shipPosition.x, shipPosition.y);
    ship->setRotation(shipAngle);

    for (SpaceObject *object : spaceObjects) {
        if (object->isActive()) object->syncGraphics();
    }

    syncSoundwaveItem();
    pulse->syncGraphics();
    updateBanner(elapsed);
    updateShake(elapsed);
    updateShipFlame(elapsed);
    explosions->update(elapsed);
    backdrop->follow(shipPosition - Vector2D(EARTH_X, EARTH_Y), elapsed);
    updateTrajectory();
}


// Motor apagado: frame 0. Encendido: alterna llama corta/larga para que se vea viva.
// setPixmap solo cuando cambia el frame (~12 veces/s con W, nunca sin W)
void OrbitWindow::updateShipFlame(double dt)
{
    if (!shipSprite) return;

    flameTime += dt;
    const int frame = !thrusting ? 0 : (static_cast<int>(flameTime / FLAME_FLICKER) % 2 == 0 ? 2 : 1);
    if (frame == shipFrame) return;

    shipFrame = frame;
    shipSprite->setPixmap(sprites.frame(Sprite::Ship, frame));
}


// +180°: siempre encara a la Tierra
void OrbitWindow::syncSoundwaveItem()
{
    const Vector2D soundwavePosition = soundwave.getPosition();
    soundwaveItem->setPos(soundwavePosition.x, soundwavePosition.y);
    soundwaveItem->setRotation(qRadiansToDegrees(soundwave.getAngle()) + 180.0);
}


// Evento por tiempo: sobrevivir TRANSMISSION_TIME es la victoria.
// La fase solo avanza: una comparación por paso contra el umbral de la siguiente
void OrbitWindow::updateTransmission(double dt)
{
    transmissionTime = std::min(transmissionTime + dt, TRANSMISSION_TIME);
    updateTransmissionHud();

    const std::size_t next = phaseIndex + 1;
    if (next < PHASES.size() && transmissionTime >= PHASES[next].start * TRANSMISSION_TIME) {
        enterPhase(next);
    }

    if (transmissionTime >= TRANSMISSION_TIME) endGame(true);
}


// Todo el cambio de ritmo ocurre aquí, 3 veces por partida: el hot path solo lee valores
void OrbitWindow::enterPhase(std::size_t index)
{
    phaseIndex = index;
    const TransmissionPhase &phase = PHASES[index];

    soundwave.setAggression(phase.launchScale);
    debrisInterval = phase.debrisInterval;
    debrisTimer = std::min(debrisTimer, debrisInterval);
    pulseTimer = BANNER_TIME;   // primer pulso cuando el jugador ya leyó el aviso

    const QColor color = QColor::fromRgb(phase.color);
    transmissionFill->setBrush(color);

    phaseBanner->setText(QString::fromUtf8(phase.title));
    phaseBanner->setBrush(color);
    phaseBanner->setX((config::WINDOW_WIDTH - phaseBanner->boundingRect().width()) / 2.0);
    phaseHint->setText(QString::fromUtf8(phase.subtitle));
    phaseHint->setX((phaseBanner->boundingRect().width() - phaseHint->boundingRect().width()) / 2.0);
    phaseBanner->setOpacity(1.0);
    phaseBanner->show();
    bannerTime = BANNER_TIME;

    if (index > 0) audio.play(GameAudio::Effect::Phase);
}


// Fases sin pulso salen en el primer if. Con pulso, el barrido es una prueba
// de distancia al cuadrado por objeto activo, y solo mientras la onda existe
void OrbitWindow::updatePulse(double dt)
{
    const double interval = PHASES[phaseIndex].pulseInterval;
    if (interval <= 0.0) return;

    const bool idle = !pulse->isCharging() && !pulse->isExpanding();
    pulseTimer -= dt;
    if (idle && pulseTimer <= 0.0) {
        pulse->charge();
        pulseTimer = interval;
    }

    const bool wasCharging = pulse->isCharging();
    pulse->update(dt, soundwave.getPosition());
    if (wasCharging && pulse->isExpanding()) audio.play(GameAudio::Effect::Pulse);
    if (!pulse->isExpanding()) return;

    // El escudo cargado ancla la nave: la mejora también cuenta contra el pulso
    if (!shieldCharged && pulse->sweeps(shipPosition)) {
        shipVelocity = shipVelocity + pulse->push(shipPosition);
        shake();
    }
    for (std::unique_ptr<Debris> &rock : debris) {
        if (rock->isActive() && pulse->sweeps(rock->getPosition())) {
            rock->nudge(pulse->push(rock->getPosition()));
        }
    }
}


void OrbitWindow::shake()
{
    shakeTime = SHAKE_TIME;
}


// Desplaza el rectángulo visible de la vista, no los ítems: un setSceneRect por tick y solo
// mientras dura. La escena cabe entera en la ventana: centerOn no movería nada.
// updateShake(SHAKE_TIME) la cierra en seco: pausa, derrota y cinemática parten del encuadre limpio
void OrbitWindow::updateShake(double dt)
{
    if (shakeTime <= 0.0) return;

    shakeTime -= dt;
    if (shakeTime <= 0.0) {
        view->setSceneRect(0, 0, config::WINDOW_WIDTH, config::WINDOW_HEIGHT);
        return;
    }
    const double amplitude = SHAKE_AMPLITUDE * shakeTime / SHAKE_TIME;
    view->setSceneRect(randomRange(-amplitude, amplitude), randomRange(-amplitude, amplitude),
                       config::WINDOW_WIDTH, config::WINDOW_HEIGHT);
}


// Por tick, no por paso: es solo opacidad
void OrbitWindow::updateBanner(double dt)
{
    if (bannerTime <= 0.0) return;

    bannerTime -= dt;
    if (bannerTime <= 0.0) {
        phaseBanner->hide();
        return;
    }
    phaseBanner->setOpacity(std::min(1.0, bannerTime / BANNER_FADE));
}


// Una ráfaga: una bala, o dos en abanico con el Blaster. Un solo sonido por ráfaga.
void OrbitWindow::fireProjectile()
{
    if (doubleShot) {
        launchProjectile(shipAngle - BLASTER_SPREAD);
        launchProjectile(shipAngle + BLASTER_SPREAD);
    } else {
        launchProjectile(shipAngle);
    }
    audio.play(GameAudio::Effect::Shot);
}


// Primer proyectil libre del pool. Pool lleno: la bala se pierde, no se aloca.
void OrbitWindow::launchProjectile(double angleDegrees)
{
    for (std::unique_ptr<Projectile> &projectile : projectiles) {
        if (projectile->isActive()) continue;

        const double radians = qDegreesToRadians(angleDegrees);
        const Vector2D direction(std::cos(radians), std::sin(radians));

        // Sale de la punta y hereda la velocidad de la nave (marco inercial)
        projectile->launch(shipPosition + direction * 12.0,
                           shipVelocity + direction * Projectile::SPEED);
        ++stats.shotsFired;
        return;
    }
}


// Traduce el inventario a parámetros de juego. Una vez por partida.
void OrbitWindow::applyUpgrades()
{
    doubleShot = inventory.hasUpgrade(PlayerUpgrade::Blaster);
    fireInterval = doubleShot ? BLASTER_FIRE_COOLDOWN : FIRE_COOLDOWN;
    shipThrust = inventory.hasUpgrade(PlayerUpgrade::Booster) ? BOOSTER_THRUST : SHIP_THRUST;
    hasShield = inventory.hasUpgrade(PlayerUpgrade::Shield);
    shieldTimer = 0.0;
    setShieldCharged(hasShield);

    const std::array<bool, 3> owned = { doubleShot, hasShield, shipThrust > SHIP_THRUST };
    if (upgradeIcons[0]) {
        for (std::size_t i = 0; i < upgradeIcons.size(); ++i) {
            upgradeIcons[i]->setOpacity(owned[i] ? 1.0 : 0.2);
        }
        return;
    }

    QStringList names;
    if (doubleShot) names << QStringLiteral("BLÁSTER");
    if (hasShield) names << QStringLiteral("ESCUDO");
    if (shipThrust > SHIP_THRUST) names << QStringLiteral("PROPULSOR");
    upgradesLabel->setText(names.isEmpty() ? QStringLiteral("SIN MEJORAS")
                                           : names.join(QStringLiteral("  ·  ")));
}


// Recarga con cuenta regresiva; solo corre mientras el escudo está gastado
void OrbitWindow::updateShield(double dt)
{
    if (!hasShield || shieldCharged) return;

    shieldTimer -= dt;
    if (shieldTimer <= 0.0) setShieldCharged(true);
}


void OrbitWindow::setShieldCharged(bool charged)
{
    shieldCharged = charged;
    shieldItem->setVisible(charged);
}


// Activa un pedazo de basura libre en una órbita al azar.
// Gira en sentido contrario al satélite para que sus caminos se crucen.
void OrbitWindow::spawnDebris()
{
    for (std::unique_ptr<Debris> &rock : debris) {
        if (rock->isActive()) continue;

        const double radius = randomRange(DEBRIS_MIN_ORBIT, DEBRIS_MAX_ORBIT);
        double angle = randomRange(0.0, 2.0 * M_PI);
        Vector2D direction(std::cos(angle), std::sin(angle));
        Vector2D position = Vector2D(EARTH_X, EARTH_Y) + direction * radius;

        // Si quedó muy cerca del satélite, se pasa al lado opuesto de la Tierra
        if (circlesOverlap(position, SAFE_SPAWN_DISTANCE, satellitePosition, 0.0)) {
            angle += M_PI;
            direction = Vector2D(std::cos(angle), std::sin(angle));
            position = Vector2D(EARTH_X, EARTH_Y) + direction * radius;
        }

        // Velocidad tangente: (-sin, cos) es el sentido contrario al satélite.
        // Factor sobre v circular → excentricidad |f² - 1| (difficulty.h)
        const double speed = physics.circularSpeed(radius)
                             * randomRange(difficulty->debrisMinSpeed, difficulty->debrisMaxSpeed);
        rock->launch(position, Vector2D(-direction.y, direction.x) * speed, randomRange(0.0, 360.0));
        return;
    }
    // Pool lleno: no aparece nada hasta que se libere un espacio
}


// Activa un dron libre en la posición de Soundwave, marcado con el sector
// desde el que salió para poder avisarle al agente cómo le fue.
void OrbitWindow::spawnDrone()
{
    for (std::unique_ptr<Drone> &drone : drones) {
        if (drone->isActive()) continue;

        drone->launch(soundwave.getPosition(), soundwave.getTargetSector());
        return;
    }
    // Pool lleno: Soundwave pierde este lanzamiento
}


// Cuenta el tiempo para la siguiente basura
void OrbitWindow::updateSpawners(double dt)
{
    debrisTimer -= dt;
    if (debrisTimer <= 0.0) {
        spawnDebris();
        debrisTimer = debrisInterval;
    }
}


// Ciclo del agente: percibe y decide solo cuando lo necesita (después de cada
// lanzamiento), y actúa en cada paso (moverse por su órbita y lanzar).
void OrbitWindow::updateSoundwave(double dt)
{
    if (soundwave.needsDecision()) {
        soundwave.perceive(shipPosition, satellitePosition);
        soundwave.decide();
        updateMemoryArcs();  // resalta el arco del sector elegido
    }

    if (soundwave.act(dt)) {
        spawnDrone();
    }
}


// Revisa los choques del paso actual. Solo se comparan objetos activos.
// Peor caso: (12 basuras + 6 drones) x 64 disparos = 1152 comparaciones, cada una
// son 2 restas, 3 multiplicaciones y una suma. Sin raíces cuadradas.
void OrbitWindow::checkCollisions()
{
    const Vector2D earthCenter(EARTH_X, EARTH_Y);

    // Drones: chocar los destruye; un disparo solo les quita vida.
    // Van primero para que Soundwave se entere de cómo terminó cada uno
    // (incluso si se quema en la Tierra) antes del ciclo general.
    for (std::unique_ptr<Drone> &drone : drones) {
        if (!drone->isActive()) continue;

        const int sector = drone->getOriginSector();

        if (drone->overlaps(earthCenter, EARTH_RADIUS)) {
            drone->deactivate();
            soundwave.learn(sector, false);   // se perdió solo
            updateMemoryArcs();
        } else if (drone->overlaps(satellitePosition, SATELLITE_RADIUS)) {
            drone->deactivate();
            explosions->spawn(drone->getPosition());
            damageSatellite(Drone::DAMAGE);
            soundwave.learn(sector, true);    // ataque exitoso
            updateMemoryArcs();
        } else if (drone->overlaps(shipPosition, SHIP_RADIUS)) {
            drone->deactivate();
            explosions->spawn(drone->getPosition());
            damageShip();
            soundwave.learn(sector, false);   // la nave lo bloqueó
            updateMemoryArcs();
        } else {
            for (std::unique_ptr<Projectile> &projectile : projectiles) {
                if (projectile->isActive() && drone->overlaps(*projectile)) {
                    projectile->deactivate();
                    ++stats.shotsHit;
                    if (drone->takeHit()) {
                        ++stats.dronesDestroyed;
                        explosions->spawn(drone->getPosition());
                        audio.play(GameAudio::Effect::Explosion);
                        soundwave.learn(sector, false);  // lo derribaron
                        updateMemoryArcs();
                    }
                    break;
                }
            }
        }
    }

    // Lo demás (disparos y basura) que toque la Tierra se quema en la atmósfera
    for (SpaceObject *object : spaceObjects) {
        if (object->isActive() && object->overlaps(earthCenter, EARTH_RADIUS)) {
            object->deactivate();
        }
    }

    // Basura: chocar con cualquier cosa la destruye
    for (std::unique_ptr<Debris> &rock : debris) {
        if (!rock->isActive()) continue;

        if (rock->overlaps(satellitePosition, SATELLITE_RADIUS)) {
            rock->deactivate();
            explosions->spawn(rock->getPosition());
            damageSatellite();
        } else if (rock->overlaps(shipPosition, SHIP_RADIUS)) {
            rock->deactivate();
            explosions->spawn(rock->getPosition());
            damageShip();
        } else {
            for (std::unique_ptr<Projectile> &projectile : projectiles) {
                if (projectile->isActive() && rock->overlaps(*projectile)) {
                    projectile->deactivate();
                    rock->deactivate();
                    ++stats.shotsHit;
                    ++stats.debrisDestroyed;
                    explosions->spawn(rock->getPosition());
                    audio.play(GameAudio::Effect::Explosion);
                    break;  // un disparo basta, no seguir revisando los demás
                }
            }
        }
    }

    // La nave se estrella contra la Tierra: pierde vida y vuelve a su órbita inicial
    if (circlesOverlap(shipPosition, SHIP_RADIUS, earthCenter, EARTH_RADIUS)) {
        damageShip();
        resetShip();
    }
}


// El color del satélite pasa de amarillo a rojo según la vida que le queda.
// Solo se cambia cuando recibe daño, no en cada frame.
void OrbitWindow::damageSatellite(int amount)
{
    if (satelliteHealth <= 0) return;

    satelliteHealth = std::max(0, satelliteHealth - amount); // nunca por debajo de 0
    audio.play(GameAudio::Effect::Hit);
    if (!satelliteSprite) satellite->setBrush(colorForHealth(SATELLITE_COLOR, satelliteHealth, SATELLITE_MAX_HEALTH));
    updateHealthBars();

    if (satelliteHealth == 0) endGame(false);
}


void OrbitWindow::damageShip()
{
    if (shipHealth <= 0) return;

    // El escudo absorbe el golpe completo y entra en recarga
    if (shieldCharged) {
        setShieldCharged(false);
        shieldTimer = SHIELD_RECHARGE;
        audio.play(GameAudio::Effect::Hit);
        return;
    }

    --shipHealth;
    audio.play(GameAudio::Effect::Hit);
    if (!shipSprite) ship->setBrush(colorForHealth(SHIP_COLOR, shipHealth, SHIP_MAX_HEALTH));
    updateHealthBars();

    if (shipHealth == 0) endGame(false);
}


// Pone la nave en su órbita inicial: a la izquierda de la Tierra. Para girar en el
// mismo sentido que el satélite, a la izquierda la velocidad va hacia abajo (+y).
void OrbitWindow::resetShip()
{
    shipPosition = Vector2D(EARTH_X - SHIP_ORBIT_RADIUS, EARTH_Y);
    shipVelocity = Vector2D(0.0, physics.circularSpeed(SHIP_ORBIT_RADIUS));
    shipAngle = 90.0; // apunta hacia abajo, en la dirección en que se mueve

    ship->setPos(shipPosition.x, shipPosition.y);
    ship->setRotation(shipAngle);
}


// Satélite sobre su órbita, a la derecha, con velocidad circular hacia arriba
void OrbitWindow::resetSatellite()
{
    satellitePosition = Vector2D(EARTH_X + ORBIT_RADIUS, EARTH_Y);
    satelliteVelocity = Vector2D(0.0, -physics.circularSpeed(ORBIT_RADIUS));
    satellite->setPos(satellitePosition.x, satellitePosition.y);
}


// Victoria: el timer sigue vivo para la cinemática. Derrota: cierre inmediato
void OrbitWindow::endGame(bool victory)
{
    // Una escritura por partida, fuera del loop. Si falla, el juego sigue sin persistencia
    memory.record(currentDifficulty, soundwave.getWeights());
    memory.save();

    stats.victory = victory;
    stats.transmissionPercent = std::max(0, transmissionPercent);
    stats.satelliteHealth = satelliteHealth;
    const int score = stats.score(difficulty->scoreMultiplier);
    const bool newRecord = records.submit(currentDifficulty, score);
    if (newRecord) records.save();
    results->fill(stats, score, records.best(currentDifficulty), newRecord, QString::fromUtf8(difficulty->name));

    if (victory) {
        startVictory();
        return;
    }

    timer.stop();
    updateShake(SHAKE_TIME);  // el timer ya no la terminaría
    state = GameState::Over;
    audio.stopMusic();
    audio.play(GameAudio::Effect::Defeat);
    showResult(false);
    results->showAt(RESULTS_Y_DEFEAT);
    gameOverHint->show();
}


// Ítems precreados: solo cambia el texto, una vez por partida
void OrbitWindow::showResult(bool victory)
{
    gameOverTitle->setText(victory ? QStringLiteral("MISIÓN CUMPLIDA") : QStringLiteral("MISIÓN FALLIDA"));
    gameOverTitle->setBrush(victory ? QColor(80, 220, 120) : QColor(220, 40, 40));
    gameOverTitle->setPos((config::WINDOW_WIDTH - gameOverTitle->boundingRect().width()) / 2.0,
                          config::WINDOW_HEIGHT / 2.0 - 140);
    gameOverTitle->show();
    screenShade->show();

    // Victoria: el dato real ocupa el centro y los resultados bajan; la ayuda siempre al final
    missionFact->setVisible(victory);
    gameOverHint->setY((victory ? RESULTS_Y_VICTORY : RESULTS_Y_DEFEAT) + ResultsPanel::HEIGHT + HINT_GAP);
}


// Fotograma 0: limpia lo que no debe salir en cámara y fija los puntos de la señal
void OrbitWindow::startVictory()
{
    state = GameState::Victory;
    cinematicTime = 0.0;
    typedChars = -1;
    releaseControls();

    for (std::unique_ptr<Projectile> &projectile : projectiles) projectile->deactivate();
    for (std::unique_ptr<Drone> &drone : drones) {
        if (!drone->isActive()) continue;
        explosions->spawn(drone->getPosition());  // sin Soundwave, sus drones revientan
        drone->deactivate();
    }
    audio.play(GameAudio::Effect::Explosion);
    updateShipFlame(0.0);  // releaseControls apagó el motor

    trajectory->hide();
    pulse->clear();
    updateShake(SHAKE_TIME);
    bannerTime = 0.0;
    phaseBanner->hide();
    setHudVisible(false);  // el zoom lo escalaría junto con la escena

    // El mundo está congelado: posiciones fijas, se calculan una vez
    for (QGraphicsEllipseItem *ring : signalRings) ring->setPos(satellitePosition.x, satellitePosition.y);
    // Con sprite: Colombia real del mapa. Sin sprite: la cara de la Tierra que mira al satélite
    const Vector2D toSatellite = satellitePosition - Vector2D(EARTH_X, EARTH_Y);
    const Vector2D spot = earthSprite ? Vector2D(COLOMBIA_X, COLOMBIA_Y)
                                      : toSatellite * (EARTH_RADIUS * 0.55 / ORBIT_RADIUS);
    colombiaSpot->setPos(spot.x, spot.y);
    signalReach = (toSatellite - spot).length();  // los anillos mueren justo sobre Colombia

    satelliteGlow->setOpacity(0.0);
    satelliteGlow->show();
    missionFact->setText(QString());
}


// Línea de tiempo por keyframes. Cada tramo solo toca sus ítems mientras está vivo;
// los eventos puntuales (sonidos, altas y bajas) se disparan al cruzar su marca.
// Saltar = avanzar el reloj al final: mismo código, mismo estado final.
void OrbitWindow::updateVictory(double dt)
{
    const double previous = cinematicTime;
    cinematicTime += dt;
    const double t = cinematicTime;
    auto reached = [&](double mark) { return previous < mark && t >= mark; };

    // 1. Despeje: lo hostil se desvanece y Soundwave se va al fondo (la llegada del dron, al revés)
    if (previous < CLEAR_END) {
        const double fade = 1.0 - progress(t, 0.0, CLEAR_END);
        for (SpaceObject *object : spaceObjects) {
            if (object->isActive()) object->setFade(fade);
        }
        soundwaveItem->setOpacity(fade);
        soundwaveItem->setScale(0.3 + 0.7 * fade);
        for (QGraphicsPathItem *arc : memoryArcs) arc->setOpacity(fade);
    }
    if (reached(CLEAR_END)) {
        for (SpaceObject *object : spaceObjects) object->deactivate();
    }

    // 2. El satélite se enciende y late
    satelliteGlow->setOpacity(progress(t, CLEAR_END, SIGNAL_START) * (0.8 + 0.2 * std::sin(8.0 * t)));

    // 3. Transmisión: anillos escalonados que viajan hasta Colombia
    if (reached(SIGNAL_START)) {
        audio.stopMusic();
        audio.play(GameAudio::Effect::Victory);
        colombiaSpot->show();
    }
    for (std::size_t i = 0; i < signalRings.size(); ++i) {
        const double life = (t - SIGNAL_START - i * RING_INTERVAL) / RING_LIFE;
        const bool alive = life >= 0.0 && life < 1.0;
        signalRings[i]->setVisible(alive);
        if (!alive) continue;

        const double r = signalReach * life;
        signalRings[i]->setRect(-r, -r, 2.0 * r, 2.0 * r);
        signalRings[i]->setOpacity(1.0 - life);
    }
    colombiaSpot->setOpacity(progress(t, SIGNAL_START + 0.7, SIGNAL_START + 1.5)
                             * (0.75 + 0.25 * std::sin(6.0 * t)));

    // 4. Cámara; al cerrar devuelve el plano y entra el título
    if (previous < CAMERA_END) updateVictoryCamera(t);
    if (reached(CAMERA_END)) {
        setHudVisible(true);
        showResult(true);
    }
    if (t < CAMERA_END) return;

    // 5. El dato llega como transmisión: letra por letra, setText solo si cambió
    const double titleIn = progress(t, CAMERA_END, CAMERA_END + TITLE_FADE);
    gameOverTitle->setOpacity(titleIn);
    screenShade->setOpacity(titleIn);
    const int total = MISSION_FACT.size();
    const int chars = std::clamp(static_cast<int>((t - CAMERA_END - TITLE_FADE) * TYPE_SPEED), 0, total);
    if (chars != typedChars) {
        typedChars = chars;
        missionFact->setText(MISSION_FACT.left(chars));
    }

    if (chars == total) {
        timer.stop();
        state = GameState::Over;
        results->showAt(RESULTS_Y_VICTORY);   // primero la historia, después los números
        gameOverHint->show();
    }
}


// Interpola entre los dos keyframes que encierran a t. Foco resuelto en runtime:
// depende de dónde quedó el satélite.
void OrbitWindow::updateVictoryCamera(double t)
{
    const Vector2D center(EARTH_X, EARTH_Y);
    auto focusPoint = [&](Focus focus) {
        switch (focus) {
        case Focus::Satellite: return satellitePosition;
        case Focus::Midpoint:  return (satellitePosition + center) * 0.5;
        default:               return center;
        }
    };

    std::size_t k = 1;
    while (k < CAMERA_KEYS.size() - 1 && t > CAMERA_KEYS[k].time) ++k;
    const CameraKey &from = CAMERA_KEYS[k - 1];
    const CameraKey &to = CAMERA_KEYS[k];

    const double p = progress(t, from.time, to.time);
    const double zoom = from.zoom + (to.zoom - from.zoom) * p;
    const Vector2D start = focusPoint(from.focus);
    const Vector2D focus = start + (focusPoint(to.focus) - start) * p;

    view->setTransform(QTransform::fromScale(zoom, zoom));
    view->centerOn(focus.x, focus.y);
}


// Deja la escena como si la cinemática nunca hubiera ocurrido
void OrbitWindow::resetCinematic()
{
    view->resetTransform();
    soundwaveItem->setOpacity(1.0);
    soundwaveItem->setScale(1.0);
    for (QGraphicsPathItem *arc : memoryArcs) arc->setOpacity(1.0);
    for (QGraphicsEllipseItem *ring : signalRings) ring->hide();
    satelliteGlow->hide();
    colombiaSpot->hide();
    trajectory->show();
    gameOverTitle->setOpacity(1.0);
    screenShade->setOpacity(1.0);
    screenShade->hide();
    setHudVisible(true);
}


void OrbitWindow::setHudVisible(bool visible)
{
    for (QGraphicsItem *item : hudItems) item->setVisible(visible);
}


// Ítems propios de la cinemática, creados una vez y escondidos
void OrbitWindow::createCinematic()
{
    // Brillo detrás del satélite: hijo, lo sigue sin setPos propio
    const double glowRadius = 24.0;
    QRadialGradient glow(QPointF(0, 0), glowRadius);
    glow.setColorAt(0.0, QColor(255, 230, 120, 220));
    glow.setColorAt(1.0, QColor(255, 200, 40, 0));
    satelliteGlow = new QGraphicsEllipseItem(-glowRadius, -glowRadius, 2 * glowRadius, 2 * glowRadius, satellite);
    satelliteGlow->setPen(Qt::NoPen);
    satelliteGlow->setBrush(glow);
    satelliteGlow->setFlag(QGraphicsItem::ItemStacksBehindParent);
    satelliteGlow->hide();

    // Colombia: punto que recibe la señal, en coordenadas de la Tierra
    const double spotRadius = 12.0;
    QRadialGradient spotGlow(QPointF(0, 0), spotRadius);
    spotGlow.setColorAt(0.0, QColor(255, 240, 150));
    spotGlow.setColorAt(0.35, QColor(250, 200, 40, 230));
    spotGlow.setColorAt(1.0, QColor(250, 200, 40, 0));
    colombiaSpot = new QGraphicsEllipseItem(-spotRadius, -spotRadius, 2 * spotRadius, 2 * spotRadius, earth);
    colombiaSpot->setPen(Qt::NoPen);
    colombiaSpot->setBrush(spotGlow);
    colombiaSpot->hide();

    screenShade = scene->addRect(0, 0, config::WINDOW_WIDTH, config::WINDOW_HEIGHT,
                                 Qt::NoPen, QColor(0, 0, 0, 150));
    screenShade->setZValue(9.5);  // sobre el juego, bajo los textos (z 10)
    screenShade->hide();

    QPen ringPen(TRANSMISSION_COLOR);
    ringPen.setWidthF(2.0);
    for (QGraphicsEllipseItem *&ring : signalRings) {
        ring = scene->addEllipse(0, 0, 0, 0, ringPen, Qt::NoBrush);
        ring->setZValue(2.0);
        ring->hide();
    }
}


// Congela simulación y música sin tocar el estado de la partida.
// Al reanudar, el reloj se reinicia: la pausa no cuenta como tiempo simulado.
void OrbitWindow::setPaused(bool paused)
{
    state = paused ? GameState::Paused : GameState::Playing;
    pauseLabel->setVisible(paused);
    screenShade->setVisible(paused);

    if (paused) {
        timer.stop();
        updateShake(SHAKE_TIME);
        audio.pauseMusic();
        releaseControls();
    } else {
        audio.resumeMusic();
        accumulator = 0.0;
        clock.restart();
        timer.start(config::TICK_MS);
    }
}


// Sin foco no llegan los keyRelease: sin esto la nave sigue empujando sola
void OrbitWindow::releaseControls()
{
    rotatingLeft = rotatingRight = thrusting = firing = false;
}


// Aplica la fila de dificultad. Fuera del hot path: recorrer el pool aquí no cuesta
void OrbitWindow::startGame(Difficulty chosen)
{
    difficulty = &settingsFor(chosen);
    currentDifficulty = chosen;

    soundwave.setLearningRate(difficulty->learningRate);
    soundwave.setWeights(memory.weights(chosen));  // retoma lo aprendido en sesiones anteriores

    for (std::unique_ptr<Drone> &drone : drones) {
        drone->setPerformance(difficulty->droneMaxSpeed, difficulty->droneThrust);
    }

    difficultyLabel->setText(QStringLiteral("DIFICULTAD: ") + QString::fromUtf8(difficulty->name));
    difficultyLabel->setPos(config::WINDOW_WIDTH - 20.0 - difficultyLabel->boundingRect().width(), 16);

    menuPanel->hide();
    restartGame();
}


// Over o Paused → Menu. Abandonar no cuenta como partida: ni memoria ni récord.
// La escena queda limpia detrás del briefing, sin restos congelados de la partida
void OrbitWindow::showMenu()
{
    timer.stop();
    state = GameState::Menu;
    audio.playMenuMusic();
    gameOverTitle->hide();
    gameOverHint->hide();
    missionFact->hide();
    pauseLabel->hide();
    results->hide();
    phaseBanner->hide();
    bannerTime = 0.0;
    pulse->clear();
    explosions->clear();
    for (SpaceObject *object : spaceObjects) object->deactivate();
    resetCinematic();
    setHudVisible(false);
    selectDifficulty(selectedDifficulty);  // la partida que acaba de terminar ya cuenta
    menuPanel->show();
}


// Vuelve todo al estado inicial sin crear nada nuevo: los pools se vacían
// escondiendo sus ítems, igual que durante el juego.
void OrbitWindow::restartGame()
{
    satelliteHealth = SATELLITE_MAX_HEALTH;
    shipHealth = SHIP_MAX_HEALTH;
    // Con sprite el padre no se pinta: el daño se lee en las barras del HUD
    if (!satelliteSprite) satellite->setBrush(SATELLITE_COLOR);
    if (!shipSprite) ship->setBrush(SHIP_COLOR);
    updateHealthBars();
    explosions->clear();

    resetSatellite();
    resetShip();

    for (SpaceObject *object : spaceObjects) {
        object->deactivate();
    }

    fireCooldown = 0.0;
    debrisTimer = PHASES[0].debrisInterval;
    pulse->clear();
    soundwave.resetPosition();  // la memoria se conserva: recuerda la partida anterior
    updateMemoryArcs();         // refleja un posible resetMemory
    accumulator = 0.0;

    transmissionTime = 0.0;
    stats = MatchStats{};
    transmissionPercent = -1;   // invalida la caché del HUD
    updateTransmissionHud();
    enterPhase(0);              // después de resetPosition: fija la agresividad base

    gameOverTitle->hide();
    gameOverHint->hide();
    missionFact->hide();
    results->hide();
    pauseLabel->hide();
    resetCinematic();

    applyUpgrades();
    state = GameState::Playing;
    audio.playGameMusic();
    clock.restart();  // si no, el primer tick mediría todo el tiempo que estuvo detenido
    timer.start(config::TICK_MS);
}


// Crea los elementos del HUD una sola vez. Z alto para que queden encima de todo.
// QGraphicsSimpleTextItem en vez de QGraphicsTextItem: este último arma un
// documento de texto enriquecido completo (QTextDocument), que aquí no se necesita.
void OrbitWindow::createHud()
{
    const double hudZ = 10.0;
    const double barsX = 110.0;   // donde empiezan las barritas
    const double barWidth = 18.0;
    const double barHeight = 8.0;
    const double barGap = 4.0;

    QFont labelFont;
    labelFont.setPointSize(10);
    labelFont.setBold(true);

    // Etiquetas fijas: se escriben una vez y no vuelven a cambiar
    QGraphicsSimpleTextItem *satelliteLabel = scene->addSimpleText(QStringLiteral("SATÉLITE"), labelFont);
    satelliteLabel->setBrush(HUD_TEXT_COLOR);
    satelliteLabel->setPos(20, 16);
    satelliteLabel->setZValue(hudZ);

    QGraphicsSimpleTextItem *shipLabel = scene->addSimpleText(QStringLiteral("NAVE"), labelFont);
    shipLabel->setBrush(HUD_TEXT_COLOR);
    shipLabel->setPos(20, 38);
    shipLabel->setZValue(hudZ);

    // Barritas de vida, alineadas con el centro de cada etiqueta
    for (std::size_t i = 0; i < satelliteBars.size(); ++i) {
        satelliteBars[i] = scene->addRect(0, 0, barWidth, barHeight, Qt::NoPen, SATELLITE_COLOR);
        satelliteBars[i]->setPos(barsX + i * (barWidth + barGap), 21);
        satelliteBars[i]->setZValue(hudZ);
    }
    for (std::size_t i = 0; i < shipBars.size(); ++i) {
        shipBars[i] = scene->addRect(0, 0, barWidth, barHeight, Qt::NoPen, SHIP_COLOR);
        shipBars[i]->setPos(barsX + i * (barWidth + barGap), 43);
        shipBars[i]->setZValue(hudZ);
    }

    // Mejoras activas: fijas durante la partida
    QFont upgradesFont;
    upgradesFont.setPointSize(9);
    upgradesLabel = scene->addSimpleText(QString(), upgradesFont);
    upgradesLabel->setBrush(QColor(120, 220, 255));
    upgradesLabel->setPos(20, 62);
    upgradesLabel->setZValue(hudZ);

    // Transmisión: fondo fijo + relleno que crece
    const double transmissionX = (config::WINDOW_WIDTH - TRANSMISSION_BAR_WIDTH) / 2.0;

    QGraphicsRectItem *transmissionBack = scene->addRect(0, 0, TRANSMISSION_BAR_WIDTH, barHeight,
                                                         Qt::NoPen, BAR_EMPTY_COLOR);
    transmissionBack->setPos(transmissionX, 43);
    transmissionBack->setZValue(hudZ);

    transmissionFill = scene->addRect(0, 0, 0, barHeight, Qt::NoPen, TRANSMISSION_COLOR);
    transmissionFill->setPos(transmissionX, 43);
    transmissionFill->setZValue(hudZ);

    transmissionLabel = scene->addSimpleText(QString(), labelFont);
    transmissionLabel->setBrush(HUD_TEXT_COLOR);
    transmissionLabel->setZValue(hudZ);
    updateTransmissionHud();

    // Texto asignado en startGame
    difficultyLabel = scene->addSimpleText(QString(), labelFont);
    difficultyLabel->setBrush(HUD_TEXT_COLOR);
    difficultyLabel->setZValue(hudZ);

    // Inventario: un ícono por mejora, apagado si no se tiene. Sin íconos: queda el texto
    const std::array<Sprite, 3> iconIds = { Sprite::IconBlaster, Sprite::IconShield, Sprite::IconBooster };
    const bool iconsReady = std::all_of(iconIds.begin(), iconIds.end(),
                                        [this](Sprite id) { return sprites.has(id); });
    if (iconsReady) {
        const double iconGap = 6.0;
        for (std::size_t i = 0; i < upgradeIcons.size(); ++i) {
            const QPixmap &icon = sprites.frame(iconIds[i]);
            upgradeIcons[i] = scene->addPixmap(icon);
            upgradeIcons[i]->setTransformationMode(Qt::SmoothTransformation);
            upgradeIcons[i]->setPos(20 + i * (icon.width() + iconGap), 62);
            upgradeIcons[i]->setZValue(hudZ);
            hudItems.push_back(upgradeIcons[i]);
        }
        upgradesLabel->hide();
    } else {
        hudItems.push_back(upgradesLabel);
    }

    hudItems.insert(hudItems.end(), { satelliteLabel, shipLabel, transmissionBack,
                                      transmissionFill, transmissionLabel, difficultyLabel });
    hudItems.insert(hudItems.end(), satelliteBars.begin(), satelliteBars.end());
    hudItems.insert(hudItems.end(), shipBars.begin(), shipBars.end());

    // Mensaje final: oculto hasta endGame
    QFont titleFont;
    titleFont.setPointSize(32);
    titleFont.setBold(true);

    gameOverTitle = scene->addSimpleText(QString(), titleFont);
    gameOverTitle->setZValue(hudZ);
    gameOverTitle->hide();

    QFont hintFont;
    hintFont.setPointSize(12);

    gameOverHint = scene->addSimpleText(QStringLiteral("R: reintentar    M: cambiar dificultad"), hintFont);
    gameOverHint->setBrush(HUD_TEXT_COLOR);
    gameOverHint->setPos((config::WINDOW_WIDTH - gameOverHint->boundingRect().width()) / 2.0,
                         config::WINDOW_HEIGHT / 2.0 - 85);
    gameOverHint->setZValue(hudZ);
    gameOverHint->hide();

    // Premio de la victoria: historia real detrás del juego
    QFont factFont;
    factFont.setPointSize(11);

    // Se posiciona con el texto completo: al escribirse letra por letra crece hacia la derecha sin moverse
    missionFact = scene->addSimpleText(MISSION_FACT, factFont);
    missionFact->setBrush(QColor(250, 200, 40));
    missionFact->setPos((config::WINDOW_WIDTH - missionFact->boundingRect().width()) / 2.0,
                        config::WINDOW_HEIGHT / 2.0 - 80);
    missionFact->setZValue(hudZ);
    missionFact->hide();

    // Pausa: la ayuda es hija del título, un setVisible apaga los dos
    pauseLabel = scene->addSimpleText(QStringLiteral("PAUSA"), titleFont);
    pauseLabel->setBrush(HUD_TEXT_COLOR);
    pauseLabel->setPos((config::WINDOW_WIDTH - pauseLabel->boundingRect().width()) / 2.0,
                       config::WINDOW_HEIGHT / 2.0 - 140);
    pauseLabel->setZValue(hudZ);

    QGraphicsSimpleTextItem *pauseHint = new QGraphicsSimpleTextItem(QStringLiteral("P: continuar    M: menú"), pauseLabel);
    pauseHint->setFont(hintFont);
    pauseHint->setBrush(HUD_TEXT_COLOR);
    pauseHint->setPos((pauseLabel->boundingRect().width() - pauseHint->boundingRect().width()) / 2.0, 60);
    pauseLabel->hide();

    // Aviso de fase: posición fija, texto y color los pone enterPhase
    QFont bannerFont;
    bannerFont.setPointSize(20);
    bannerFont.setBold(true);
    phaseBanner = scene->addSimpleText(QString(), bannerFont);
    phaseBanner->setY(110);
    phaseBanner->setZValue(hudZ);
    phaseBanner->hide();

    QFont phaseHintFont;
    phaseHintFont.setPointSize(11);
    phaseHint = new QGraphicsSimpleTextItem(phaseBanner);
    phaseHint->setFont(phaseHintFont);
    phaseHint->setBrush(HUD_TEXT_COLOR);
    phaseHint->setY(36);
}


// Briefing de misión sobre la escena viva: la Tierra y Soundwave a la derecha ya cuentan
// la historia; el texto ocupa la izquierda sobre un degradado, sin marco.
// Todo se crea una vez; elegir dificultad solo cambia opacidades, un texto y una posición
void OrbitWindow::createMenu()
{
    const double left = 90.0;
    const double shadeWidth = 760.0;

    QLinearGradient fade(0, 0, shadeWidth, 0);
    fade.setColorAt(0.0, QColor(4, 6, 14, 240));
    fade.setColorAt(0.6, QColor(4, 6, 14, 200));
    fade.setColorAt(1.0, QColor(4, 6, 14, 0));
    menuPanel = scene->addRect(0, 0, shadeWidth, config::WINDOW_HEIGHT, Qt::NoPen, fade);
    menuPanel->setZValue(20.0);  // sobre el HUD

    auto font = [](int size, bool bold, double spacing = 0.0) {
        QFont f;
        f.setPointSize(size);
        f.setBold(bold);
        if (spacing > 0.0) f.setLetterSpacing(QFont::AbsoluteSpacing, spacing);
        return f;
    };
    auto addText = [&](const QString &text, const QFont &f, const QColor &color, double y) {
        QGraphicsSimpleTextItem *item = new QGraphicsSimpleTextItem(text, menuPanel);
        item->setFont(f);
        item->setBrush(color);
        item->setPos(left, y);
        return item;
    };

    const QColor caption(120, 200, 255);
    const QColor muted(140, 145, 160);

    addText(QStringLiteral("NIVEL 2"), font(10, true, 4.0), caption, 120);
    addText(QStringLiteral("Defensa orbital"), font(34, true), QColor(235, 235, 242), 140);
    QGraphicsRectItem *accent = new QGraphicsRectItem(0, 0, 56, 3, menuPanel);
    accent->setPen(Qt::NoPen);
    accent->setBrush(caption);
    accent->setPos(left, 205);

    addText(QStringLiteral("Libertad 1 ya está en órbita y empieza a transmitir su primera\n"
                           "señal a Colombia. Mantenlo con vida %1 segundos.\n"
                           "Soundwave aprende de cada ataque y se desespera al final.")
                .arg(TRANSMISSION_TIME), font(11, false), HUD_TEXT_COLOR, 225);

    addText(QStringLiteral("DIFICULTAD"), font(10, true, 4.0), caption, 320);

    // Opciones apiladas; la elegida a opacidad plena con su barra de color al lado
    const double optionTop = 348.0;
    for (std::size_t i = 0; i < menuOptions.size(); ++i) {
        menuOptions[i] = addText(QString::fromUtf8(DIFFICULTIES[i].name), font(16, true),
                                 QColor(235, 235, 242), optionTop + i * MENU_OPTION_GAP);
        menuOptions[i]->setX(left + 18);
    }
    menuMarker = new QGraphicsRectItem(0, 0, 4, 24, menuPanel);
    menuMarker->setPen(Qt::NoPen);

    menuDescription = addText(QString(), font(11, false), muted, optionTop + 3 * MENU_OPTION_GAP + 10);
    menuMemory = addText(QString(), font(11, true), QColor(190, 140, 255), optionTop + 3 * MENU_OPTION_GAP + 62);

    addText(QStringLiteral("↑ ↓  elegir        Enter  comenzar        Supr  borrar memoria"), font(11, true), HUD_TEXT_COLOR, 600);
    addText(QStringLiteral("En juego:  A/D girar   ·   W motor   ·   Espacio disparar   ·   P pausa"),
            font(10, false), muted, 628);

    selectDifficulty(selectedDifficulty);
}


// Solo al pulsar una flecha: tres opacidades, una barra y un texto
void OrbitWindow::selectDifficulty(std::size_t index)
{
    static const std::array<QString, 3> descriptions = {
        QStringLiteral("Soundwave aprende despacio. Drones torpes y basura\nen órbitas casi circulares."),
        QStringLiteral("Soundwave se adapta en pocos ataques. Drones ágiles\ny órbitas algo ovaladas."),
        QStringLiteral("Soundwave te lee rápido. Drones certeros y basura\nque cruza todas las órbitas."),
    };
    static const std::array<QColor, 3> colors = {
        QColor(80, 220, 120), QColor(250, 200, 40), QColor(230, 80, 80)
    };

    selectedDifficulty = index;
    for (std::size_t i = 0; i < menuOptions.size(); ++i) {
        menuOptions[i]->setOpacity(i == index ? 1.0 : 0.35);
    }
    menuMarker->setBrush(colors[index]);
    menuMarker->setPos(menuOptions[index]->x() - 18, menuOptions[index]->y() + 2);
    menuDescription->setText(descriptions[index]);

    // Los arcos del fondo pasan a mostrar la memoria de esta dificultad
    const Difficulty difficultyShown = static_cast<Difficulty>(index);
    soundwave.setWeights(memory.weights(difficultyShown));
    updateMemoryArcs();

    const int matches = memory.matches(difficultyShown);
    menuMemory->setText(matches == 0
        ? QStringLiteral("Soundwave todavía no te conoce en esta dificultad.")
        : QStringLiteral("Soundwave recuerda %1 %2 contra ti: los arcos marcan por dónde le fue mejor.")
              .arg(matches).arg(matches == 1 ? QStringLiteral("partida") : QStringLiteral("partidas")));
}


// Dirty check por % entero: ~100 redibujos por partida contra 120 por segundo
void OrbitWindow::updateTransmissionHud()
{
    const int percent = static_cast<int>(100.0 * transmissionTime / TRANSMISSION_TIME);
    if (percent == transmissionPercent) return;
    transmissionPercent = percent;

    transmissionFill->setRect(0, 0, TRANSMISSION_BAR_WIDTH * percent / 100.0,
                              transmissionFill->rect().height());

    transmissionLabel->setText(QStringLiteral("TRANSMISIÓN  %1%").arg(percent));
    transmissionLabel->setPos((config::WINDOW_WIDTH - transmissionLabel->boundingRect().width()) / 2.0, 16);
}


// Las barritas que quedan se pintan llenas y las perdidas en gris oscuro.
// Se llama solo cuando cambia la vida.
void OrbitWindow::updateHealthBars()
{
    for (std::size_t i = 0; i < satelliteBars.size(); ++i) {
        const bool full = static_cast<int>(i) < satelliteHealth;
        satelliteBars[i]->setBrush(full ? SATELLITE_COLOR : BAR_EMPTY_COLOR);
    }
    for (std::size_t i = 0; i < shipBars.size(); ++i) {
        const bool full = static_cast<int>(i) < shipHealth;
        shipBars[i]->setBrush(full ? SHIP_COLOR : BAR_EMPTY_COLOR);
    }
}


// Crea los 8 arcos sobre la órbita de Soundwave, uno por sector de 45°.
// Se deja un pequeño espacio entre arcos para que se distinga cada sector.
// Los puntos se calculan aquí una sola vez; durante el juego la forma no cambia.
void OrbitWindow::createMemoryArcs()
{
    const double sectorSpan = 2.0 * M_PI / SoundwaveAgent::SECTORS;  // 45° en radianes
    const double gap = qDegreesToRadians(3.0);                       // espacio entre arcos
    const int segments = 12;                                         // tramos rectos por arco
    const double radius = SoundwaveAgent::ORBIT_RADIUS;

    for (std::size_t s = 0; s < memoryArcs.size(); ++s) {
        const double start = s * sectorSpan + gap / 2.0;
        const double span = sectorSpan - gap;

        QPainterPath arc;
        for (int k = 0; k <= segments; ++k) {
            const double a = start + span * k / segments;
            const QPointF point(EARTH_X + radius * std::cos(a), EARTH_Y + radius * std::sin(a));
            if (k == 0) arc.moveTo(point);
            else arc.lineTo(point);
        }

        memoryArcs[s] = scene->addPath(arc, QPen(Qt::NoPen), Qt::NoBrush);
        memoryArcs[s]->setZValue(-2);  // debajo de todo lo que se mueve
    }
    updateMemoryArcs();
}


// Grosor y brillo de cada arco = peso aprendido del sector.
// El sector que Soundwave eligió para su próximo ataque se pinta más claro.
void OrbitWindow::updateMemoryArcs()
{
    const std::array<double, SoundwaveAgent::SECTORS> &weights = soundwave.getWeights();

    for (std::size_t s = 0; s < memoryArcs.size(); ++s) {
        const double strength = weights[s] / SoundwaveAgent::MAX_WEIGHT;  // 0.1 .. 1.0
        const bool chosen = static_cast<int>(s) == soundwave.getTargetSector();

        QColor color = chosen ? QColor(220, 180, 255) : QColor(150, 90, 220);
        color.setAlpha(qRound(50 + 190 * strength));  // tenue si falla, brillante si acierta

        QPen pen(color);
        pen.setWidthF(1.5 + 7.0 * strength);
        pen.setCapStyle(Qt::FlatCap);  // bordes rectos: los espacios entre arcos se ven limpios
        memoryArcs[s]->setPen(pen);
    }
}


// Carpeta de datos del usuario: escribible sin permisos de administrador, a diferencia
// de la carpeta del .exe instalado. wstring: rutas con tildes o ñ en Windows
std::filesystem::path OrbitWindow::dataFile(const char *name)
{
    const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    return std::filesystem::path(folder.toStdWString()) / name;
}


// Compara la distancia al cuadrado: mismo resultado sin calcular la raíz cuadrada
bool OrbitWindow::isInsideEarth(const Vector2D &position)
{
    const double dx = position.x - EARTH_X;
    const double dy = position.y - EARTH_Y;
    return dx * dx + dy * dy < EARTH_RADIUS * EARTH_RADIUS;
}


// Dos círculos se tocan si la distancia entre centros es menor que la suma de radios.
// Se compara todo al cuadrado para no calcular la raíz.
bool OrbitWindow::circlesOverlap(const Vector2D &a, double radiusA,
                                 const Vector2D &b, double radiusB)
{
    const double dx = a.x - b.x;
    const double dy = a.y - b.y;
    const double radii = radiusA + radiusB;
    return dx * dx + dy * dy < radii * radii;
}


// Número al azar en [min, max). QRandomGenerator es el generador de Qt:
// mejor distribución que rand() de C y sin tener que sembrarlo a mano.
double OrbitWindow::randomRange(double min, double max)
{
    return min + (max - min) * QRandomGenerator::global()->generateDouble();
}


// Mezcla el color sano con rojo: vida completa = color original, vida 0 = rojo.
QColor OrbitWindow::colorForHealth(const QColor &healthy, int health, int maxHealth)
{
    const QColor damaged(220, 40, 40);
    const double t = 1.0 - static_cast<double>(health) / maxHealth; // 0 = sano, 1 = destruido

    return QColor(qRound(healthy.red()   + (damaged.red()   - healthy.red())   * t),
                  qRound(healthy.green() + (damaged.green() - healthy.green()) * t),
                  qRound(healthy.blue()  + (damaged.blue()  - healthy.blue())  * t));
}


// Simula hacia adelante una copia de la nave (sin motor) y dibuja por dónde pasará.
// Usa la misma física que el juego, así la línea nunca miente.
// Costo: 120 pasos por frame (~7 200 por segundo), despreciable incluso en un PC viejo.
void OrbitWindow::updateTrajectory()
{
    Vector2D position = shipPosition;   // copias: la nave real no se toca
    Vector2D velocity = shipVelocity;

    trajectoryPath.clear();
    trajectoryPath.moveTo(position.x, position.y);

    for (int i = 0; i < PREDICTION_STEPS; ++i) {
        physics.step(position, velocity, PREDICTION_DT);

        if (isInsideEarth(position)) break; // la línea se corta en el impacto

        trajectoryPath.lineTo(position.x, position.y);
    }

    trajectory->setPath(trajectoryPath);
}


// Teclado: solo se cambian los bool. El movimiento lo hace updateGame,
// así la nave responde igual sin importar la repetición automática del teclado.
void OrbitWindow::keyPressEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;

    switch (event->key()) {
    case Qt::Key_A: rotatingLeft = true;  break;
    case Qt::Key_D: rotatingRight = true; break;
    case Qt::Key_W: thrusting = true;     break;
    case Qt::Key_Space:
        firing = true;
        if (state == GameState::Victory) updateVictory(1000.0);  // saltar: el reloj al final
        break;

    // Teclas de menú, filtradas por estado
    case Qt::Key_Up:
        if (state == GameState::Menu && selectedDifficulty > 0) selectDifficulty(selectedDifficulty - 1);
        break;
    case Qt::Key_Down:
        if (state == GameState::Menu && selectedDifficulty + 1 < DIFFICULTIES.size()) selectDifficulty(selectedDifficulty + 1);
        break;
    // Enter y no Espacio: Espacio quedaría presionado como disparo al arrancar
    case Qt::Key_Return:
    case Qt::Key_Enter:
        if (state == GameState::Menu) startGame(static_cast<Difficulty>(selectedDifficulty));
        break;
    case Qt::Key_Delete:
        if (state == GameState::Menu) {
            memory.forget(static_cast<Difficulty>(selectedDifficulty));
            memory.save();
            selectDifficulty(selectedDifficulty);
        }
        break;
    case Qt::Key_R: if (state == GameState::Over) restartGame(); break;
    case Qt::Key_M: if (state == GameState::Over || state == GameState::Paused) showMenu(); break;
    case Qt::Key_P:
        if (state == GameState::Playing) setPaused(true);
        else if (state == GameState::Paused) setPaused(false);
        break;

    default: QMainWindow::keyPressEvent(event); // otras teclas: comportamiento normal
    }
}

void OrbitWindow::keyReleaseEvent(QKeyEvent *event)
{
    if (event->isAutoRepeat()) return;

    switch (event->key()) {
    case Qt::Key_A: rotatingLeft = false;  break;
    case Qt::Key_D: rotatingRight = false; break;
    case Qt::Key_W: thrusting = false;     break;
    case Qt::Key_Space: firing = false;    break;
    default: QMainWindow::keyReleaseEvent(event);
    }
}


// Perder la ventana en plena partida = pausa automática, nunca una muerte injusta
void OrbitWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::ActivationChange && !isActiveWindow()) {
        releaseControls();
        if (state == GameState::Playing) setPaused(true);
    }
    QMainWindow::changeEvent(event);
}





/////////// Notas ////////////////
//QStringLiteral arma el QString mientras compilas: el texto ya queda guardado dentro del ejecutable en el formato interno de Qt. Al correr el programa no hay decodificación,
// ni new, ni copia, mientras que si usamos un string, QT lo convierte en QString y eso hace que Se lean los bytes, Se reserve memoria en el heap para el SString nuevo y
//Copia los caracteres