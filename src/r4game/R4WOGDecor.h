//
//  R4WOGDecor.h
//  libRealSpace
//
//  Le décor des cartes de Wings of Glory sur R4nkine : arbres de OBJECTS\TREES.IFF sur les cases vertes, maisons sur les
//  cases de ville, talus des tranchées (r4bridge/R4WOGWorld). Réglages : section [WOGR4] de la configuration.
//
#pragma once

#include "R4MapDecor.h"

#include <string>

class RSEntity;

class R4WOGDecor : public R4MapDecor {
public:
    R4WOGDecor();
    ~R4WOGDecor() override;
    void build(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, r4::scene::NodePtr &forests, size_t &trees, r4::scene::NodePtr &buildings, size_t &buildingCount) override;
    void release() override;

protected:
    // [WOGR4] : taille des arbres (x la valeur de TREES.IFF), bosquets par km² (x forest_density), arbres et rayon d'un bosquet,
    // part du premier type (vert),
    // tronc (part de la hauteur), densité des maisons, hauteur et pente des talus des tranchées (mètres)
    struct Settings {
        float treeScale = 0.7f;
        float grovesPerKm2 = 6.0f;
        float groveTreesMin = 8.0f;
        float groveTreesMax = 25.0f;
        float groveRadiusMin = 30.0f;
        float groveRadiusMax = 80.0f;
        float firstTreeShare = 0.9f;
        float trunkHeight = 0.3f;
        float trunkWidth = 0.12f;
        float houseDensity = 1.0f;
        float trenchHeight = 1.2f;
        float trenchSlope = 5.0f;
    };
    Settings settings;
    // les modèles des maisons, chargés pour la carte
    std::vector<RSEntity *> houseEntities;

    static float number(const char *key, float fallback);
    void readSettings();
    RSEntity *loadObject(const std::string &name);
    r4::scene::NodePtr makeForests(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, size_t &trees);
    r4::scene::NodePtr makeHouses(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, size_t &houses);
    r4::scene::NodePtr makeTrenches(R4Renderer &renderer, RSArea *area, size_t &trenches);
};
