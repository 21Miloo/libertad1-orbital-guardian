#ifndef PHASES_H
#define PHASES_H

#include <array>

// Arco de la partida como datos, igual que la dificultad: la transmisión avanza y
// Soundwave se desespera. Cambiar el ritmo del nivel es editar esta tabla.
// Se multiplica con la dificultad: Difícil en la fase 3 es lo más duro del juego.
struct TransmissionPhase {
    double start;            // fracción de la transmisión en que entra
    double launchScale;      // intervalo de drones relativo al base
    double debrisInterval;   // s entre basuras
    double pulseInterval;    // s entre pulsos sónicos; 0 = sin pulso
    unsigned int color;      // 0xRRGGBB de la barra y el aviso
    const char *title;       // UTF-8
    const char *subtitle;
};

inline constexpr std::array<TransmissionPhase, 3> PHASES = {{
    { 0.00, 1.00, 3.0, 0.0, 0x78C8FF, "FASE 1 · ENLACE ESTABLE",      "Protege al satélite mientras transmite" },
    { 0.33, 0.70, 2.4, 0.0, 0xFAC828, "FASE 2 · SOUNDWAVE INTERFIERE", "Más drones y más basura" },
    { 0.66, 0.50, 2.0, 9.0, 0xE65050, "FASE 3 · SEÑAL CRÍTICA",        "Pulsos sónicos: corrige tu órbita" },
}};

#endif // PHASES_H
