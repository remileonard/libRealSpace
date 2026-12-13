//
//  R4Fit.h
//  libRealSpace
//
//  A replacement model (./assets/DATA/OBJECTS) put on the entity of the game it replaces: its axes, its size and its place, found
//  from the surfaces of the two.
//
#pragma once

#include "r4/assets/model.h"

#include <string>

class RSEntity;

namespace r4bridge {

struct Fit {
    // from the model (after the turn of its loader to Z up, then back to Y up) to the axes of the game: one of the 24 turns between the
    // axes, a uniform scale that gives it the length of the entity (its longest side), and a translation
    r4::Mat4 matrix{1.0f};
    // false: the model is already in the axes of the game and at its length within 5 %; matrix is then the identity
    bool changed = false;
    std::string report;
};

// the turn that puts the surface of the model nearest the surface of the entity (points on their triangles), the scale from the length,
// then the translation by a few steps of closest points
Fit fitReplacement(const RSEntity &entity, const r4::assets::Model &model);

} // namespace r4bridge
