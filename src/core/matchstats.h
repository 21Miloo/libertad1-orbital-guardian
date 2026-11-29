#ifndef MATCHSTATS_H
#define MATCHSTATS_H

#include <algorithm>
#include <cmath>

// Contadores de una partida: enteros que se suman en los eventos (disparo, derribo),
// nunca por frame. El puntaje se calcula una sola vez, al terminar.
struct MatchStats {
    // Valor de cada logro. Pesa más proteger que destruir: el objetivo es la transmisión
    static constexpr int POINTS_PER_PERCENT = 20;      // 100 % de transmisión = 2000
    static constexpr int POINTS_PER_DRONE = 150;
    static constexpr int POINTS_PER_DEBRIS = 50;
    static constexpr int POINTS_PER_HEALTH = 300;      // vida del satélite que sobrevive, solo si se gana
    static constexpr int ACCURACY_BONUS = 1000;        // 100 % de precisión
    static constexpr int ACCURACY_MIN_SHOTS = 20;      // con menos tiros el bono se escala: 1 de 1 no es puntería

    int shotsFired = 0;
    int shotsHit = 0;
    int dronesDestroyed = 0;
    int debrisDestroyed = 0;
    int transmissionPercent = 0;
    int satelliteHealth = 0;
    bool victory = false;

    int accuracyPercent() const
    {
        return shotsFired == 0 ? 0 : (100 * shotsHit) / shotsFired;
    }

    int score(double difficultyMultiplier) const
    {
        const double confidence = std::min(1.0, static_cast<double>(shotsFired) / ACCURACY_MIN_SHOTS);
        const double base = transmissionPercent * POINTS_PER_PERCENT
                          + dronesDestroyed * POINTS_PER_DRONE
                          + debrisDestroyed * POINTS_PER_DEBRIS
                          + (victory ? satelliteHealth * POINTS_PER_HEALTH : 0)
                          + ACCURACY_BONUS * confidence * accuracyPercent() / 100.0;
        return static_cast<int>(std::lround(base * difficultyMultiplier));
    }
};

#endif // MATCHSTATS_H
