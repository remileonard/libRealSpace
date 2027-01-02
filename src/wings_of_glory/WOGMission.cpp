//
//  WOGMission.cpp
//  libRealSpace

#include "WOGMission.h"
#include "WOGArea.h"
#include "WOGMissionParser.h"
#include "WOGProg.h"
#include "WOGState.h"
#include "WOGEntity.h"
#include "WOGPlane.h"
#include "WOGMissionActorsAirship.h"
#include "../strike_commander/SCAIBrain.h"
#include "WOGBrain.h"
#include "WOGPilot.h"
#include "WOGProf.h"
#include "WOGSound.h"

namespace {
// morceaux de COMBAT.ADL (WOG_SON.md § 2)
enum WOGTune : int {
    TUNE_COMBAT = 3,
    TUNE_COMBAT_DAMAGED = 4,
    TUNE_DISASTER = 5,
    TUNE_LANDING = 6,
    TUNE_RETURN = 8,
    TUNE_COMBAT_END = 9,
    TUNE_VICTORY = 12
};
// variable posée par les scripts de mission quand l'objectif est atteint
const uint16_t VARIABLE_OBJECTIVE_DONE = 256;
} // namespace

const char *WOGMission::PLAYER_PLANE_MARK = "PLCH";
const char *WOGMission::DEFAULT_PLAYER_PLANE = "CAMEL";

WOGMission::WOGMission() {
}

WOGMission::WOGMission(std::string missionName, std::unordered_map<std::string, RSEntity *> *objCache) {
    this->mission_name = missionName;
    this->obj_cache = objCache;
    this->loadMission();
    subscription_id = this->messageBus.subscribeEvent(std::bind(&WOGMission::onEvent, this, std::placeholders::_1));
}

std::string WOGMission::playerPlaneName(const std::string &name) {
    if (name != PLAYER_PLANE_MARK) {
        return name;
    }
    WOGState &state = WOGState::getInstance();
    if (!state.flight_from_gameflow) {
        return DEFAULT_PLAYER_PLANE;
    }
    static const uint16_t PLANE_BITS[6] = {
        760,
        761,
        762,
        763,
        764,
        766
    };
    static const char *PLANE_NAMES[6] = {
        "PUP",
        "CAMEL",
        "SPADXIII",
        "SE5A",
        "FOKKDR1",
        "PLANEX"
    };
    for (int i = 0; i < 6; i++) {
        if (state.getVariable(PLANE_BITS[i]) != 0) {
            return PLANE_NAMES[i];
        }
    }
    printf("WOGMission: aucun des bits 760 a 766 pose, l'avion du joueur reste %s\n", name.c_str());
    return name;
}

std::string WOGMission::cockpitFromTable(const std::string &plane) {
    static const char *WOGPLANES[5] = {
        "PUP",
        "CAMEL",
        "SE5A",
        "SPADXIII",
        "FOKKDR1"
    };
    static const char *COCKPITS[5] = {
        "PUPCKPT",
        "CAMLCKPT",
        "SE5ACKPT",
        "SPADCKPT",
        "DR1CKPT"
    };
    for (int i = 0; i < 5; i++) {
        if (plane == WOGPLANES[i]) {
            return COCKPITS[i];
        }
    }
    printf("WOGMission: pas de cockpit pour l'avion %s\n", plane.c_str());
    return "";
}

// Music_LoadSet_66798 : COMBAT.DAT et COMBAT.ADL (ou .MID) de SOUND\, la banque 2 de RSMusic ; au début de la mission
// (fonction 1199Ch), le morceau du chunk TUNE (WOG_SON.md § 2)
void WOGMission::startMusic() {
    printf("WOGMission: musique du vol, banque COMBAT, morceau %d du chunk TUNE\n", (int)this->mission->mission_data.tune);
    SCMission::startMusic();
}

