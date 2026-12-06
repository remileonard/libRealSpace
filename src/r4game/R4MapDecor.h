//
//  R4MapDecor.h
//  libRealSpace
//
//  Le décor d'une carte propre à un jeu (forêts, bâtiments…), installé sur le R4Renderer par le jeu (R4Renderer::setMapDecor).
//
#pragma once

#include "r4/math.h"
#include "r4/scene/node.h"

#include <cstddef>
#include <vector>

class R4Renderer;
class RSArea;

class R4MapDecor {
public:
    virtual ~R4MapDecor() = default;
    // appelée par R4Renderer::useArea quand la carte ou keepOut change : forests et buildings reçoivent ses nœuds (laissés
    // tels quels pour rien) ; keepOut : x, z, rayon en libRealSpace où ne va ni arbre ni bâtiment
    virtual void build(R4Renderer &renderer, RSArea *area, const std::vector<r4::Vec3> &keepOut, r4::scene::NodePtr &forests, size_t &trees, r4::scene::NodePtr &buildings, size_t &buildingCount) = 0;
    // la carte est quittée : ce qu'elle avait chargé est libéré
    virtual void release() {
    }
};
