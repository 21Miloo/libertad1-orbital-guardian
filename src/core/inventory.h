#ifndef INVENTORY_H
#define INVENTORY_H

#include <array>

// Enum y no un bool suelto por pieza: un solo método sirve para todas y Total da el tamaño del arreglo
enum class SatellitePart {

    Structure,
    PowerSystem,
    CommunicationSystem,
    GuidanceSystem,
    PropulsionSystem,
    OnboardComputer,
    ThermalSystem,
    Total                // no es pieza: cuenta las anteriores

};

enum class PlayerUpgrade {

    Blaster,   // disparo doble
    Shield,    // absorbe un golpe y recarga
    Booster,   // empuje mayor que la gravedad
    Total
};


// Puente entre niveles: el nivel 1 lo llena, el nivel 2 solo lo lee (const&)
class Inventory {

private:

    std::array<bool, static_cast<std::size_t>(SatellitePart::Total)> collectedParts{};   // {}: todo en false
    std::array<bool, static_cast<std::size_t>(PlayerUpgrade::Total)> unlockedUpgrades{};


public:

    Inventory();

    // .at() y no []: un índice inválido (p. ej. Total) lanza out_of_range en vez de corromper memoria
    void collectPart(SatellitePart part);
    bool isCollected(SatellitePart part) const;
    std::size_t collectedCount() const;   // HUD "4/7"
    bool isComplete() const;              // condición para pasar al nivel 2
    void reset();


    void unlockUpgrade(PlayerUpgrade upgrade);
    bool hasUpgrade(PlayerUpgrade upgrade) const;

};

#endif // INVENTORY_H