// morceau du vol : combat tant qu'un ennemi est proche, sinon fin de combat
void WOGMission::onMusicUpdate() {
    SCPlane *player_plane = this->player->plane;
    if (player_plane->crached || !this->player->object->alive) {
        return;
    }
    int current = (int)this->Mixer.getMusicID();
    if ((int)this->Mixer.getRequestedMusicID() != current || current == TUNE_DISASTER || (current == TUNE_LANDING && player_plane->on_ground)) {
        return;
    }
    this->music_enemy_flags = this->musicScanEnemies(nullptr);
    if (this->music_enemy_flags == 0) {
        this->musicFallback();
        return;
    }
    this->music_combat_happened = true;
    bool damaged = this->playerDamage() >= MUSIC_HEAVY_DAMAGE;
    int tune = damaged ? TUNE_COMBAT_DAMAGED : TUNE_COMBAT;
    if (tune != current) {
        this->musicRequest(tune, damaged ? "combat, degats >= 30 %" : "ennemi a moins de 10000 m");
    }
}

// bit 0 : avion ennemi, bit 1 : véhicule, Zeppelin ou ballon ennemi
uint8_t WOGMission::musicScanEnemies(SCMissionActors *excluded) {
    uint8_t flags = 0;
    Vector3D player_position = this->player->plane->position;
    for (auto actor : this->actors) {
        if (actor == excluded || actor == this->player || !actor->is_active || actor->is_destroyed || actor->team_id != TEAM_ENEMY) {
            continue;
        }
        if (actor->object == nullptr || actor->object->entity == nullptr || !actor->object->alive) {
            continue;
        }
        Vector3D position = actor->plane != nullptr ? actor->plane->position : actor->object->position;
        if ((position - player_position).Length() >= MUSIC_ENEMY_RANGE) {
            continue;
        }
        if (actor->plane != nullptr) {
            flags |= 1;
        } else if (actor->object->entity->entity_type == EntityType::ground || dynamic_cast<WOGMissionActorsAirship *>(actor) != nullptr) {
            flags |= 2;
        }
    }
    return flags;
}

// plus d'ennemi proche : retour à la base si l'objectif est atteint, sinon fin de combat selon le morceau de la mission
bool WOGMission::musicFallback() {
    int tune = -1;
    const char *reason = "";
    if (WOGState::getInstance().getVariable(VARIABLE_OBJECTIVE_DONE) != 0) {
        tune = TUNE_RETURN;
        reason = "objectif atteint, retour a la base";
    } else if (this->music_combat_happened) {
        tune = TUNE_COMBAT_END + this->mission->mission_data.tune;
        reason = "fin de combat";
    }
    if (tune < 0) {
        return false;
    }
    this->music_combat_happened = false;
    this->music_resume_tune = tune;
    if (tune != (int)this->Mixer.getMusicID()) {
        this->musicRequest(tune, reason);
    }
    return true;
}

bool WOGMission::musicIsPunctuation(int tune) {
    return tune == TUNE_VICTORY;
}

// ennemi abattu par le joueur : fin de combat si c'était le dernier, sinon ponctuation puis reprise du morceau
void WOGMission::playerVictoryMusic(SCMissionActors *victim) {
    uint8_t before = this->music_enemy_flags;
    this->music_enemy_flags = this->musicScanEnemies(victim);
    if (before != 0 && this->music_enemy_flags == 0 && this->musicFallback()) {
        return;
    }
    int wanted = (int)this->Mixer.getRequestedMusicID();
    if (!this->musicIsPunctuation(wanted)) {
        this->music_resume_tune = wanted;
    }
    this->musicRequest(TUNE_VICTORY, "ennemi abattu par le joueur");
}

void WOGMission::updatePlayerMusic() {
    SCPlane *player_plane = this->player->plane;
    bool lost = player_plane->crached || player_plane->ejected || !this->player->object->alive;
    if (lost) {
        if (!this->music_shot_down_requested) {
            this->music_shot_down_requested = true;
            this->music_resume_tune = -1;
            this->requestTune(TUNE_DISASTER, "joueur abattu");
        }
        return;
    }
    bool flying = !player_plane->on_ground;
    bool objective_done = WOGState::getInstance().getVariable(VARIABLE_OBJECTIVE_DONE) != 0;
    if (this->player_was_flying && !flying && !objective_done && this->Mixer.getMusicID() != TUNE_LANDING) {
        this->music_resume_tune = -1;
        this->requestTune(TUNE_LANDING, "atterrissage du joueur");
    }
    this->player_was_flying = flying;
}

void WOGMission::requestTune(int tune, const char *reason) {
    this->musicRequest(tune, reason);
}

