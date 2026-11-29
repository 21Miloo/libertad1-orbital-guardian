#ifndef CONSTANTS_H
#define CONSTANTS_H

// En namespace: WIDTH, HEIGHT o DT sueltos chocarían con macros de windows.h o de Qt
namespace config {

constexpr int    WINDOW_WIDTH   = 1280;          // px
constexpr int    WINDOW_HEIGHT  = 720;           // px
constexpr int    TICK_MS        = 16;            // ~60 Hz de render
constexpr double DT             = 1.0 / 120.0;   // s; física al doble del render: con pasos así
                                                 // la órbita no se abre vuelta tras vuelta
constexpr double MAX_FRAME_TIME = 0.25;          // s; tope tras un congelón: nunca simular segundos de golpe

}

#endif // CONSTANTS_H
