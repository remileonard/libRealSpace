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
#include "../strike_commander/SCAIBrain.h"
#include "WOGBrain.h"
#include "WOGPilot.h"
#include "WOGProf.h"
#include "WOGSound.h"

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

std::string WOGMission::cockpitName(const std::string &plane) {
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

void WOGMission::onMusicUpdate() {
}

void WOGMission::requestTune(int tune, const char *reason) {
    this->musicRequest(tune, reason);
}

// Fonction 40640h : la destruction d'un objet joue l'effet 6, 7 ou 8 selon la taille de son explosion (valeur y du chunk EXPL),
// volume selon la distance à la caméra. Pas de morceau de Strike Commander (SCMission::onActorDestroyed n'est pas appelée).
void WOGMission::onActorDestroyed(SCMissionActors *actor) {
    // fonction 52EACh (« YOU HAVE BEEN SHOT DOWN ») : morceau 5
    if (actor == this->player) {
        this->requestTune(5, "joueur abattu");
    }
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

static const int AI_CRUISE_MARGIN_MS = 5;

RSEntity *WOGMission::createEntity() {
    return new WOGEntity();
}

SCProg *WOGMission::createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) {
    return new WOGProg(actor, prog, this, prog_id);
}

SCPlane *WOGMission::createPlane(MISN_PART *part) {
    RSEntity *entity = part->entity;
    BoudingBox *box = entity->GetBoudingBpx();
    float halfSpan = (box->max.z - box->min.z) / 2.0f;
    float maxG = 0.0f;
    float fuelKg = 0.0f;
    float rollRate = 0.0f;
    float pitchRate = 0.0f;
    WOGEntity *wogEntity = dynamic_cast<WOGEntity *>(entity);
    // chargement de la mission (WPNS, WPNG ou WPNB), lu par WOGPlane::InitLoadout
    if (wogEntity != nullptr) {
        wogEntity->selectLoadout(this->loadout_type);
    }
    if (wogEntity != nullptr && wogEntity->wog_jdyn != nullptr) {
        maxG = (float)wogEntity->wog_jdyn->max_g;
        fuelKg = wogEntity->wog_jdyn->fuel_kg;
        rollRate = wogEntity->wog_jdyn->max_roll_rate_dps;
        pitchRate = (float)wogEntity->wog_jdyn->max_alpha_command_deg;
    }
    return new WOGPlane(maxG, -maxG / 2.0f, 40.0f, 60.0f, pitchRate, rollRate, entity->wing_area, (float)entity->weight_in_kg, fuelKg, 0.0f, halfSpan, 0.83f, 0, this->area, part->position.x, part->position.y, part->position.z);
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

void WOGMission::createAiPlane(SCMissionActors *actor) {
    MISN_PART *part = actor->object;
    actor->pilot = new WOGPilot();
    actor->pilot->actor = actor;
    actor->plane = this->createPlane(part);
    actor->plane->yaw = (360 - part->azymuth) * 10.0f;
    for (auto &sys : actor->object->entity->sysm) {
        for (auto &subsys : sys.second) {
            actor->plane->system_health[sys.first][subsys.first] = subsys.second;
        }
    }
    part->weapon_load.shrink_to_fit();
    if (part->weapon_load.size() > 0) {
        std::string weapon_path_name = Assets.object_root_path + part->weapon_load + ".IFF";
        std::transform(weapon_path_name.begin(), weapon_path_name.end(), weapon_path_name.begin(), ::toupper);
        TreEntry *weapon_entry = Assets.GetEntryByName(weapon_path_name.c_str());
        part->entity->weaps.clear();
        part->entity->weaps.shrink_to_fit();
        part->entity->parseREAL_OBJT_JETP(weapon_entry->data, weapon_entry->size);
    }
    actor->plane->object = part;
    actor->plane->InitLoadout();
    actor->plane->pilot = actor;

    if (abs(this->area->getY(part->position.x, part->position.z) - part->position.y) <= 10) {
        part->position.y = this->area->getY(part->position.x, part->position.z);
    }
    float ground = this->area->getY(part->position.x, part->position.z);
    actor->plane->on_ground = part->speed == 0;
    if (part->position.y - ground > 10.0f) {
        actor->plane->on_ground = false;
    }
    if (part->position.y < ground) {
        actor->plane->on_ground = true;
    }
    if (actor->plane->on_ground) {
        if (actor->plane->GetWheel() == 0) {
            actor->plane->SetWheel();
        }
    }
    if (!actor->plane->on_ground) {
        actor->plane->SetThrottle(100);
        actor->pilot->target_climb = (int)(part->position.y);
        actor->plane->vz = -20;
        float spawn_yaw = tenthOfDegreeToRad(actor->plane->yaw);
        float spawn_speed = (float)part->speed;
        // départ en vol : au moins la vitesse de décrochage le long du nez
        float min_air_speed = this->minAirSpeed(actor->plane);
        if (spawn_speed < min_air_speed) {
            printf("WOGMission: %s part en vol a %.0f m d'altitude, vitesse %.1f m/s portee a %.1f m/s\n", part->member_name.c_str(), part->position.y - ground, spawn_speed, min_air_speed);
            spawn_speed = min_air_speed;
        }
        actor->plane->velocity = Vector3D(-sinf(spawn_yaw) * spawn_speed, 0.0f, -cosf(spawn_yaw) * spawn_speed);
        actor->pilot->target_azimut = actor->plane->azimuthf / 10.0f;
        actor->pilot->target_speed = -20;
    } else {
        actor->plane->SetThrottle(0);
        actor->pilot->target_climb = 0;
        actor->plane->vz = 0;
        actor->pilot->target_azimut = actor->plane->azimuthf / 10.0f;
        actor->pilot->target_speed = 0;
    }
    actor->pilot->plane = actor->plane;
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
            
            part->entity = this->createEntity();
            part->entity->name = part->member_name;
            part->entity->entity_type = EntityType::ornt;
            part->entity->health = 50;
            printf("WOGMission: objet %d %s sans fichier objet, entite vide\n", part->id, part->member_name.c_str());
        }
        for (auto cast : mission->mission_data.casting) {
            if (part->id == search_id) {
                SCMissionActors *actor = new SCMissionActors();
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
                }
                if (cast->actor == "TEAM0") {
                    cast->actor = GameState.wingman;
                }
                actor->team_id = part->team;
                actor->actor_name = cast->actor;
                actor->actor_id = part->id;
                actor->object = part;
                actor->creation_part = *part;
                actor->health = part->entity->health;
                actor->profile = this->LoadProfile(cast->actor);
                actor->mission = this;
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
                    if (actor->profile->ai.goal.size() > 0) {
                        this->createAiPlane(actor);
                    }
                    this->actors.push_back(actor);
                } else if (actor->profile != nullptr && cast->actor == "PLAYER") {
                    // avion de Wings of Glory (createPlane)
                    actor->plane = this->createPlane(part);
                    for (auto &sys : actor->object->entity->sysm) {
                        for (auto &subsys : sys.second) {
                            actor->plane->system_health[sys.first][subsys.first] = subsys.second;
                        }
                    }
                    actor->plane->yaw = (360 - part->azymuth) * 10.0f;
                    actor->plane->simple_simulation = false;
                    part->weapon_load.shrink_to_fit();
                    if (part->weapon_load.size() > 0) {
                        std::string weapon_path_name = Assets.object_root_path + part->weapon_load + ".IFF";
                        std::transform(weapon_path_name.begin(), weapon_path_name.end(), weapon_path_name.begin(), ::toupper);
                        TreEntry *weapon_entry = Assets.GetEntryByName(weapon_path_name.c_str());
                        part->entity->weaps.clear();
                        part->entity->weaps.shrink_to_fit();
                        part->entity->parseREAL_OBJT_JETP(weapon_entry->data, weapon_entry->size);
                        printf("MISSION: emport impose du joueur %s\n", part->weapon_load.c_str());
                    }
                    actor->plane->object = part;
                    actor->plane->InitLoadout();
                    actor->plane->pilot = actor;
                    this->actors.push_back(actor);
                    this->player = actor;
                    
                    part->entity->cockpit_name = cockpitName(part->member_name);
                    actor->on_nav_map = true;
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
        SCMissionActors *actor = new SCMissionActors();
        if (area_actor.entity != nullptr && area_actor.entity->entity_type == EntityType::swpn) {
            actor = new SCMissionActorsSwpn();
        }
        MISN_PART *part = new MISN_PART();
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
    }
    if (this->player->on_mission_start.size() > 0 && this->player->prog_executed == false) {
        SCProg *p = this->createProg(this->player, this->player->on_mission_start, this->player->object->on_missions_init);
        p->execute();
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