// Fonction 40640h : la destruction d'un objet joue l'effet 6, 7 ou 8 selon la taille de son explosion (valeur y du chunk EXPL),
// volume selon la distance à la caméra. Pas de morceau de Strike Commander (SCMission::onActorDestroyed n'est pas appelée).
void WOGMission::onActorDestroyed(SCMissionActors *actor) {
    if (actor->last_hit_by == this->player && actor->team_id == TEAM_ENEMY && this->player->object->alive) {
        this->playerVictoryMusic(actor);
    }
    if (actor->last_hit_by == this->player) {
        this->noteFriendAttacked(actor, "abattu");
    }
    this->addScore(actor);
    this->playExplosionSound(actor);
}

int WOGMission::countEnemies() {
    int enemies = 0;
    for (auto actor : this->actors) {
        if (actor->is_active && actor->object->alive && actor->team_id == TEAM_ENEMY) {
            enemies++;
        }
    }
    return enemies;
}

void WOGMission::noteFriendAttacked(SCMissionActors *victim, const char *reason) {
    if (this->friend_attacked || victim == this->player || victim->team_id != TEAM_FRIEND || !this->player->object->alive) {
        return;
    }
    this->friend_attacked = true;
    printf("WOGMission: allie %s %s par le joueur, faute retenue\n", victim->actor_name.c_str(), reason);
}

float WOGMission::homeDistance() {
    WOGMissionParser *parser = dynamic_cast<WOGMissionParser *>(this->mission);
    Vector3D home = parser->has_home ? parser->homePosition() : this->player->object->position;
    Vector3D position = this->player->plane->position;
    return (position - home).Length();
}

// Mission::landed : l'écran de sortie est ouvert par WOGStrike, son choix donne le code de sortie
void WOGMission::onPlayerLanded() {
    if (this->landing_exit != WOGState::EXIT_NONE) {
        return;
    }
    WOGArea *ground = dynamic_cast<WOGArea *>(this->area);
    uint8_t territory = ground->territoryAt(this->player->plane->position);
    float distance = this->homeDistance();
    this->landing_exit = WOGState::EXIT_LANDED;
    if (territory == WOGArea::TERRITORY_ENEMY) {
        this->landing_exit = WOGState::EXIT_CAPTURED;
    } else if (distance > HOME_RADIUS) {
        this->landing_exit = WOGState::EXIT_FAR_FROM_HOME;
    }
    printf("WOGMission: joueur pose, zone %d, base a %.0f m, sortie %d\n", territory, distance, this->landing_exit);
}

// Mission::play : la faute envers un allié change le code de sortie ; la variable 255 garde le genre d'atterrissage
MissionReport WOGMission::buildReport(const std::string &report_name) {
    bool returned = this->exit_code == WOGState::EXIT_LANDED || this->exit_code == WOGState::EXIT_FAR_FROM_HOME;
    if (this->friend_attacked && returned) {
        this->exit_code = WOGState::EXIT_DISHONOURED;
    } else if (this->friend_attacked && this->exit_code == WOGState::EXIT_KILLED) {
        this->exit_code = WOGState::EXIT_KILLED_DISHONOURED;
    }
    int16_t landing = 0;
    if (this->exit_code == WOGState::EXIT_CAPTURED) {
        landing = 2;
    } else if (this->exit_code == WOGState::EXIT_FAR_FROM_HOME) {
        landing = 1;
    }
    WOGState::getInstance().setVariable(WOGState::VARIABLE_LANDING, landing);
    printf("WOGMission: fin du vol, sortie %d, faute envers un allie %d, variable %d = %d\n", this->exit_code, this->friend_attacked ? 1 : 0, WOGState::VARIABLE_LANDING, landing);
    return SCMission::buildReport(report_name);
}

int WOGMission::hitPoints(SCMissionActors *victim, SCSimulatedObject *weapon) {
    int points = SCMission::hitPoints(victim, weapon);
    if (weapon->shooter == this->player && weapon->obj->entity_type == EntityType::tracer && this->countEnemies() == 0) {
        this->noteFriendAttacked(victim, "touche");
    }
    WOGMissionActorsAirship *airship = dynamic_cast<WOGMissionActorsAirship *>(victim);
    if (airship == nullptr) {
        return points;
    }
    return airship->impactPoints(points);
}

