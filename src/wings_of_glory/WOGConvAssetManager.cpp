//
//  WOGConvAssetManager.cpp
//  libRealSpace
//
//  Données des conversations de Wings of Glory (IMPL_WOG_DEROULEMENT.md).
//
#include "WOGConvAssetManager.h"
#include <cstdlib>

void WOGConvAssetManager::BuildDB(void) {
    ConvAssetManager::BuildDB();
    TreEntry *entry = Assets.GetEntryByName(Assets.optshps_filename);
    if (entry != nullptr) {
        this->wwiShps.InitFromRAM("WWISHPS.PAK", entry->data, entry->size);
    }
}

std::string WOGConvAssetManager::wwiFigureName(int entry) {
    return "WWISHPS" + std::to_string(entry);
}

// Comme ConvAssetManager::makeFigure, avec l'entrée de WWISHPS.PAK : un PAK d'images, ou une suite d'images. Aucune
// palette n'est ajoutée pour ces figures (paletteID nul ; WOGConvPlayer::applyGroupPalette ne la lit pas).
std::string WOGConvAssetManager::addWWIFigure(const std::string &scriptName) {
    std::string digits = scriptName.empty() ? scriptName : scriptName.substr(0, scriptName.size() - 1);
    int number = atoi(digits.c_str());
    std::string name = wwiFigureName(number);
    if (this->figures.count(name) > 0) {
        return name;
    }
    PakEntry *entry = this->wwiShps.GetEntry(number);
    if (entry == nullptr || entry->size == 0) {
        printf("WOG CONV: figure %s, entree %d de WWISHPS.PAK absente\n", scriptName.c_str(), number);
        return name;
    }
    CharFigure *figure = new CharFigure();
    figure->name = name;
    figure->paletteID = 0;
    RSImageSet *shapes = new RSImageSet();
    PakArchive *pak = new PakArchive();
    pak->InitFromRAM("WWISHPS", entry->data, entry->size);
    if (pak->GetNumEntries() > 0) {
        shapes->InitFromSubPakEntry(pak);
        figure->image_offset = 0;
    } else {
        shapes->InitFromPakEntry(entry);
        figure->image_offset = 1;
    }
    figure->appearances = shapes;
    this->figures[name] = figure;
    return name;
}
