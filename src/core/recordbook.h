#ifndef RECORDBOOK_H
#define RECORDBOOK_H

#include <array>
#include <filesystem>

#include "core/difficulty.h"

// Mejor puntaje por dificultad, guardado entre sesiones. Archivo propio y no el de
// Soundwave: lo que sabe el agente y lo que logró el jugador cambian por razones distintas.
// Mismas reglas de I/O: una lectura al abrir, una escritura por partida, nunca rompe el juego.
class RecordBook {

public:
    explicit RecordBook(std::filesystem::path filePath);

    void load();          // no lanza: líneas ilegibles se ignoran
    bool save() const;    // false si no se pudo escribir

    int best(Difficulty difficulty) const { return bests[index(difficulty)]; }

    // true si score supera el récord (y lo reemplaza)
    bool submit(Difficulty difficulty, int score);

private:
    static constexpr std::size_t COUNT = DIFFICULTIES.size();
    static std::size_t index(Difficulty difficulty) { return static_cast<std::size_t>(difficulty); }

    std::filesystem::path file;
    std::array<int, COUNT> bests{};
};

#endif // RECORDBOOK_H