void WOGMission::explodeWreck(SCMissionActors *actor) {
    RSEntity *entity = actor->object->entity;
    if (entity->explos != nullptr && entity->explos->objct != nullptr) {
        this->explosions.push_back(new SCExplosion(entity->explos->objct, actor->object->position));
    }
    this->playExplosionSound(actor);
}

void WOGMission::playExplosionSound(SCMissionActors *actor) {
    if (actor->object == nullptr || actor->object->entity == nullptr || actor->object->entity->explos == nullptr) {
        printf("WOGMission: %s detruit, sans chunk EXPL, pas de son\n", actor->actor_name.c_str());
        return;
    }
    WOGSound *wogSound = dynamic_cast<WOGSound *>(&this->sound);
    if (wogSound == nullptr) {
        printf("WOGMission: %s detruit, pas de WOGSound\n", actor->actor_name.c_str());
        return;
    }
    int16_t size = actor->object->entity->explos->y;
    WOGSound::DigitalEffect effect = WOGSound::explosionEffect(size);
    MemSound *sound = wogSound->digital(effect);
    if (sound == nullptr) {
        printf("WOGMission: %s detruit, son %d absent\n", actor->actor_name.c_str(), (int)effect);
        return;
    }
    Vector3D position = actor->object->position;
    float distance = (position - this->Renderer.getCamera()->getPosition()).Length();
    printf("WOGMission: %s detruit, explosion de taille %d, son %d, distance %.0f m\n", actor->actor_name.c_str(), (int)size, (int)effect, distance);
    this->Mixer.playEffectAt(-1, sound->data, sound->size, position, distance);
}

// Mission::score du jeu (MISSION.CPP) : points de l'objet abattu par le joueur, avec le bonus de son avion
void WOGMission::addScore(SCMissionActors *victim) {
    static const std::unordered_map<std::string, int> points = {
        {"PUP", 1000},
        {"CAMEL", 1200},
        {"SE5A", 1100},
        {"SPADXIII", 1250},
        {"NUPORT28", 1150},
        {"ALBAC3", 1000},
        {"ALBAD3", 1200},
        {"ALBAD5", 1150},
        {"FOKKD7", 1200},
        {"FOKKD72", 1200},
        {"FOKKD7C", 1200},
        {"FOKKD8", 1200},
        {"FOKKDR1", 1200},
        {"JUNKD1", 1200},
        {"PFALZD3", 1200},
        {"BRISF2B", 1100},
        {"DEHAVDH4", 1100},
        {"HALBER", 1100},
        {"ZEPPELIN", 500},
        {"ABALLOON", 500},
        {"GBALLOON", 500}
    };
    static const int OTHER_PLANE_POINTS = 750;
    static const std::unordered_map<std::string, float> bonuses = {
        {"PUP", 38.0f / 256.0f},
        {"CAMEL", 12.0f / 256.0f},
        {"SE5A", 25.0f / 256.0f},
        {"FOKKDR1", 12.0f / 256.0f}
    };
    if (victim == this->player || victim->last_hit_by != this->player) {
        return;
    }
    int value = victim->plane != nullptr ? OTHER_PLANE_POINTS : 0;
    auto found = points.find(victim->object->member_name);
    if (found != points.end()) {
        value = found->second;
    }
    float factor = 1.0f;
    auto bonus = bonuses.find(this->player->object->member_name);
    if (bonus != bonuses.end()) {
        factor += bonus->second;
    }
    WOGState &state = WOGState::getInstance();
    state.mission_score += value * factor;
    printf("WOGMission: %s abattu, %d points x %.3f, score %d\n", victim->object->member_name.c_str(), value, factor, (int)state.mission_score);
}

int WOGMission::countPlanes() {
    int planes = 0;
    for (auto actor : this->actors) {
        if (actor->plane != nullptr && (actor->is_active || actor == this->player)) {
            planes++;
        }
    }
    return planes;
}

// placePos (0xE620) : position de la zone de l'objet
Vector3D WOGMission::activationOrigin(SCMissionActors *actor) {
    return this->mission->mission_data.areas[actor->object->area_id]->position;
}

