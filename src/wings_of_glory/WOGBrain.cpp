//
//  WOGBrain.cpp
//  libRealSpace

#include "../strike_commander/precomp.h"
#include "WOGBrain.h"
#include "WOGIntel.h"
#include "WOGMission.h"
#include "WOGProf.h"

namespace {
const uint8_t MASK_FLYING_LIMIT = 6;
const uint8_t MASK_LOW_SKILL = 7;
const uint8_t MASK_HIGH_SKILL = 3;
} // namespace

WOGBrain::WOGBrain(SCMissionActors *owner)
    : SCAIBrain(owner) {
    if (owner->profile == nullptr) {
        return;
    }
    if (owner->profile->ai.atrb.FL < MASK_FLYING_LIMIT) {
        this->retarget.mask = MASK_LOW_SKILL;
    } else {
        this->retarget.mask = MASK_HIGH_SKILL;
    }
}

WOGIntel *WOGBrain::intel() {
    return WOGMission::intelOf(this->owner->mission);
}

int WOGBrain::skillClass() {
    return WOGProf::skillClassOf(this->owner->profile);
}

float WOGBrain::floorAltitude() {
    WOGIntel *wogIntel = this->intel();
    if (wogIntel == nullptr) {
        return SCAIBrain::floorAltitude();
    }
    return this->owner->plane->groundlevel + (float)wogIntel->floor_altitude[this->skillClass()];
}

bool WOGBrain::tooLow() {
    WOGIntel *wogIntel = this->intel();
    if (wogIntel == nullptr) {
        return SCAIBrain::tooLow();
    }
    return this->owner->plane->y < this->floorAltitude();
}

// les regles de la radio de Strike Commander (SCAIBrain::say) ne sont pas etablies pour Wings of Glory : le message part tel quel
bool WOGBrain::say(uint8_t message, bool urgent) {
    return owner->setMessage(message);
}

// les evenements radio de Strike Commander ne sont pas etablis pour ce jeu
void WOGBrain::noteHit(SCSimulatedObject *weapon, SCMissionActors *shooter) {
}

void WOGBrain::radioEvents() {
}

void WOGBrain::abandonPlane(float damage) {
    SCMissionActors *player = this->playerActor();
    if (player != nullptr && player->team_id == owner->team_id) {
        this->say(9, true);
    }
    printf("AI %s#%d ejects (damage %.0f%%)\n", owner->actor_name.c_str(), owner->actor_id, damage * 100.0f);
    owner->plane->ejected = true;
    owner->plane->object->alive = false;
}
