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
    // bosquets par km² (x density) ; le bruit en met de 0,2 à 2 fois plus selon qu'on est hors des bois ou dedans
    float grovesPerKm2 = 6.0f;
    // arbres d'un bosquet et son rayon (mètres), tirés entre ces bornes ; écart minimal entre deux arbres (mètres)
    int groveTreesMin = 8;
    int groveTreesMax = 25;
    float groveRadiusMin = 30.0f;
    float groveRadiusMax = 80.0f;
    float treeSpacing = 4.0f;
    // classe de sol et texture des cases vertes
    int greenClass = 2;
    int greenImage = 100;
    int typeCount = 2;
    // part du premier type d'arbre (le vert de TREES.IFF) ; le reste va aux autres types
    float firstTypeShare = 0.9f;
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
// Talus de la texture d'une case de tranchée : le tracé est l'ensemble des pixels plus sombres que 0,65 fois la luminosité
// médiane (morceaux d'au moins 30 pixels), réduit à sa ligne médiane (Zhang-Suen), suivi en polylignes lissées ; de chaque
// côté, un talus en pente : bord intérieur raide jusqu'à la crête de hauteur height, au bord du tracé, puis pente jusqu'au sol
// sur slope mètres. Repère de la case : x vers l'est, z vers le sud, de 0 à cellSize (Y vers le haut).
std::shared_ptr<r4::assets::Model> trenchModel(RSImage *image, const VGAPalette &palette, float cellSize, float height, float slope, const std::string &name);

std::vector<ForestChunk> wogForestChunks(RSArea *area, const WOGForestSettings &settings);
// bilan du placement des arbres (traces)
struct WOGForestStats {
    size_t groves = 0;
    size_t tried = 0;
    size_t offGreen = 0;
    size_t keptOut = 0;
    size_t planted = 0;
};

void plantWOGForest(RSArea *area, const WOGForestSettings &settings, ForestChunk &chunk, WOGForestStats &stats);
// une image d'arbre sur deux plans verticaux croisés, sa base à l'origine, de hauteur height (Y vers le haut)
// trunkHeight, trunkWidth : hauteur et largeur du tronc, en part de la hauteur de l'arbre
std::shared_ptr<r4::assets::Model> imageTreeModel(RLEShape *shape, const VGAPalette &palette, float height, float trunkHeight, float trunkWidth, const std::string &name);

} // namespace r4bridge