// Départ dans le repère du joueur : jamais sous 300 m d'altitude (unitStart et unitEnd du jeu)
void WOGMission::placeRelativeToPlayer(SCMissionActors *actor) {
    SCMission::placeRelativeToPlayer(actor);
    if (actor->object->position.y >= MIN_START_ALTITUDE) {
        return;
    }
    printf("WOGMission: %s place a %.0f m, remonte a %.0f m\n", actor->object->member_name.c_str(), actor->object->position.y, MIN_START_ALTITUDE);
    actor->object->position.y = MIN_START_ALTITUDE;
    if (actor->plane != nullptr) {
        actor->plane->y = MIN_START_ALTITUDE;
        actor->plane->on_ground = false;
    }
}

// Avion, pilote et cerveau neufs pour un objet détruit
void WOGMission::rebuildActor(SCMissionActors *actor) {
    if (actor->plane != nullptr) {
        for (auto weapon : actor->plane->weaps_object) {
            this->keepRemovedWeapon(weapon);
        }
        actor->plane->weaps_object.clear();
        if (this->engine_plane == actor->plane) {
            this->engine_plane = nullptr;
        }
        WOGPlane *wog_plane = dynamic_cast<WOGPlane *>(actor->plane);
        if (wog_plane != nullptr) {
            wog_plane->stopEngineSound();
        }
        delete actor->brain;
        actor->brain = nullptr;
        delete actor->plane;
        actor->plane = nullptr;
        delete actor->pilot;
        actor->pilot = nullptr;
        if (actor->object->placement != 0) {
            this->placeRelativeToPlayer(actor);
        }
        actor->brain = new WOGBrain(actor);
        this->createAiPlane(actor);
    }
    WOGMissionActorsAirship *airship = dynamic_cast<WOGMissionActorsAirship *>(actor);
    if (airship != nullptr) {
        airship->restore();
    }
    actor->kill_counted = false;
    actor->is_destroyed = false;
    actor->object->alive = true;
    actor->health = actor->object->entity->health;
    actor->target = nullptr;
    actor->attacker = nullptr;
    actor->last_hit_by = nullptr;
    actor->weapon_shooted_at_me = nullptr;
    actor->current_target = SCMissionActors::NO_TARGET;
    actor->current_command = OP_NOOP;
    actor->current_command_executed = false;
    actor->override_progs.clear();
}

// un avion détruit ou retiré de la mission n'est plus simulé : son moteur se tait ici
void WOGMission::update() {
    SCMission::update();
    for (auto actor : this->actors) {
        WOGPlane *plane = dynamic_cast<WOGPlane *>(actor->plane);
        if (plane != nullptr && !plane->isEngineHeard()) {
            plane->stopEngineSound();
        }
    }
}

// ordre du joueur à tous les ailiers dont il est le chef
void WOGMission::orderWingmen(WOGWingOrder order) {
    int heard = 0;
    for (auto actor : this->actors) {
        if (actor == this->player || !actor->is_active || actor->is_destroyed || actor->plane == nullptr || actor->plane->ejected) {
            continue;
        }
        WOGBrain *brain = dynamic_cast<WOGBrain *>(actor->brain);
        if (brain != nullptr && brain->receiveWingOrder(order, this->player)) {
            heard++;
        }
    }
    printf("WOGMission: ordre %d aux ailiers, %d l'ont recu\n", (int)order, heard);
}

void WOGMission::restartActor(int id) {
    for (auto actor : this->actors) {
        if (actor->actor_id != id) {
            continue;
        }
        int planes = this->countPlanes();
        if (actor->is_active || planes >= MAX_PLANES) {
            printf("WOGMission: objet %d pas remis en jeu, actif %d, %d avions\n", id, actor->is_active ? 1 : 0, planes);
            return;
        }
        printf("WOGMission: objet %d %s remis en jeu, detruit %d, %d avions\n", id, actor->object->member_name.c_str(), actor->is_destroyed ? 1 : 0, planes);
        if (actor->is_destroyed) {
            this->rebuildActor(actor);
        }
        this->player->activateTarget((uint8_t)id);
        return;
    }
}

static const int AI_CRUISE_MARGIN_MS = 5;

RSEntity *WOGMission::createEntity() {
    return new WOGEntity();
}

SCProg *WOGMission::createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) {
    return new WOGProg(actor, prog, this, prog_id);
}

