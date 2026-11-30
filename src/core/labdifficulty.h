#ifndef LABDIFFICULTY_H
#define LABDIFFICULTY_H

#include <array>
#include <cstddef>
#include "core/difficulty.h"

// level 1 difficulty as a table, same idea as level 2: the game only reads these numbers
struct LabSettings {
    const char *name;
    int lives;
    double patrolSpeed;   // px per frame
    double chaseSpeed;    // px per frame
    int visionLength;     // px, how far the cone reaches
    int stunFrames;       // how long a shot leaves the drone stunned (60 = 1 s)
    bool alarm;           // if one drone sees you, the others in the room come too
};

inline constexpr std::array<LabSettings, 3> LAB_DIFFICULTIES = {{
    { "FACIL",   5, 1.5, 2.0, 120, 240, false },
    { "NORMAL",  3, 2.0, 2.5, 160, 180, true  },
    { "DIFICIL", 2, 2.5, 3.2, 210, 120, true  },
}};

inline const LabSettings &labSettingsFor(Difficulty difficulty)
{
    return LAB_DIFFICULTIES[static_cast<std::size_t>(difficulty)];
}

#endif // LABDIFFICULTY_H
