#ifndef SOUNDWAVEMEMORY_H
#define SOUNDWAVEMEMORY_H

#include <array>
#include <filesystem>

#include "agent/soundwaveagent.h"
#include "core/difficulty.h"

// Lo que Soundwave aprendió, guardado entre sesiones: cerrar el juego no lo hace olvidar.
// Una fila por dificultad (cada una aprende a su ritmo): partidas jugadas y peso por sector.
//
// Texto plano a propósito: se puede abrir y leer qué aprendió el agente.
// Se lee una vez al abrir y se escribe al terminar cada partida: nunca dentro del loop.
// Un archivo ausente o dañado nunca rompe el juego: esa dificultad arranca con memoria limpia.
class SoundwaveMemory {

public:
    using Weights = std::array<double, SoundwaveAgent::SECTORS>;

    explicit SoundwaveMemory(std::filesystem::path filePath);

    void load();          // no lanza: lo ilegible se descarta línea por línea
    bool save() const;    // false si no se pudo escribir; el juego sigue sin persistencia

    const Weights &weights(Difficulty difficulty) const { return rows[index(difficulty)].weights; }
    int matches(Difficulty difficulty) const { return rows[index(difficulty)].matches; }

    void record(Difficulty difficulty, const Weights &learned);   // fin de partida
    void forget(Difficulty difficulty);                           // vuelve al prior uniforme

private:
    struct Row {
        int matches = 0;
        Weights weights;
    };

    static constexpr std::size_t COUNT = DIFFICULTIES.size();
    static std::size_t index(Difficulty difficulty) { return static_cast<std::size_t>(difficulty); }
    static bool isValid(const Weights &weights);

    std::filesystem::path file;
    std::array<Row, COUNT> rows;
};

#endif // SOUNDWAVEMEMORY_H
