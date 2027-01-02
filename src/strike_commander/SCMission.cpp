#include "precomp.h"
#include <limits>
#include "SCMission.h"
#include "SCAIBrain.h"
#include "../engine/gametimer.h"

SCMission::SCMission() {
    this->camera_director = new SCCameraDirector();
    this->last_time = SDL_GetTicks();
    this->last_tick = 0;
    this->tick_counter = 0;
    this->tps = 0;
    this->digital_fx = Config::getInstance().getBool("Sound", "digital_fx", true);
    this->loadEngineSettings();
}
SCMission::SCMission(std::string mission_name, std::unordered_map<std::string, RSEntity *> *objCache) {
    this->camera_director = new SCCameraDirector();
    this->mission_name = mission_name;
    this->obj_cache = objCache;
    this->last_time = SDL_GetTicks();
    this->last_tick = 0;
    this->tick_counter = 0;
    this->tps = 0;
    this->digital_fx = Config::getInstance().getBool("Sound", "digital_fx", true);
    this->loadEngineSettings();
    printf("SCMission: digital_fx %d\n", this->digital_fx ? 1 : 0);
    this->loadMission();
    subscription_id = this->messageBus.subscribeEvent(std::bind(&SCMission::onEvent, this, std::placeholders::_1));
}
SCMission::~SCMission() {
    if (subscription_id != -1) {
        this->messageBus.unsubscribe(subscription_id);
    }
    this->cleanup();
}
void SCMission::cleanup() {
    if (this->camera_director != nullptr) {
        delete this->camera_director;
        this->camera_director = nullptr;
    }
    this->release(this->scenes);
    this->global_scene = nullptr;
    this->current_scene = nullptr;
    size_t actor_count = this->release(this->actors);
    this->player = nullptr;
    size_t weapon_count = this->release(this->removed_weapons);
    this->launched_weapon = nullptr;
    size_t pilot_count = this->release(this->ejected_pilots);
    size_t explosion_count = this->release(this->explosions) + this->release(this->finished_explosions);
    size_t profile_count = this->release(this->profiles);
    this->release(this->waypoints);
    this->release(this->added_parts);
    delete this->mission;
    this->mission = nullptr;
    size_t entity_count = this->release(this->entities);
    this->ejection_entities.clear();
    this->decoy_entities.clear();
    this->sun = nullptr;
    delete this->area;
    this->area = nullptr;
    delete this->world;
    this->world = nullptr;
    if (actor_count > 0 || entity_count > 0) {
        printf("MISSION: %s liberee, %zu acteurs, %zu profils, %zu tirs termines, %zu pilotes ejectes, %zu explosions, %zu entites\n", this->mission_name.c_str(), actor_count, profile_count, weapon_count, pilot_count, explosion_count, entity_count);
    }
    this->messageBus.reset();
}
// Cockpit_ReadControlsFrame_8F720 : avions du camp ennemi (+0x50 == 0xFF) -> PilotProfile_RescaleSkillByDifficulty_12FC9,
// FL, AG, AA du fichier decales a droite de word_7235F (0 = intacts, 1 = moitie, 2 = quart)
void SCMission::applyDifficulty() {
    int shift = (std::clamp)((int)this->difficulty, (int)ENEMY_ACE, (int)ENEMY_ROOKIE);
    for (auto actor : this->actors) {
        if (actor->plane == nullptr || actor->profile == nullptr || actor->team_id != 255) {
            continue;
        }
        AI_ATTR &file = actor->profile->ai.atrb_file;
        actor->profile->ai.atrb.FL = file.FL >> shift;
        actor->profile->ai.atrb.AG = file.AG >> shift;
        actor->profile->ai.atrb.AA = file.AA >> shift;
    }
}
RSProf *SCMission::LoadProfile(std::string name) {
    RSProf *profile = new RSProf();
    std::string filename = Assets.intel_root_path+ name + ".IFF";
    TreEntry *profile_tre = Assets.GetEntryByName(filename);
    if (profile_tre != nullptr) {
        profile->InitFromRAM(profile_tre->data, profile_tre->size);
    } else {
        printf("Unable to load profile %s\n", name.c_str());
        delete profile;
        return nullptr;
    }
    return profile;
}
void SCMission::onEvent(const EventMessage &event) {
    if (dynamic_cast<const MusicUpdateEvent *>(&event) != nullptr) {
        this->onMusicUpdate();
        return;
    }
    auto destroyed_event = dynamic_cast<const MissionEventActorDestroyed *>(&event);
    if (destroyed_event != nullptr) {
        this->countKill(destroyed_event->actor);
        this->onActorDestroyed(destroyed_event->actor);
    }
}

SCPlane *SCMission::createPlane(MISN_PART *part) {
    return new SCJetpPlane(this->area, part);
}

void SCMission::createPlayer(SCMissionActors *actor) {
    MISN_PART *part = actor->object;
    actor->plane = this->createPlane(part);
    for (auto &sys : part->entity->sysm) {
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
        part->entity->loadWeaponLoad(weapon_entry->data, weapon_entry->size);
        printf("MISSION: emport impose du joueur %s\n", part->weapon_load.c_str());
    }
    actor->plane->InitLoadout();
    actor->plane->pilot = actor;
    this->actors.push_back(actor);
    this->player = actor;
    part->entity->cockpit_name = this->cockpitFor(part->entity, part->member_name);
    actor->on_nav_map = true;
}

std::string SCMission::cockpitFromTable(const std::string &plane) {
    return "";
}

std::string SCMission::cockpitFor(RSEntity *entity, const std::string &plane) {
    std::string name = entity->cockpit_name;
    const char *source = "avion";
    if (name.empty()) {
        name = this->cockpitFromTable(plane);
        source = "tableau du jeu";
    }
    if (name.empty()) {
        for (const RSCameraDef &camera : this->world->cameras) {
            if (camera.typeCode == RSCAM_CKPT) {
                name = camera.cockpitArt;
            }
        }
        source = "monde de la mission";
    }
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    printf("MISSION: cockpit de %s : '%s' (%s)\n", plane.c_str(), name.c_str(), source);
    return name;
}

SCPilot *SCMission::createPilot() {
    return new SCPilot();
}

