//
//  R4WOGWorld.h
//  libRealSpace
//
//  Décor de Wings of Glory pour R4nkine : arbres de OBJECTS\TREES.IFF (une image par type, sur deux plans croisés), posés
//  en bois et clairières sur les cases vertes de la carte (classe 2, texture d'herbe 100 de TXMPACK.PAK).
//
#pragma once

#include "R4Bridge.h"
#include "R4World.h"

class RSArea;
class RLEShape;
class RSImage;

namespace r4bridge {

struct WOGForestSettings {
    float density = 1.0f;
    // arbres par km² au cœur d'un bois (le bruit fait les bois et les clairières)
    float perKm2 = 250.0f;
    // classe de sol et texture des cases vertes
    int greenClass = 2;
    int greenImage = 100;
    int typeCount = 2;
    float chunk = 2000.0f;
    // x, z, rayon (libRealSpace)
    std::vector<r4::Vec3> keepOut;
    uint32_t seed = 1;
};

// Maisons sur les cases de ville : textures 66 à 75 (villages et villes) en maisons intactes, 76 à 81 (villes en ruine) en
// maisons détruites ; jamais à moins de keepOut d'un objet, ni sur une autre maison.
struct WOGHouseSettings {
    // rayon d'emprise de chaque modèle, en mètres, dans l'ordre des listes de modèles
    std::vector<float> intactRadius;
    std::vector<float> ruinedRadius;
    // x, z, rayon (libRealSpace)
    std::vector<r4::Vec3> keepOut;
    float density = 1.0f;
    uint32_t seed = 3;
};

struct WOGHouse {
    bool ruined = false;
    int model = 0;
    r4::scene::Placement placement;
};

std::vector<WOGHouse> wogHouses(RSArea *area, const WOGHouseSettings &settings);

// Une case de tranchée (GTRNCH, textures 148 à 161 ; ATRNCH, 210 à 223) : sa texture et son coin (x, z minimaux).
struct WOGTrenchCell {
    int image = 0;
    r4::Vec3 corner;
};

std::vector<WOGTrenchCell> wogTrenchCells(RSArea *area);
// Parapets de terre de la texture d'une case de tranchée : le tracé est l'ensemble des pixels plus sombres que 0,65 fois la
// luminosité médiane (morceaux d'au moins 30 pixels) ; un bloc de hauteur height sur chaque pixel qui le borde. Repère de
// la case : x vers l'est, z vers le sud, de 0 à cellSize (Y vers le haut).
std::shared_ptr<r4::assets::Model> trenchModel(RSImage *image, const VGAPalette &palette, float cellSize, float height, const std::string &name);

std::vector<ForestChunk> wogForestChunks(RSArea *area, const WOGForestSettings &settings);
void plantWOGForest(RSArea *area, const WOGForestSettings &settings, ForestChunk &chunk);
// une image d'arbre sur deux plans verticaux croisés, sa base à l'origine, de hauteur height (Y vers le haut)
std::shared_ptr<r4::assets::Model> imageTreeModel(RLEShape *shape, const VGAPalette &palette, float height, const std::string &name);

} // namespace r4bridge