SCPlane *WOGMission::createPlane(MISN_PART *part) {
    WOGEntity *wogEntity = dynamic_cast<WOGEntity *>(part->entity);
    // chargement de la mission (WPNS, WPNG ou WPNB), lu par WOGPlane::InitLoadout
    if (wogEntity != nullptr) {
        wogEntity->selectLoadout(this->loadout_type);
    }
    return new WOGPlane(this->area, part);
}

RSProf *WOGMission::LoadProfile(std::string name) {
    WOGProf *profile = new WOGProf();
    std::string filename = Assets.intel_root_path + name + ".IFF";
    TreEntry *profile_tre = Assets.GetEntryByName(filename);
    if (profile_tre == nullptr) {
        printf("Unable to load profile %s\n", name.c_str());
        delete profile;
        return nullptr;
    }
    profile->InitFromRAM(profile_tre->data, profile_tre->size);
    return profile;
}

WOGIntel *WOGMission::intelOf(SCMission *mission) {
    WOGMission *wogMission = dynamic_cast<WOGMission *>(mission);
    if (wogMission == nullptr) {
        return nullptr;
    }
    return &wogMission->wog_intel;
}

void WOGMission::applyIntel() {
    for (auto actor : this->actors) {
        if (actor->plane == nullptr || actor->profile == nullptr || actor->object == nullptr) {
            continue;
        }
        WOGEntity *entity = dynamic_cast<WOGEntity *>(actor->object->entity);
        if (entity == nullptr || entity->wog_jdyn == nullptr || entity->jdyn == nullptr) {
            continue;
        }
        int skill = WOGProf::skillClassOf(actor->profile);
        entity->jdyn->ai_speed_max = (int16_t)this->wog_intel.pursuit_speed[skill];
        entity->jdyn->ai_speed_min = (int16_t)entity->wog_jdyn->ai_speed_ms;
        entity->jdyn->ai_speed_cruise = (int16_t)(entity->wog_jdyn->ai_speed_ms + AI_CRUISE_MARGIN_MS);
        printf("WOGMission: IA %s, classe %d, vitesses %d / %d / %d m/s\n", actor->actor_name.c_str(), skill, entity->jdyn->ai_speed_min, entity->jdyn->ai_speed_cruise, entity->jdyn->ai_speed_max);
    }
}

float WOGMission::minAirSpeed(SCPlane *plane) {
    WOGPlane *wogPlane = dynamic_cast<WOGPlane *>(plane);
    if (wogPlane == nullptr) {
        return SCMission::minAirSpeed(plane);
    }
    return wogPlane->stallSpeed();
}

SCPilot *WOGMission::createPilot() {
    return new WOGPilot();
}

static bool isAirship(MISN_PART *part) {
    WOGEntity *entity = dynamic_cast<WOGEntity *>(part->entity);
    return entity != nullptr && entity->flies();
}

