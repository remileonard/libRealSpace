#pragma once
#include "../strike_commander/precomp.h"
#include "PSEntity.h"

// Officier d'appontage (objet LSO) : personnage debout sur le pont, appelé par « Request Landing », dont l'image donne le
// signal au pilote (LandingOfficer_Update_B11C2).
class PSLandingOfficer {
public:
    // Rang de l'image dans LSO.IFF.
    enum Signal {
        SIGNAL_GOOD = 0,
        SIGNAL_LOW = 2,
        SIGNAL_WAVE_OFF = 3,
        SIGNAL_LEFT = 4,
        SIGNAL_RIGHT = 5,
        SIGNAL_HIGH = 6
    };
    PSLandingOfficer(PSEntity *entity, SCMissionActors *carrier, SCMissionActors *pilot);
    void update();
    void render();
    Signal signal{ SIGNAL_GOOD };
    float distance{ 0.0f };

private:
    static constexpr float WAVE_OFF_DEG = 20.0f;
    static constexpr float SIZE_PER_METRE = 1.0f / 8.0f;
    // Demi-diagonale en pixels des 16 images (93 x 82), avec la longueur approchée du jeu.
    static constexpr float IMAGE_RADIUS = 56.0f;
    PSEntity *entity{ nullptr };
    SCMissionActors *carrier{ nullptr };
    SCMissionActors *pilot{ nullptr };
    std::unordered_map<int, unsigned int> textures;
    Vector3D toShip(Vector3D world);
    Vector3D standPosition();
    Signal chooseSignal();
    static const char *signalName(Signal signal);
};
