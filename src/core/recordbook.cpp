#include "recordbook.h"

#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

RecordBook::RecordBook(std::filesystem::path filePath)
    : file(std::move(filePath))
{
}


// Formato, una línea por dificultad:  <dificultad> <mejor puntaje>
void RecordBook::load()
{
    std::ifstream in(file);
    if (!in) return;   // primera vez: sin récords

    std::string line;
    while (std::getline(in, line)) {
        if (line.empty() || line[0] == '#') continue;

        std::istringstream fields(line);
        int difficulty = -1;
        int score = -1;
        fields >> difficulty >> score;

        const bool known = difficulty >= 0 && difficulty < static_cast<int>(COUNT);
        if (!fields || !known || score < 0) continue;

        bests[static_cast<std::size_t>(difficulty)] = score;
    }
}


bool RecordBook::save() const
{
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);

    std::ofstream out(file, std::ios::trunc);
    if (!out) return false;

    out << "# Récords: dificultad y mejor puntaje\n";
    for (std::size_t i = 0; i < COUNT; ++i) out << i << ' ' << bests[i] << '\n';
    return static_cast<bool>(out);
}


bool RecordBook::submit(Difficulty difficulty, int score)
{
    int &best = bests[index(difficulty)];
    if (score <= best) return false;
    best = score;
    return true;
}