void WOGMission::loadMission() {
    this->difficulty = Config::getInstance().getInt("Gameplay", "difficulty", 0);
    std::string miss_file_name = Assets.mission_root_path + this->mission_name;
    std::transform(miss_file_name.begin(), miss_file_name.end(), miss_file_name.begin(), ::toupper);
    TreEntry *mission_tre = Assets.GetEntryByName(miss_file_name.c_str());
    if (mission_tre == nullptr) {
        printf("WOGMission: mission %s absente\n", miss_file_name.c_str());
        return;
    }
    
    this->mission = new WOGMissionParser();
    this->mission->InitFromRAM(mission_tre->data, mission_tre->size);
    this->loadout_type = WOGMissionParser::readLoadoutType(mission_tre->data, mission_tre->size);
    WOGState &state = WOGState::getInstance();
    state.mission_score = 0.0f;
    if (state.instant_plan.has_value() && state.instant_plan->missionFile() == this->mission_name) {
        state.instant_plan->applyTo(this->mission);
    }

    TreEntry *intel_tre = Assets.GetEntryByName(Assets.intel_root_path + "INTEL.IFF");
    if (intel_tre != nullptr) {
        this->wog_intel.InitFromRAM(intel_tre->data, intel_tre->size);
    }
    this->wog_intel.fillStrikeIntel(this->intel);

    std::string area_filename = Assets.mission_root_path + this->mission->mission_data.world_filename + ".IFF";
    std::transform(area_filename.begin(), area_filename.end(), area_filename.begin(), ::toupper);
    this->world = new RSWorld();
    TreEntry *treEntry = NULL;
    treEntry = Assets.GetEntryByName(area_filename.c_str());
    if (treEntry != NULL) {
        this->world->InitFromRAM(treEntry->data, treEntry->size);
    }
    if (this->world->has_light) {
        Renderer.setObjectLight(this->world->light_ambient_weight, this->world->light_weight,
                                this->world->light_direction[0], this->world->light_direction[1],
                                this->world->light_direction[2]);
    }
    
    std::string area_fn = "..\\..\\DATA\\TERRAIN\\" + this->world->tera + ".PAK";
    std::transform(area_fn.begin(), area_fn.end(), area_fn.begin(), ::toupper);
    WOGArea *wogArea = new WOGArea();
    wogArea->InitFromWOGFileName(area_fn);
    this->area = wogArea;
    this->area->craters_enabled = Config::getInstance().getBool("Game", "craters", true);

    Renderer.InvalidateAABBCache();
    Renderer.PrecomputeAABBs(this->area, 0, 1);

    for (auto &area_entity : this->area->objects) {
        area_entity.entity = LoadEntity(area_entity.name);
    }
    for (auto scene : this->mission->mission_data.scenes) {
        this->scenes.push_back(new SCMissionScene(this, scene));
    }
    int cpt_actor = 0;
    for (auto part : mission->mission_data.parts) {
        int search_id = 0;
        
        part->member_name = playerPlaneName(part->member_name);
        if (part->entity == nullptr) {
            part->entity = LoadEntity(part->member_name);
        }
        if (part->entity == nullptr) {
            
            part->entity = this->ownEntity(this->createEntity());
            part->entity->name = part->member_name;
            part->entity->entity_type = EntityType::ornt;
            part->entity->health = 50;
            printf("WOGMission: objet %d %s sans fichier objet, entite vide\n", part->id, part->member_name.c_str());
        }
        for (auto cast : mission->mission_data.casting) {
            if (part->id == search_id) {
                SCMissionActors *actor = nullptr;
                if (cast->actor == "PLAYER") {
                    actor = new SCMissionActorsPlayer();
                    if (part->area_id != 255 && part->placement == 0) {
                        Vector3D correction = this->mission->mission_data.areas[part->area_id]->position;
                        part->position.x += correction.x;
                        part->position.y += correction.y;
                        part->position.z += correction.z;
                    }
                } else if (cast->actor == "STRIBASE") {
                    actor = new SCMissionActorsStrikeBase();
                } else if (part->entity != nullptr && part->entity->entity_type == EntityType::swpn) {
                    actor = new SCMissionActorsSwpn();
                } else if (part->entity != nullptr && part->entity->entity_type == EntityType::ground) {
                    actor = new SCMissionActorsGround(VEHICLE_MAX_SPEED);
                } else if (isAirship(part)) {
                    actor = new WOGMissionActorsAirship();
                } else {
                    actor = new SCMissionActors();
                }
                if (cast->actor == "TEAM0") {
                    cast->actor = GameState.wingman;
                }
                actor->team_id = part->team;
                actor->actor_name = cast->actor;
                actor->actor_id = part->id;
                actor->object = part;
                actor->health = part->entity->health;
                actor->profile = this->LoadProfile(cast->actor);
                if (actor->profile != nullptr) {
                    this->profiles.push_back(actor->profile);
                }
                actor->mission = this;
                if (isAirship(part)) {
                    static_cast<WOGMissionActorsAirship *>(actor)->setUp();
                }
                if (actor->object->on_is_activated != 255) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_is_activated]) {
                        actor->on_is_activated.push_back(op);
                    }
                }
                if (actor->object->on_is_destroyed != 255) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_is_destroyed]) {
                        actor->on_is_destroyed.push_back(op);
                    }
                }
                if (actor->object->on_missions_init != 255) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_missions_init]) {
                        actor->on_mission_start.push_back(op);
                    }
                }
                if (actor->object->on_mission_update != 255) {
                    for (auto op : *this->mission->mission_data.prog[actor->object->on_mission_update]) {
                        actor->on_update.push_back(op);
                    }
                }

                if (actor->profile != nullptr && actor->profile->ai.isAI) {
                    actor->brain = new WOGBrain(actor);
                    if (actor->profile->ai.goal.size() > 0 && part->entity->jdyn == nullptr) {
                        printf("WOGMission: objet %d %s sans modele de vol d'avion (Zeppelin, ballon), pas de pilote\n", part->id, part->member_name.c_str());
                    } else if (actor->profile->ai.goal.size() > 0) {
                        this->createAiPlane(actor);
                    }
                    this->actors.push_back(actor);
                } else if (actor->profile != nullptr && cast->actor == "PLAYER") {
                    this->createPlayer(actor);
                } else {
                    this->actors.push_back(actor);
                }
                cpt_actor++;
                break;
            }
            search_id++;
        }
    }
    for (auto area_actor : this->area->objects) {
        SCMissionActors *actor = nullptr;
        if (area_actor.entity != nullptr && area_actor.entity->entity_type == EntityType::swpn) {
            actor = new SCMissionActorsSwpn();
        } else {
            actor = new SCMissionActors();
        }
        MISN_PART *part = new MISN_PART();
        this->added_parts.push_back(part);
        part->id = cpt_actor++;
        part->member_name = area_actor.name;
        part->member_name_destroyed = area_actor.destroyedName;
        part->entity = area_actor.entity;
        part->position = area_actor.position;
        actor->actor_name = area_actor.name;
        actor->health = area_actor.entity->health;
        actor->plane = nullptr;
        actor->pilot = nullptr;
        actor->actor_id = part->id;
        actor->object = part;
        actor->profile = nullptr;
        actor->is_active = true;
        actor->is_hidden = false;
        actor->team_id = 255; // by default set it to enemy
        if (area_actor.entity == nullptr) {
            continue;
        }
        actor->mission = this;
        if (actor->object->entity->entity_type == EntityType::rnwy) {
            for (auto runway : this->area->objectOverlay) {
                Vector3D pos = actor->object->position;

                if (pos.x >= runway.lx && pos.x <= runway.hx &&
                    pos.z >= runway.ly && pos.z <= runway.hy) {

                    float width = std::abs(runway.lx - runway.hx);
                    float length = std::abs(runway.ly - runway.hy);

                    float angle = std::atan2(runway.ly - runway.hy,
                                             runway.lx - runway.hx);

                    actor->object->entity->bb.min.x = -width / 2.0f;
                    actor->object->entity->bb.max.x = width / 2.0f;
                    actor->object->entity->bb.min.y = -5;
                    actor->object->entity->bb.max.y = 5;
                    actor->object->entity->bb.min.z = -length / 2.0f;
                    actor->object->entity->bb.max.z = length / 2.0f;

                    actor->object->azymuth = angle * 180.0f / M_PI;

                    break;
                }
            }
        }
        this->actors.push_back(actor);
    }
    for (auto member : this->mission->mission_data.team) {
        MISN_PART *part = this->mission->mission_data.parts[member];
        int id = part->id;
        for (auto actor : this->actors) {
            if (actor->actor_id == id) {
                this->friendlies.push_back(actor);
            }
            if (actor->object == part) {
                this->team.push_back(actor);
            }
        }
    }
    for (auto enemis : this->actors) {
        if (std::find(this->friendlies.begin(), this->friendlies.end(), enemis) == this->friendlies.end()) {
            this->enemies.push_back(enemis);
        }
    }
    this->applyDifficulty();
    this->applyIntel();
    if (this->player->on_is_activated.size() > 0) {
        SCProg *p = this->createProg(this->player, this->player->on_is_activated, this->player->object->on_is_activated);
        p->execute();
        delete p;
    }
    if (this->player->on_mission_start.size() > 0 && this->player->prog_executed == false) {
        SCProg *p = this->createProg(this->player, this->player->on_mission_start, this->player->object->on_missions_init);
        p->execute();
        delete p;
        this->player->prog_executed = true;
    }
    for (auto spot : this->mission->mission_data.spots) {
        spot->origin = {
            spot->position.x,
            spot->position.y,
            spot->position.z
        };
        if (spot->area_id >= 0 && (size_t)spot->area_id < this->mission->mission_data.areas.size()) {
            AREA *ar = this->mission->mission_data.areas[spot->area_id];
            spot->position += ar->position;
        }
    }

    if (this->player != nullptr && this->player->plane != nullptr) {
        this->camera_director->init(this->world, this->player);
    }
    this->startScenes();
}
