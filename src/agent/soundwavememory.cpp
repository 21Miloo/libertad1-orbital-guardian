#include "soundwavememory.h"

#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

SoundwaveMemory::SoundwaveMemory(std::filesystem::path filePath)
    : file(std::move(filePath))
{
    for (std::size_t i = 0; i < COUNT; ++i) forget(static_cast<Difficulty>(i));
}


// Formato, una línea por dificultad:  <dificultad> <partidas> <peso 0> ... <peso 7>
// Una línea que no cumple (rango, cantidad, números) se ignora sin tocar las demás
void SoundwaveMemory::load()
{
    std::ifstream in(file);
    if (!in) return;   // primera vez: no hay nada que recordar

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream fields(line);
        int difficulty = -1;
        Row row;
        fields >> difficulty >> row.matches;
        for (double &weight : row.weights) fields >> weight;

        const bool known = difficulty >= 0 && difficulty < static_cast<int>(COUNT);
        if (!fields || !known || row.matches < 0 || !isValid(row.weights)) continue;

        rows[static_cast<std::size_t>(difficulty)] = row;
    }
}


// Se escribe completo: son 3 líneas, reescribir cuesta menos que buscar dónde cambiar
bool SoundwaveMemory::save() const
{
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);

    std::ofstream out(file, std::ios::trunc);
    if (!out) return false;

    out << "# Memoria de Soundwave: dificultad, partidas y peso por sector ("
        << SoundwaveAgent::MIN_WEIGHT << " falla siempre, " << SoundwaveAgent::MAX_WEIGHT << " acierta siempre)\n";
    for (std::size_t i = 0; i < COUNT; ++i) {
        out << i << ' ' << rows[i].matches;
        for (double weight : rows[i].weights) out << ' ' << weight;
        out << '\n';
    }
    return static_cast<bool>(out);
}


void SoundwaveMemory::record(Difficulty difficulty, const Weights &learned)
{
    Row &row = rows[index(difficulty)];
    ++row.matches;
    row.weights = learned;
}


void SoundwaveMemory::forget(Difficulty difficulty)
{
    Row &row = rows[index(difficulty)];
    row.matches = 0;
    row.weights.fill(1.0);
}


// El agente solo produce pesos en [MIN, MAX]: fuera de ahí, el archivo fue editado o se dañó
bool SoundwaveMemory::isValid(const Weights &weights)
{
    for (double weight : weights) {
        if (!(weight >= SoundwaveAgent::MIN_WEIGHT && weight <= SoundwaveAgent::MAX_WEIGHT)) return false;
    }
    return true;
}
