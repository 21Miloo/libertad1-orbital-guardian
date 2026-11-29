#include "inventory.h"
#include <algorithm>


Inventory::Inventory() = default;


void Inventory::collectPart(SatellitePart part){

    std::size_t index = static_cast<std::size_t>(part);
    collectedParts.at(index) = true;

}

bool Inventory::isCollected(SatellitePart part) const {

    std::size_t index = static_cast<std::size_t>(part);
    bool value = collectedParts.at(index);

    return value;
}

std::size_t Inventory::collectedCount() const {

    return static_cast<std:: size_t>(std:: count(collectedParts.begin(), collectedParts.end(), true));

}

bool Inventory::isComplete() const{

  const bool hasAllParts = collectedCount() == collectedParts.size();

    return hasAllParts;
}


void Inventory:: reset(){

    collectedParts.fill(false);
    unlockedUpgrades.fill(false);

}


void Inventory::unlockUpgrade(PlayerUpgrade upgrade){

    std::size_t index = static_cast<std::size_t>(upgrade);
    unlockedUpgrades.at(index) = true;


}

bool Inventory::hasUpgrade(PlayerUpgrade upgrade) const {

    std::size_t index = static_cast<std::size_t>(upgrade);
    bool value = unlockedUpgrades.at(index);

    return value;

}