void SCMission::createAiPlane(SCMissionActors *actor) {
    MISN_PART *part = actor->object;
    actor->pilot = this->createPilot();
    actor->pilot->actor = actor;
    BoudingBox *bb = actor->object->entity->GetBoudingBpx();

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
        float min_air_speed = this->minAirSpeed(actor->plane);
        if (spawn_speed < min_air_speed) {
            printf("MISSION: %s part en vol a %.0f m d'altitude, vitesse %.1f m/s portee a %.1f m/s\n", part->member_name.c_str(), part->position.y - ground, spawn_speed, min_air_speed);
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
void SCMission::loadMission() {
    
    this->difficulty = Config::getInstance().getInt("Gameplay", "difficulty", ENEMY_ACE);
    std::string miss_file_name = Assets.mission_root_path + this->mission_name; 
    std::transform(miss_file_name.begin(), miss_file_name.end(), miss_file_name.begin(), ::toupper);
    TreEntry *mission_tre = Assets.GetEntryByName(miss_file_name.c_str());
    this->mission = new RSMission();
    this->mission->InitFromRAM(mission_tre->data, mission_tre->size);
    if (GameState.training_active) {
        SCTrainingMenu::applyTraining(this->mission, GameState.training);
    }

    TreEntry *intel_tre = Assets.GetEntryByName(Assets.intel_root_path + "INTEL.IFF");
    if (intel_tre != nullptr) {
        this->intel.InitFromRAM(intel_tre->data, intel_tre->size);
    }


    std::string area_filename = Assets.mission_root_path+this->mission->mission_data.world_filename + ".IFF";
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
    if (this->world->has_sun) {
        this->sun = LoadEntity("SUN");
    }
    std::string area_fn = this->world->tera+".PAK";
    std::transform(area_fn.begin(), area_fn.end(), area_fn.begin(), ::toupper);
    this->area = new RSArea();
    this->area->InitFromPAKFileName(area_fn.c_str());
    this->area->craters_enabled = Config::getInstance().getBool("Game", "craters", true);

    Renderer.InvalidateAABBCache();           // ou InvalidateAABBCache(oldArea);
    Renderer.PrecomputeAABBs(this->area, 0, 1);  // optionnel: pré-calc LOD 0-1

    for (auto &area_entity: this->area->objects) {
        area_entity.entity = LoadEntity(area_entity.name);
    }
    for (auto scene : this->mission->mission_data.scenes) {
        this->scenes.push_back(new SCMissionScene(this, scene));
    }
    int cpt_actor=0;
    for (auto part : mission->mission_data.parts) {
        int search_id = 0;
        if (part->entity == nullptr) {
            part->entity = LoadEntity(part->member_name);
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
                    actor = new SCMissionActorsGround();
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
                if (actor->object->on_is_activated != 255) {
                    for (auto op: *this->mission->mission_data.prog[actor->object->on_is_activated]) {
                        actor->on_is_activated.push_back(op);
                    }
                }
                if (actor->object->on_is_destroyed != 255) {
                    for (auto op: *this->mission->mission_data.prog[actor->object->on_is_destroyed]) {
                        actor->on_is_destroyed.push_back(op);
                    }
                }
                if (actor->object->on_missions_init != 255) {
                    for (auto op: *this->mission->mission_data.prog[actor->object->on_missions_init]) {
                        actor->on_mission_start.push_back(op);
                    }
                }
                if (actor->object->on_mission_update != 255) {
                    for (auto op: *this->mission->mission_data.prog[actor->object->on_mission_update]) {
                        actor->on_update.push_back(op);
                    }
                }
                
                if (actor->profile != nullptr && actor->profile->ai.isAI) {
                    actor->brain = new SCAIBrain(actor);
                    if (actor->profile->ai.goal.size() > 0) {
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
    for (auto area_actor: this->area->objects) {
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
            for (auto runway: this->area->objectOverlay) {
                Vector3D pos = actor->object->position;
                
                // Vérifier si la position de l'objet est à l'intérieur de la piste
                if (pos.x >= runway.lx && pos.x <= runway.hx && 
                    pos.z >= runway.ly && pos.z <= runway.hy) {
                    
                    // Calculer les dimensions de la piste
                    float width = std::abs(runway.lx - runway.hx); 
                    float length = std::abs(runway.ly - runway.hy);
                    
                    // Calculer l'orientation (angle) de la piste
                    float angle = std::atan2(runway.ly - runway.hy, 
                                            runway.lx - runway.hx);
                    
                    // Recalculer la bounding box
                    actor->object->entity->bb.min.x = -width / 2.0f;
                    actor->object->entity->bb.max.x = width / 2.0f;
                    actor->object->entity->bb.min.y = -5;
                    actor->object->entity->bb.max.y = 5;
                    actor->object->entity->bb.min.z = -length / 2.0f;
                    actor->object->entity->bb.max.z = length / 2.0f;
                    
                    // Appliquer l'orientation à l'objet
                    actor->object->azymuth = angle * 180.0f / M_PI;
                    
                    break;
                }
            }
        }
        this->actors.push_back(actor);
    }
    for (auto member: this->mission->mission_data.team) {
        MISN_PART *part = this->mission->mission_data.parts[member];
        int id = part->id;
        for (auto actor: this->actors) {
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
    for (auto spot: this->mission->mission_data.spots) {
        spot->origin = {spot->position.x, spot->position.y, spot->position.z};
        if (spot->area_id >= 0 && (size_t) spot->area_id < this->mission->mission_data.areas.size()) {
            AREA *ar = this->mission->mission_data.areas[spot->area_id];
            spot->position += ar->position;
        }
    }

    if (this->player != nullptr && this->player->plane != nullptr) {
        this->camera_director->useStrikeCameras(this->area);
        this->camera_director->init(this->world, this->player);
    }
    this->startScenes();
}

void SCMission::startMusic() {
    if (Mixer.isSoundPlaying(5)) {
        Mixer.stopSound(5);
    }
    this->Mixer.switchBank(2);
    this->musicRequest(this->mission->mission_data.tune, "TUNE de la mission");
}
// SoundFX_PlayOrUpdate : son numérisé de l'effet avec digital_fx, ou quand l'effet n'a pas de séquence XMIDI ; sinon sa
// séquence XMIDI.
// Clé d'un son numérique tenu dans le mixer : propre à l'identifiant, distincte des numéros de séquence XMIDI (0 et plus).
int SCMission::vocKey(SoundEffectIds id) {
    return -1 - (int)id;
}

// Vrai si l'effet est joué en son numérique : il en a un, et digital_fx est choisi ou l'effet n'a pas de séquence XMIDI.
bool SCMission::digitalChosen(SoundEffectIds id) {
    return this->sound.effect(id) != nullptr && (this->digital_fx || (!this->effects_by_option && this->sound.fxEffect(id) < 0));
}

// Son tenu par un émetteur (canon, tourelle, moteur) : démarré s'il ne joue pas, sinon position et gain mis à jour. loop : le son
// numérique boucle jusqu'à stopEffect.
void SCMission::playOrUpdateEffect(SoundEffectIds id, const void *emitter, Vector3D position, bool loop, float gain) {
    float distance = (position - this->Renderer.getCamera()->getPosition()).Length();
    int fx = this->sound.fxEffect(id);
    bool starting = !this->isEffectPlaying(id, emitter);
    if (this->digitalChosen(id)) {
        MemSound *sound = this->sound.effect(id);
        if (starting) {
            this->traceEffect("son tenu", id, distance, "numerique");
        }
        this->Mixer.playOrUpdateEffectAt(this->vocKey(id), sound->data, sound->size, emitter, position, distance, loop, gain);
        return;
    }
    if (this->isSynthMuted()) {
        return;
    }
    if (starting) {
        this->traceEffect("son tenu", id, distance, fx < 0 ? "aucun" : "synthese");
    }
    this->Mixer.playOrUpdateEffectAt(fx, nullptr, 0, emitter, position, distance, loop, gain);
}

bool SCMission::isEffectPlaying(SoundEffectIds id, const void *emitter) {
    if (this->digitalChosen(id)) {
        auto found = this->sound.effects.find(id);
        for (MemSound *sound : found->second) {
            if (this->Mixer.isEffectPlaying(this->vocKey(id), sound->data, emitter)) {
                return true;
            }
        }
        return false;
    }
    int fx = this->sound.fxEffect(id);
    return fx >= 0 && this->Mixer.isEffectPlaying(fx, nullptr, emitter);
}

// Effet ponctuel à une position, placé dans l'espace par le mixer (R4Mixer) ; même choix que playOrUpdateEffect.
void SCMission::playEffect(SoundEffectIds id, Vector3D position) {
    float distance = (position - this->Renderer.getCamera()->getPosition()).Length();
    int fx = this->sound.fxEffect(id);
    MemSound *sound = this->sound.effect(id);
    if (sound != nullptr && (this->digital_fx || (!this->effects_by_option && fx < 0))) {
        this->traceEffect("effet", id, distance, "numerique");
        this->Mixer.playEffectAt(fx, sound->data, sound->size, position, distance);
        return;
    }
    if (this->isSynthMuted()) {
        return;
    }
    this->traceEffect("effet", id, distance, fx < 0 ? "aucun" : "synthese");
    this->Mixer.playEffectAt(fx, nullptr, 0, position, distance);
}
// Trace de chaque son de la mission : identifiant, distance à la caméra en mètres, son numérique, synthèse ou aucun.
void SCMission::traceEffect(const char *kind, SoundEffectIds id, float distance, const char *played) {
    //printf("SOUND: %s %d, distance %.0f m, %s\n", kind, (int)id, distance, played);
}

// Effet non positionné (son du joueur en vue cockpit) : distance 0.
void SCMission::playEffect(SoundEffectIds id) {
    int fx = this->sound.fxEffect(id);
    MemSound *sound = this->sound.effect(id);
    if (sound != nullptr && (this->digital_fx || (!this->effects_by_option && fx < 0))) {
        this->traceEffect("effet sans distance", id, 0.0f, "numerique");
        this->Mixer.playSoundVocAtDistance(sound->data, sound->size, 0.0f);
        return;
    }
    if (this->isSynthMuted()) {
        return;
    }
    this->traceEffect("effet sans distance", id, 0.0f, fx < 0 ? "aucun" : "synthese");
    this->Mixer.playSoundFxAtDistance(fx, 0.0f);
}
void SCMission::stopEffect(SoundEffectIds id, const void *emitter) {
    int fx = this->sound.fxEffect(id);
    if (fx >= 0) {
        this->Mixer.stopSoundFx(fx, emitter);
    }
    this->Mixer.stopSoundFx(this->vocKey(id), emitter);
    auto found = this->sound.effects.find(id);
    if (found != this->sound.effects.end()) {
        for (MemSound *sound : found->second) {
            this->Mixer.stopSoundVoc(sound->data, emitter);
        }
    }
}
void SCMission::onWeaponSpawned(SCSimulatedObject *weapon) {
    if (weapon->obj->wdat->target_domain == 1) {
        this->aa_missile_launched = true;
    }
    if (weapon->shooter != nullptr && weapon->shooter == this->player) {
        this->radio_events.player_fired = true;
        bool followed = weapon->obj->entity_type == EntityType::missiles || weapon->obj->entity_type == EntityType::bomb;
        if (followed && this->launched_weapon == nullptr) {
            this->launched_weapon = weapon;
        }
    }
}

// World_OnObjectDestroyed_53A94 (partie radio) : objet autre que le joueur detruit ; l'auteur est l'arme (son chef = le tireur) ou,
// sans arme, l'objet lui-meme ; tireur note (word_722E8), camps compares, obus (categorie 13)
void SCMission::noteDestroyed(SCMissionActors *victim, SCSimulatedObject *weapon, SCMissionActors *attacker) {
    if (attacker == nullptr || victim == this->player) {
        return;
    }
    if (weapon != nullptr && attacker == this->player) {
        this->player_victim = victim;
        this->player_victim_direction = Vector3D(weapon->vx, weapon->vy, weapon->vz);
    }
    this->friend_kill_pending = false;
    if (weapon == nullptr && attacker == this->player) {
        this->radio_events.player_struck = true;
    }
    if (weapon != nullptr && weapon->obj != nullptr && weapon->obj->wdat != nullptr && weapon->obj->wdat->launch_class == 13) {
        this->radio_events.gun_kill = true;
    }
    this->radio_events.killer = attacker;
    if (attacker->team_id == victim->team_id) {
        this->radio_events.friend_killed = true;
    } else if (attacker->team_id != 0 && victim->team_id != 0) {
        this->radio_events.enemy_killed = true;
    }
    printf("AI radio : %s detruit par %s (ami=%d ennemi=%d obus=%d avion du joueur=%d)\n", victim->actor_name.c_str(), attacker->actor_name.c_str(), this->radio_events.friend_killed ? 1 : 0, this->radio_events.enemy_killed ? 1 : 0, this->radio_events.gun_kill ? 1 : 0, this->radio_events.player_struck ? 1 : 0);
}

// craftKilled du jeu : une victoire pour le dernier tireur, si la victime est d'un autre camp
void SCMission::countKill(SCMissionActors *victim) {
    SCMissionActors *killer = victim->last_hit_by;
    if (victim->kill_counted || killer == nullptr || victim->object == nullptr || victim->object->entity == nullptr) {
        return;
    }
    victim->kill_counted = true;
    if (killer->team_id == victim->team_id) {
        printf("VICTOIRE: %s#%d detruit par %s, meme camp, non comptee\n", victim->actor_name.c_str(), victim->actor_id, killer->actor_name.c_str());
        return;
    }
    if (victim->object->entity->isAircraft()) {
        killer->plane_down++;
    } else {
        switch (victim->object->entity->entity_type) {
        case EntityType::ship:
        case EntityType::carr:
            killer->ship_down++;
            break;
        case EntityType::ornt:
        case EntityType::swpn:
        case EntityType::ground:
        case EntityType::xmit:
            killer->ground_down++;
            break;
        default:
            printf("VICTOIRE: %s#%d, type %d, non comptee\n", victim->actor_name.c_str(), victim->actor_id, victim->object->entity->entity_type);
            return;
        }
    }
    printf("VICTOIRE: %s#%d (%s) detruit par %s, %d air %d sol %d navires\n", victim->actor_name.c_str(), victim->actor_id, victim->object->member_name.c_str(), killer->actor_name.c_str(), killer->plane_down, killer->ground_down, killer->ship_down);
}

std::vector<PilotKills> SCMission::teamKills() {
    std::vector<PilotKills> team_kills;
    for (auto member : this->team) {
        PilotKills kills;
        kills.pilot = member->actor_name;
        kills.player = member == this->player;
        kills.air = member->plane_down;
        kills.ground = member->ground_down;
        kills.ships = member->ship_down;
        team_kills.push_back(kills);
        printf("REPORT: %s, victoires %d air %d sol %d navires\n", kills.pilot.c_str(), kills.air, kills.ground, kills.ships);
    }
    return team_kills;
}

std::vector<SCMission::PlaneBox> SCMission::planeBoxes(SCMissionActors *actor, Vector3D position) {
    SCPlane *plane = actor->plane;
    Vector3D right(plane->ptw.v[0][0], plane->ptw.v[0][1], plane->ptw.v[0][2]);
    Vector3D up(plane->ptw.v[1][0], plane->ptw.v[1][1], plane->ptw.v[1][2]);
    Vector3D nose(-plane->ptw.v[2][0], -plane->ptw.v[2][1], -plane->ptw.v[2][2]);
    std::vector<PlaneBox> boxes;
    for (auto &hit_box : actor->object->entity->hit_boxes) {
        PlaneBox box;
        box.zone = hit_box.zone;
        box.axes[0] = right;
        box.axes[1] = nose;
        box.axes[2] = up;
        box.center = position;
        for (int axis = 0; axis < 3; axis++) {
            float middle = (hit_box.minimum[axis] + hit_box.maximum[axis]) / 2.0f;
            box.half[axis] = (hit_box.maximum[axis] - hit_box.minimum[axis]) / 2.0f;
            box.center = box.center + box.axes[axis] * middle;
        }
        boxes.push_back(box);
    }
    return boxes;
}

bool SCMission::boxesTouch(const PlaneBox &first, const PlaneBox &second) {
    std::vector<Vector3D> directions;
    for (int i = 0; i < 3; i++) {
        directions.push_back(first.axes[i]);
        directions.push_back(second.axes[i]);
        for (int j = 0; j < 3; j++) {
            Vector3D a = first.axes[i];
            Vector3D b = second.axes[j];
            directions.push_back(a.CrossProduct(&b));
        }
    }
    Vector3D gap(second.center.x - first.center.x, second.center.y - first.center.y, second.center.z - first.center.z);
    for (Vector3D direction : directions) {
        if (direction.Length() < 0.001f) {
            continue;
        }
        float reach = 0.0f;
        for (int i = 0; i < 3; i++) {
            Vector3D a = first.axes[i];
            Vector3D b = second.axes[i];
            reach += fabsf(a.DotProduct(&direction)) * first.half[i] + fabsf(b.DotProduct(&direction)) * second.half[i];
        }
        if (fabsf(gap.DotProduct(&direction)) > reach) {
            return false;
        }
    }
    return true;
}

bool SCMission::planesTouch(SCMissionActors *first, SCMissionActors *second, float seconds, std::string &first_zone, std::string &second_zone) {
    Vector3D first_position(first->plane->x, first->plane->y, first->plane->z);
    Vector3D second_position(second->plane->x, second->plane->y, second->plane->z);
    Vector3D first_velocity = first->plane->worldVelocity();
    Vector3D second_velocity = second->plane->worldVelocity();
    Vector3D gap = second_position - first_position;
    Vector3D closing = second_velocity - first_velocity;
    float reach = first->object->entity->extent_radius + second->object->entity->extent_radius;
    if (gap.Length() > reach + closing.Length() * seconds) {
        return false;
    }
    float closest = 0.0f;
    float speed_squared = closing.DotProduct(&closing);
    if (speed_squared > 0.0f) {
        closest = std::clamp(-gap.DotProduct(&closing) / speed_squared, 0.0f, seconds);
    }
    const float moments[] = {
        0.0f,
        closest,
    };
    for (float moment : moments) {
        std::vector<PlaneBox> first_boxes = this->planeBoxes(first, first_position + first_velocity * moment);
        std::vector<PlaneBox> second_boxes = this->planeBoxes(second, second_position + second_velocity * moment);
        for (auto &first_box : first_boxes) {
            for (auto &second_box : second_boxes) {
                if (boxesTouch(first_box, second_box)) {
                    first_zone = first_box.zone;
                    second_zone = second_box.zone;
                    return true;
                }
            }
        }
    }
    return false;
}

void SCMission::checkMidairCollisions(float seconds) {
    if (!this->midair_collisions || !this->usesComponentDamage() || this->player == nullptr || this->player->plane == nullptr) {
        return;
    }
    if (!this->player->object->alive || this->player->plane->ejected || this->player->plane->crached) {
        return;
    }
    for (auto actor : this->actors) {
        if (actor == this->player || actor->plane == nullptr || !actor->is_active || actor->is_hidden || actor->is_destroyed || !actor->object->alive) {
            continue;
        }
        std::string player_zone;
        std::string actor_zone;
        if (!this->planesTouch(this->player, actor, seconds, player_zone, actor_zone)) {
            continue;
        }
        Vector3D sum = this->player->plane->worldVelocity() + actor->plane->worldVelocity();
        float speed = sum.Length();
        int points = (int)(CONTACT_DAMAGE * (std::min)(speed * speed / 200.0f, 10.0f));
        printf("COLLISION: %s (%s) et %s (%s), %d points\n", this->player->actor_name.c_str(), player_zone.c_str(), actor->actor_name.c_str(), actor_zone.c_str(), points);
        actor->collideWith(this->player, actor_zone, points);
        this->player->collideWith(actor, player_zone, points);
        if (!this->player->object->alive) {
            return;
        }
    }
}

RSEntity *SCMission::ejectionEntity(std::string name) {
    auto found = this->ejection_entities.find(name);
    if (found != this->ejection_entities.end()) {
        return found->second;
    }
    RSEntity *entity = this->LoadEntity(name);
    this->ejection_entities[name] = entity;
    return entity;
}

void SCMission::ejectPilot(SCMissionActors *actor) {
    RSEntity *seat = this->ejectionEntity(actor->object->entity->eject_seat);
    if (seat == nullptr) {
        printf("EJECTION: objet %s introuvable\n", actor->object->entity->eject_seat.c_str());
        return;
    }
    SCPlane *plane = actor->plane;
    BoudingBox *box = actor->object->entity->GetBoudingBpx();
    float radius = (std::max)(fabsf(box->max.x - box->min.x), fabsf(box->max.z - box->min.z)) / 2.0f;
    Vector3D up(plane->ptw.v[1][0], plane->ptw.v[1][1], plane->ptw.v[1][2]);
    Vector3D velocity = up * seat->eject_speed + plane->worldVelocity();
    AIEjectedPilotSimulatedObject *pilot = new AIEjectedPilotSimulatedObject();
    pilot->obj = seat;
    pilot->mission = this;
    if (!seat->release_object.empty()) {
        pilot->released_obj = this->ejectionEntity(seat->release_object);
    }
    pilot->x = plane->x + up.x * radius / 2.0f;
    pilot->y = plane->y + up.y * radius / 2.0f;
    pilot->z = plane->z + up.z * radius / 2.0f;
    pilot->vx = velocity.x;
    pilot->vy = velocity.y;
    pilot->vz = velocity.z;
    pilot->elevationf = -1.5f;
    this->ejected_pilots.push_back(pilot);
    printf("EJECTION: %s#%d quitte son avion a %.0f m, %.0f m/s\n", actor->actor_name.c_str(), actor->actor_id, plane->y, velocity.Length());
}

void SCMission::onWeaponRemoved(SCSimulatedObject *weapon) {
    for (auto actor : this->actors) {
        if (actor->brain != nullptr && actor->brain->missile_threat == weapon) {
            actor->brain->missile_threat = nullptr;
        }
        if (actor->plane != nullptr) {
            for (auto missile : actor->plane->weaps_object) {
                if (missile->decoy_target == weapon) {
                    missile->decoy_target = nullptr;
                }
            }
        }
        for (auto missile : actor->weapons_shooted) {
            if (missile->decoy_target == weapon) {
                missile->decoy_target = nullptr;
            }
        }
    }
}
void SCMission::keepRemovedWeapon(SCSimulatedObject *weapon) {
    this->onWeaponRemoved(weapon);
    this->removed_weapons.push_back(weapon);
}

void SCMission::removeFinishedExplosions() {
    size_t kept = 0;
    for (size_t i = 0; i < this->explosions.size(); i++) {
        if (this->explosions[i]->is_finished) {
            this->finished_explosions.push_back(this->explosions[i]);
        } else {
            this->explosions[kept] = this->explosions[i];
            kept++;
        }
    }
    this->explosions.resize(kept);
}

RSEntity *SCMission::ownEntity(RSEntity *entity) {
    this->entities.push_back(entity);
    return entity;
}

RSEntity *SCMission::decoyEntity(const std::string &name) {
    auto found = this->decoy_entities.find(name);
    if (found != this->decoy_entities.end()) {
        return found->second;
    }
    std::string path = "..\\..\\DATA\\OBJECTS\\" + name;
    TreEntry *entry = Assets.GetEntryByName(path.c_str());
    RSEntity *decoy = this->ownEntity(new RSEntity());
    decoy->InitFromRAM(entry->data, entry->size, name.c_str());
    this->decoy_entities[name] = decoy;
    return decoy;
}

RSEntity *SCMission::createEntity() {
    return new RSEntity();
}
RSEntity * SCMission::LoadEntity(std::string name) {
    std::string tmpname = Assets.object_root_path + name + ".IFF";
    RSEntity *objct = this->ownEntity(this->createEntity());
    TreEntry *entry = Assets.GetEntryByName((char *)tmpname.c_str());
    if (entry != nullptr) {
        objct->InitFromRAM(entry->data, entry->size, tmpname);
        return objct;
    }
    return nullptr;
}
// [Sound] engine_volume : gain des moteurs (0 à 128 ; -1 : 5 sur 128, l'ancien volume du canal du moteur) ; engine_nearest_only :
// seul le moteur le plus proche de la caméra joue (toujours vrai sans placement dans l'espace, SDL_mixer).
void SCMission::loadEngineSettings() {
    int volume = Config::getInstance().getInt("Sound", "engine_volume", 100);
    if (volume < 0) {
        volume = 5;
    }
    this->engine_gain = (float)(std::min)(volume, 128) / 128.0f;
    this->engine_nearest_only = Config::getInstance().getBool("Sound", "engine_nearest_only", false) || !this->Mixer.isSpatial();
    printf("SCMission: moteurs, gain %.2f, seulement le plus proche %d\n", this->engine_gain, this->engine_nearest_only ? 1 : 0);
}

// L'avion vivant le plus proche de la caméra, dont on entend le moteur quand un seul est suivi.
void SCMission::updateEnginePlane() {
    SCPlane *previous = this->engine_plane;
    this->engine_plane = nullptr;
    if (!this->engine_nearest_only) {
        return;
    }
    Vector3D camera = this->Renderer.getCamera()->getPosition();
    float best = 0.0f;
    for (auto actor : this->actors) {
        if (actor->plane == nullptr || actor->object == nullptr || !actor->object->alive) {
            continue;
        }
        if (!actor->is_active && actor != this->player) {
            continue;
        }
        float distance = (actor->plane->position - camera).Length();
        if (this->engine_plane == nullptr || distance < best) {
            this->engine_plane = actor->plane;
            best = distance;
        }
    }
    if (this->engine_plane != previous && this->engine_plane != nullptr) {
        printf("SCMission: moteur suivi : %s a %.0f m de la camera\n", this->engine_plane->pilot != nullptr ? this->engine_plane->pilot->actor_name.c_str() : "?", best);
    }
}

void SCMission::update() {
    
    this->messageBus.processEvents();
    this->tps = 1.0f/GameTimer::getInstance().getDeltaTime();
    if (this->mission_ended) {
        return;
    }
    this->tick_counter++;
    this->updateEnginePlane();
    uint8_t area_id = this->getAreaID({this->player->plane->x, this->player->plane->y, this->player->plane->z});
    if (area_id != this->current_area_id) {
        this->current_area_id = area_id;
    }
    MissionUpdateEvent mission_update_event;
    mission_update_event.delta_time = GameTimer::getInstance().getDeltaTime();
    mission_update_event.tick = this->tick_counter;
    mission_update_event.area_id = area_id;
    mission_update_event.mission = this;
    this->messageBus.publish(std::make_unique<MissionUpdateEvent>(mission_update_event));
    for (auto actor : this->actors) {
        actor->updateSmoke(mission_update_event.delta_time);
    }

    this->ai_refresh_accumulator += mission_update_event.delta_time;
    if (this->ai_refresh_accumulator > 1.0f) {
        this->ai_refresh_accumulator = 1.0f;
    }
    while (this->ai_refresh_accumulator >= AI_REFRESH_INTERVAL) {
        this->ai_refresh_accumulator -= AI_REFRESH_INTERVAL;
        this->checkMidairCollisions(AI_REFRESH_INTERVAL);
        this->player_tail_threat = this->player_tail_seen;
        this->player_tail_seen = nullptr;
        this->aa_missile_launched_last = this->aa_missile_launched;
        this->aa_missile_launched = false;
        this->radio_events_last = this->radio_events;
        this->radio_events = RadioEvents();
        AIRefreshEvent ai_refresh_event;
        ai_refresh_event.mission = this;
        this->messageBus.publish(std::make_unique<AIRefreshEvent>(ai_refresh_event));
    }

    this->music_accumulator += mission_update_event.delta_time;
    if (this->music_accumulator > 1.0f) {
        this->music_accumulator = 1.0f;
    }
    while (this->music_accumulator >= MUSIC_UPDATE_INTERVAL) {
        this->music_accumulator -= MUSIC_UPDATE_INTERVAL;
        MusicUpdateEvent music_update_event;
        music_update_event.mission = this;
        this->messageBus.publish(std::make_unique<MusicUpdateEvent>(music_update_event));
    }
    this->musicPollEvents();
    this->updatePlayerMusic();

    if (this->global_scene != nullptr) {
        MissionEventSceneUpdate global_update;
        global_update.scene = this->global_scene->scene;
        global_update.mission = this;
        this->messageBus.publish(std::make_unique<MissionEventSceneUpdate>(global_update));
    }
    Vector3D player_position = {
        this->player->plane->x,
        this->player->plane->y,
        this->player->plane->z
    };
    SCMissionScene *found = this->findSceneAt(player_position);
    if (found != this->current_scene) {
        printf("MISSION: scene courante, zone %d -> %d, joueur %.0f %.0f %.0f\n",
               this->current_scene != nullptr ? this->current_scene->scene->area_id : -1,
               found != nullptr ? found->scene->area_id : -1, player_position.x, player_position.y,
               player_position.z);
        if (this->current_scene != nullptr) {
            MissionEventSceneLeft left;
            left.scene = this->current_scene->scene;
            left.mission = this;
            this->messageBus.publish(std::make_unique<MissionEventSceneLeft>(left));
        }
        if (found != nullptr) {
            MissionEventSceneActivated activated;
            activated.scene = found->scene;
            activated.mission = this;
            this->messageBus.publish(std::make_unique<MissionEventSceneActivated>(activated));
        }
        this->current_scene = found;
    }
    if (this->current_scene != nullptr) {
        MissionEventSceneUpdate current_update;
        current_update.scene = this->current_scene->scene;
        current_update.mission = this;
        this->messageBus.publish(std::make_unique<MissionEventSceneUpdate>(current_update));
    }
    this->in_combat = false;

    if (this->player->plane->landed && this->exit_code == 0) {
        this->onPlayerLanded();
    }
}

void SCMission::onPlayerLanded() {
    this->setExitCode(1, "joueur arrete au sol (Landing_Phase5_Stop_76E67)");
}

void SCMission::setExitCode(uint8_t code, const char *reason) {
    printf("MISSION: code de sortie %d (%s), precedent %d\n", code, reason, this->exit_code);
    this->exit_code = code;
    if (code != 0) {
        if (!this->mission_ended) {
            this->finishScenes();
        }
        this->mission_ended = true;
    }
}

void SCMission::takeTeamWeaponsFromStock(bool take_from_stock) {
    this->stock_left.clear();
    for (size_t i = 0; i < 9; i++) {
        weapon_ids id = optest_weapon_ids[i];
        this->stock_left[id] = GameState.weapon_inventory[id];
    }
    this->stock_taken = true;
    if (!take_from_stock) {
        printf("STOCK: pas de chargement PLYR, aucun prelevement\n");
        return;
    }
    for (auto member : this->team) {
        if (member->plane == nullptr) {
            continue;
        }
        for (auto hardpoint : member->plane->weaps_load) {
            if (hardpoint == nullptr || hardpoint->objct == nullptr || hardpoint->objct->wdat == nullptr) {
                continue;
            }
            uint8_t weapon_id = hardpoint->objct->wdat->weapon_id;
            if (weapon_id == ID_20MM) {
                continue;
            }
            int available = 0;
            auto stock = this->stock_left.find(weapon_id);
            if (stock != this->stock_left.end()) {
                available = stock->second;
            }
            int taken = (std::min)(hardpoint->nb_weap, available);
            printf("STOCK: %s, arme %d, demande %d, disponible %d, pris %d\n", member->actor_name.c_str(), weapon_id,
                   hardpoint->nb_weap, available, taken);
            hardpoint->nb_weap = taken;
            if (stock != this->stock_left.end()) {
                stock->second -= taken;
            }
        }
    }
}
MissionReport SCMission::buildReport(const std::string &report_name) {
    MissionReport report;
    report.exit_code = this->exit_code;
    report.mission_name = report_name;
    for (size_t i = 0; i < report.results.size(); i++) {
        auto found = this->gameflow_registers.find(static_cast<uint16_t>(i));
        if (found != this->gameflow_registers.end()) {
            report.results[i] = found->second;
        }
    }
    if (std::find(this->team.begin(), this->team.end(), this->player) == this->team.end()) {
        printf("REPORT: le joueur n'est pas dans TEAM (%zu participants)\n", this->team.size());
    }
    if (this->stock_taken) {
        report.weapons_left = this->stock_left;
        report.weapons_reported = true;
    }
    for (auto member : this->team) {
        bool destroyed = !member->object->alive;
        bool lost = destroyed || (member == this->player && member->plane != nullptr && member->plane->ejected);
        bool f16 = member->object->member_name.rfind("F-16", 0) == 0;
        if (lost && f16) {
            report.planes_lost++;
        }
        bool returned = this->stock_taken && !lost && member->plane != nullptr;
        if (returned) {
            for (auto hardpoint : member->plane->weaps_load) {
                if (hardpoint == nullptr || hardpoint->objct == nullptr || hardpoint->objct->wdat == nullptr) {
                    continue;
                }
                auto stock = report.weapons_left.find(hardpoint->objct->wdat->weapon_id);
                if (stock != report.weapons_left.end()) {
                    stock->second += hardpoint->nb_weap;
                }
            }
        }
        printf("REPORT: TEAM %s (%s), detruit %d perdu %d F-16 %d armes rendues %d\n", member->actor_name.c_str(), member->object->member_name.c_str(), destroyed, lost, f16, returned);
    }
    report.kills = this->teamKills();
    const std::string &wingman = GameState.wingman;
    if (!wingman.empty()) {
        for (auto actor : this->actors) {
            if (actor->actor_name == wingman) {
                printf("REPORT: ailier %s, detruit %d\n", wingman.c_str(), !actor->object->alive);
                if (!actor->object->alive) {
                    report.died.push_back(wingman);
                }
                break;
            }
        }
    }
    for (auto &weapon : report.weapons_left) {
        printf("REPORT: arme %d, reste %d\n", weapon.first, weapon.second);
    }
    printf("REPORT: %s, sortie %d, F-16 perdus %d, morts %zu, resultats %d %d %d %d %d %d %d %d\n",
           report.mission_name.c_str(), report.exit_code, report.planes_lost, report.died.size(), report.results[0],
           report.results[1], report.results[2], report.results[3], report.results[4], report.results[5],
           report.results[6], report.results[7]);
    return report;
}

std::string SCMission::selectHitZone(const std::vector<std::string> &zones) {
    if (zones.empty()) {
        return "";
    }
    return zones[0];
}

bool SCMission::usesHitBoxes(SCSimulatedObject *weapon, SCMissionActors *victim) {
    return this->usesComponentDamage() && weapon->obj->entity_type == EntityType::tracer && victim->plane != nullptr && victim->object->entity->extent_radius > 0.0f;
}

bool SCMission::usesBlast(SCSimulatedObject *weapon) {
    return this->usesComponentDamage() && weapon->obj->entity_type == EntityType::bomb && weapon->obj->explos != nullptr && weapon->obj->explos->x > 0;
}

bool SCMission::detonate(SCSimulatedObject *weapon, SCMissionActors *touched) {
    (void)weapon;
    (void)touched;
    return false;
}

bool SCMission::usesZoneDamage(SCMissionActors *victim) {
    (void)victim;
    return false;
}

bool SCMission::damageByZone(SCMissionActors *victim, SCSimulatedObject *weapon, int points) {
    (void)victim;
    (void)weapon;
    (void)points;
    return false;
}

int SCMission::gunRoundsPerTracer(RSEntity *shot) {
    if (this->gun_round_by_round || shot->tracer_info == nullptr || shot->tracer_info->damage_factor == 0) {
        return 1;
    }
    return shot->tracer_info->damage_factor;
}

int SCMission::hitPoints(SCMissionActors *victim, SCSimulatedObject *weapon) {
    (void)victim;
    return weapon->obj->wdat->damage;
}

bool SCMission::isSynthMuted() {
    return this->effects_by_option && !this->synth_fx;
}

bool SCMission::isEngineAudible() {
    if (!this->effects_by_option) {
        return true;
    }
    if (!this->engine_on) {
        return false;
    }
    return this->digitalChosen(SoundEffectIds::ENGINE_MIL) || (this->synth_fx && this->sound.fxEffect(SoundEffectIds::ENGINE_MIL) >= 0);
}

bool SCMission::applyAudioOptions() {
    Config &config = Config::getInstance();
    bool digital = config.getBool("Sound", "digital_fx", true);
    bool synth = config.getBool("Sound", "sound_fx", true);
    bool speech = config.getBool("Sound", "speech", true);
    bool engine = config.getBool("Sound", "engine", true);
    bool music = config.getBool("Sound", "music", true);
    bool effects_changed = digital != this->digital_fx || synth != this->synth_fx || speech != this->speech_on;
    this->effects_by_option = true;
    this->digital_fx = digital;
    this->synth_fx = synth;
    this->speech_on = speech;
    this->engine_on = engine;
    if (music != this->music_on) {
        this->music_on = music;
        if (music) {
            this->resumeMusic();
        } else {
            this->Mixer.stopMusic(true);
        }
    }
    printf("SON: musique %d, voix %d, effets de synthese %d, effets numeriques %d, moteur %d\n", music, speech, synth, digital, engine);
    return effects_changed;
}

void SCMission::resumeMusic() {
    const int eject_tune = 10;
    const int shot_down_tune = 11;
    const int landing_tune = 20;
    int tune = this->mission->mission_data.tune;
    if (this->music_wanted == eject_tune || this->music_wanted == shot_down_tune || this->music_wanted == landing_tune) {
        tune = this->music_wanted;
    }
    this->musicRequest(tune, "musique rallumee");
}

void SCMission::musicRequest(int tune, const char *reason) {
    bool repeated = tune == this->music_wanted;
    this->music_wanted = tune;
    if (!this->music_on) {
        if (!repeated) {
            printf("MUSIC request %d (%s) muette, musique coupee\n", tune, reason);
        }
        return;
    }
    printf("MUSIC request %d (%s) current=%u requested=%u\n", tune, reason, this->Mixer.getMusicID(),
           this->Mixer.getRequestedMusicID());
    this->Mixer.playMusic((uint32_t)tune);
}

// Ponctuations de victoire du joueur : 16 (avion), 17 (défense fixe ou objet au sol), 18 (décor ou XMIT).
bool SCMission::musicIsPunctuation(int tune) {
    return tune >= 16 && tune <= 18;
}

void SCMission::musicPollEvents() {
    SCMusicEvent music_event;
    while (this->Mixer.pollMusicEvent(music_event)) {
        printf("MUSIC event type=%d track=%d from=%d link=%d measure=%d\n", (int)music_event.type, music_event.track,
               music_event.fromTrack, music_event.link, music_event.measure);
        bool punctuation = this->musicIsPunctuation(music_event.track);
        if (music_event.type == SCMusicEvent::TRACK_STARTED && punctuation && this->music_resume_tune >= 0) {
            this->musicRequest(this->music_resume_tune, "reprise apres la ponctuation");
        }
        if (music_event.type == SCMusicEvent::TRACK_FINISHED && this->music_resume_tune >= 0) {
            this->musicRequest(this->music_resume_tune, "piste terminee, reprise");
        }
    }
}

uint8_t SCMission::musicScanEnemies(SCMissionActors *excluded) {
    uint8_t flags = 0;
    Vector3D player_position = this->player->plane->position;
    for (auto actor : this->actors) {
        if (actor == excluded || actor == this->player || !actor->is_active || actor->is_destroyed) {
            continue;
        }
        if (actor->object == nullptr || actor->object->entity == nullptr || !actor->object->alive ||
            actor->team_id != 255) {
            continue;
        }
        Vector3D position = actor->plane != nullptr ? actor->plane->position : actor->object->position;
        if ((position - player_position).Length() >= 18520.0f) {
            continue;
        }
        EntityType type = actor->object->entity->entity_type;
        if (actor->plane != nullptr && type == EntityType::jet && !actor->plane->ejected) {
            flags |= 1;
        }
        if (type == EntityType::swpn || type == EntityType::ground || type == EntityType::xmit ||
            type == EntityType::ship || type == EntityType::carr) {
            flags |= 2;
        }
    }
    return flags;
}

float SCMission::playerDamage() {
    float current = 0.0f;
    float initial = 0.0f;
    for (auto &system : this->player->object->entity->sysm) {
        auto health_system = this->player->plane->system_health.find(system.first);
        for (auto &sub_system : system.second) {
            initial += (float)sub_system.second;
            if (health_system != this->player->plane->system_health.end() &&
                health_system->second.find(sub_system.first) != health_system->second.end()) {
                current += (float)health_system->second[sub_system.first];
            } else {
                current += (float)sub_system.second;
            }
        }
    }
    return initial > 0.0f ? 1.0f - current / initial : 0.0f;
}

bool SCMission::enemyOnPlayerSix() {
    SCPlane *player_plane = this->player->plane;
    for (auto actor : this->actors) {
        if (actor == this->player || actor->plane == nullptr || !actor->is_active || actor->is_destroyed ||
            actor->team_id != 255 || actor->plane->ejected) {
            continue;
        }
        Vector3D to_player = player_plane->position - actor->plane->position;
        if (to_player.Length() >= 3500.0f) {
            continue;
        }
        Vector3D from_player = actor->plane->position - player_plane->position;
        bool nose_on_player = actor->plane->forward.AngleBetween(to_player) < 45.0f;
        bool behind_player = player_plane->forward.DotProduct(&from_player) < 0.0f;
        if (nose_on_player && behind_player) {
            return true;
        }
    }
    return false;
}

bool SCMission::musicFallback() {
    if (this->mission_over && this->mission_won) {
        this->musicRequest(12, "fin de combat, mission terminee et gagnee");
        return true;
    }
    if (this->music_combat_happened && !this->music_end_played) {
        this->music_end_played = true;
        this->musicRequest(13, "fin de combat");
        return true;
    }
    return false;
}

void SCMission::updatePlayerMusic() {
    SCPlane *player_plane = this->player->plane;
    if (player_plane->ejected && !this->music_eject_requested) {
        this->music_eject_requested = true;
        this->musicRequest(10, "ejection du joueur");
    }
    if ((player_plane->crached || !this->player->object->alive) && !player_plane->ejected &&
        !this->music_shot_down_requested) {
        this->music_shot_down_requested = true;
        this->musicRequest(11, "avion du joueur detruit");
    }
    if (player_plane->landed && !this->music_landing_requested) {
        this->music_landing_requested = true;
        this->musicRequest(20, "atterrissage");
    }
}

void SCMission::onMusicUpdate() {
    SCPlane *player_plane = this->player->plane;
    if (player_plane->ejected || player_plane->crached || !this->player->object->alive) {
        return;
    }
    if (this->Mixer.getMusicID() == 20 || this->Mixer.getRequestedMusicID() != this->Mixer.getMusicID()) {
        return;
    }
    uint8_t flags = this->musicScanEnemies(nullptr);
    this->music_enemy_flags = flags;
    if (flags == 0) {
        this->musicFallback();
        return;
    }
    this->music_combat_happened = true;
    int tune = 19;
    const char *reason = "menaces au sol seules";
    float damage = this->playerDamage();
    if (this->player->weapon_shooted_at_me != nullptr || this->player_tail_threat != nullptr) {
        tune = 9;
        reason = "missile ou avion sur le joueur";
    } else if (this->enemyOnPlayerSix()) {
        tune = 5;
        reason = "ennemi dans les six heures";
    } else if (damage >= 0.75f) {
        tune = 7;
        reason = "degats >= 75 %";
    } else if (damage >= 0.35f) {
        tune = 6;
        reason = "degats >= 35 %";
    } else if (flags & 1) {
        tune = 4;
        reason = "avion ennemi proche";
    }
    if ((uint32_t)tune != this->Mixer.getMusicID()) {
        this->musicRequest(tune, reason);
    }
}

void SCMission::onActorDestroyed(SCMissionActors *actor) {
    SCPlane *player_plane = this->player->plane;
    if (actor == this->player || player_plane->crached || !this->player->object->alive) {
        return;
    }
    if (actor->plane != nullptr && actor->plane->ejected) {
        return;
    }
    if (actor->object == nullptr || actor->object->entity == nullptr) {
        return;
    }
    EntityType type = actor->object->entity->entity_type;
    if (type != EntityType::jet && type != EntityType::swpn && type != EntityType::ground && type != EntityType::ornt &&
        type != EntityType::xmit && type != EntityType::ship && type != EntityType::carr && type != EntityType::lson) {
        return;
    }
    printf("MUSIC destroyed %s#%d team=%d by=%s\n", actor->actor_name.c_str(), actor->actor_id, actor->team_id,
           actor->last_hit_by != nullptr ? actor->last_hit_by->actor_name.c_str() : "none");
    if (actor->team_id == 255) {
        uint8_t before = this->music_enemy_flags;
        uint8_t after = this->musicScanEnemies(actor);
        this->music_enemy_flags = after;
        bool changed = false;
        if ((before & 1) && !(after & 1)) {
            this->musicRequest(19, "dernier avion ennemi abattu");
            changed = true;
        } else if (before != 0 && after == 0) {
            changed = this->musicFallback();
        }
        if (changed || actor->last_hit_by != this->player) {
            return;
        }
        int punctuation = 18;
        if (type == EntityType::jet) {
            punctuation = 16;
        } else if (type == EntityType::swpn || type == EntityType::ground || type == EntityType::ship ||
                   type == EntityType::carr) {
            punctuation = 17;
        }
        int current = (int)this->Mixer.getMusicID();
        this->music_resume_tune = current;
        if (current == 5) {
            this->music_resume_tune = 4;
        } else if (current == 8) {
            this->music_resume_tune = (this->music_enemy_flags & 1) ? 4 : 19;
        } else if (current == 21) {
            this->music_resume_tune = 19;
        }
        this->musicRequest(punctuation, "victoire du joueur");
        return;
    }
    if (actor->team_id == this->player->team_id) {
        this->musicRequest(14, "objet de l'equipe du joueur detruit");
    } else {
        this->musicRequest(15, "objet allie detruit");
    }
}

void SCMission::executeProg(std::vector<PROG> *prog) {
    
}
uint8_t SCMission::getAreaID(Vector3D position) {
    uint8_t area_id = 255;
    float smallest_area_width = (std::numeric_limits<float>::max)();
    
    for (auto ar: this->mission->mission_data.areas) {
        if (ar->contains(position)) {
            if (area_id == 255 || ar->AreaWidth <= smallest_area_width) {
                smallest_area_width = ar->AreaWidth;
                area_id = ar->id;
            }
        }
    }
    
    return area_id;
}
SCMissionScene *SCMission::findSceneAt(Vector3D position) {
    std::vector<AREA *> &areas = this->mission->mission_data.areas;
    for (auto sc_scene: this->scenes) {
        MISN_SCEN *scene = sc_scene->scene;
        if (scene->is_enabled == 0) {
            continue;
        }
        uint16_t area_index = (uint16_t) scene->area_id;
        if (area_index >= areas.size()) {
            continue;
        }
        if (areas[area_index]->contains(position)) {
            return sc_scene;
        }
    }
    return nullptr;
}

float SCMission::minAirSpeed(SCPlane *plane) {
    return SCMission::kMinAirSpeed;
}

Vector3D SCMission::activationOrigin(SCMissionActors *actor) {
    for (auto spot : this->mission->mission_data.spots) {
        if (spot->area_id == actor->object->area_id) {
            return spot->position;
        }
    }
    return this->mission->mission_data.areas[actor->object->area_id]->position;
}

float SCMission::groundUnder(SCMissionActors *actor) {
    return this->area->getY(actor->object->position.x, actor->object->position.z);
}

void SCMission::placeRelativeToPlayer(SCMissionActors *actor) {
    if (this->player == nullptr || this->player->plane == nullptr) {
        return;
    }
    SCPlane *player_plane = this->player->plane;
    MISN_PART *part = actor->object;
    Matrix orientation;
    orientation.Identity();
    orientation.rotateM(tenthOfDegreeToRad(player_plane->yaw), 0, 1, 0);
    orientation.rotateM(tenthOfDegreeToRad(player_plane->pitch), 1, 0, 0);
    orientation.rotateM(tenthOfDegreeToRad(player_plane->roll), 0, 0, 1);
    Vector3D offset = part->relative_position;
    Vector3D position = {
        player_plane->x,
        player_plane->y,
        player_plane->z
    };
    position.x += offset.x * orientation.v[0][0] + offset.y * orientation.v[1][0] + offset.z * orientation.v[2][0];
    position.y += offset.x * orientation.v[0][1] + offset.y * orientation.v[1][1] + offset.z * orientation.v[2][1];
    position.z += offset.x * orientation.v[0][2] + offset.y * orientation.v[1][2] + offset.z * orientation.v[2][2];
    part->position = position;

    float nose_x = -orientation.v[2][0];
    float nose_z = -orientation.v[2][2];
    float heading = radToDegree(atan2f(nose_x, -nose_z)) + (float) part->relative_azymuth;
    heading = fmodf(heading, 360.0f);
    if (heading < 0.0f) {
        heading += 360.0f;
    }
    part->azymuth = (uint16_t) roundf(heading) % 360;

    if (actor->plane != nullptr) {
        actor->plane->x = position.x;
        actor->plane->y = position.y;
        actor->plane->z = position.z;
        actor->plane->yaw = norm3600((360.0f - heading) * 10.0f);
        // Vitesse initiale le long du nouveau nez (AIAircraft_SpawnAndConditionalLoadProfile_53363).
        float ground = this->area->getY(position.x, position.z);
        bool airborne = position.y - ground > 10.0f;
        if (airborne) {
            actor->plane->on_ground = false;
        }
        if (part->speed != 0 || airborne) {
            float spawn_yaw = tenthOfDegreeToRad(actor->plane->yaw);
            float spawn_speed = (float) part->speed;
            // départ en vol : au moins 150 noeuds le long du nez, sinon l'avion décroche
            float min_air_speed = this->minAirSpeed(actor->plane);
            if (airborne && spawn_speed < min_air_speed) {
                printf("MISSION: %s place en vol pres du joueur a %.0f m d'altitude, vitesse %.1f m/s portee a %.1f m/s\n", part->member_name.c_str(), position.y - ground, spawn_speed, min_air_speed);
                spawn_speed = min_air_speed;
            }
            actor->plane->velocity = Vector3D(-sinf(spawn_yaw) * spawn_speed, 0.0f, -cosf(spawn_yaw) * spawn_speed);
        }
        if (actor->pilot != nullptr) {
            actor->pilot->target_azimut = actor->plane->yaw / 10.0f;
        }
    }
}

void SCMission::startScenes() {
    std::vector<AREA *> &areas = this->mission->mission_data.areas;
    this->global_scene = nullptr;
    this->current_scene = nullptr;
    for (auto sc_scene: this->scenes) {
        if ((uint16_t) sc_scene->scene->area_id >= areas.size()) {
            this->global_scene = sc_scene;
            break;
        }
    }
    if (this->global_scene != nullptr) {
        MissionEventSceneActivated global_activated;
        global_activated.scene = this->global_scene->scene;
        global_activated.mission = this;
        this->messageBus.publish(std::make_unique<MissionEventSceneActivated>(global_activated));
    }
    if (this->player != nullptr && this->player->plane != nullptr) {
        Vector3D player_position = {
            this->player->plane->x,
            this->player->plane->y,
            this->player->plane->z
        };
        this->current_scene = this->findSceneAt(player_position);
        if (this->current_scene != nullptr) {
            MissionEventSceneActivated current_activated;
            current_activated.scene = this->current_scene->scene;
            current_activated.mission = this;
            this->messageBus.publish(std::make_unique<MissionEventSceneActivated>(current_activated));
        }
    }
}
void SCMission::finishScenes() {
    if (this->global_scene != nullptr) {
        this->global_scene->runLeaving();
    }
    if (this->current_scene != nullptr && this->current_scene != this->global_scene) {
        this->current_scene->runLeaving();
    }
}

SCProg *SCMission::createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id) {
    return new SCProg(actor, prog, this, prog_id);
}
