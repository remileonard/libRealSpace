#include "PSStrike.h"
#include "PSVirtualCockpit.h"
#include "PSFlightOptions.h"
#include "PSPlane.h"
#include "PSArea.h"
#include "PSState.h"
#include "PSEntity.h"
#include "PSMissionActors.h"
#include "../engine/gametimer.h"
#include "../engine/EventManager.h"
#include "../engine/keyboard.h"

void PSStrike::start(void) {
    IActivity::start();
}

SCMission *PSStrike::createMission(char const *missionName) {
    return new PSMission(missionName, &object_cache);
}

void PSStrike::setMission(char const *missionName) {
    if (Mixer.isSoundPlaying(5)) {
        Mixer.stopSound(5);
    }
    Mixer.stopMusic();
    this->manned_turret = nullptr;
    SCStrike::setMission(missionName);
    this->selectFirstWeapon();
    this->current_mission->startMusic();
    printf("PSStrike: mission %s, musique %d\n", missionName, this->current_mission->mission->mission_data.tune + 1);
    verticalOffset = 0.0f;
    SCStrike::verticalOffset = 0.0f;
    SCRenderer::instance().verticalOffset = verticalOffset;
    SCRenderer::instance().initRenderCameraView();
}
PSStrike::PSStrike() {
}

PSStrike::~PSStrike() {
}

// panneau ALT+O de Pacific Strike ; écran de sortie de SCFlightOptions (RESTART.SHP)
SCFlightOptions *PSStrike::createFlightOptions() {
    return new PSFlightOptions();
}

void PSStrike::refreshFlightSettings() {
    SCStrike::refreshFlightSettings();
    PSState &state = PSState::getInstance();
    int flight_model = state.flightOption(PSState::OPTION_FLIGHT_MODEL, true);
    int enemy_ai = state.flightOption(PSState::OPTION_ENEMY_AI, true);
    bool easy_landings = state.flightOption(PSState::OPTION_EASY_LANDINGS, false) != 0;
    this->player_plane->infinite_ammo = state.flightOption(PSState::OPTION_UNLIMITED_AMMO, false) != 0;
    this->current_mission->show_weapons = state.flightOption(PSState::OPTION_SHOW_WEAPON, false) != 0;
    for (auto actor : this->current_mission->actors) {
        PSPlane *plane = dynamic_cast<PSPlane *>(actor->plane);
        if (plane != nullptr) {
            plane->setDifficulty(flight_model, enemy_ai);
        }
    }
    PSPlane *player = dynamic_cast<PSPlane *>(this->player_plane);
    if (player != nullptr) {
        player->setDifficulty(flight_model, enemy_ai);
        player->setFlightOptions(true, easy_landings);
    }
    this->weapon_camera = state.flightOption(PSState::OPTION_WEAPON_CAMERA, false) != 0;
    this->victim_view = state.flightOption(PSState::OPTION_VICTIM_CAMERA, false) != 0;
    this->auto_switching = state.flightOption(PSState::OPTION_AUTO_CAMERA_SWITCH, false) != 0;
    this->terrain_in_gun_camera = true;
    this->refreshGraphicSettings();
    printf("CAMERA: Pacific Strike, victime %d, arme %d, retour automatique %d\n", this->victim_view, this->weapon_camera, this->auto_switching);
    PSMission *mission = dynamic_cast<PSMission *>(this->current_mission);
    if (mission != nullptr && mission->applyFlightOptions()) {
        this->stopAllSounds("reglages audio");
    }
    printf("PSStrike: reglages appliques, modele de vol %d, IA ennemie %d, munitions illimitees %d, atterrissage facile %d, armes visibles %d\n", flight_model, enemy_ai, this->player_plane->infinite_ammo, easy_landings, this->current_mission->show_weapons);
}

void PSStrike::refreshGraphicSettings() {
    static const std::map<int, int> VIEW_DISTANCES = {
        {0, 160000},
        {1, 100000},
        {2, 40000}
    };
    PSState &state = PSState::getInstance();
    SCRenderer &renderer = SCRenderer::getInstance();
    int distance = state.flightOption(PSState::OPTION_TERRAIN_DISTANCE, true);
    if (VIEW_DISTANCES.count(distance) == 0) {
        distance = 0;
    }
    renderer.show_textured = state.flightOption(PSState::OPTION_OBJECT_TEXTURES, false) != 0;
    renderer.object_gouraud = state.flightOption(PSState::OPTION_OBJECT_SHADING, false) != 0;
    renderer.lodLevel = state.flightOption(PSState::OPTION_OBJECT_DETAIL, true);
    renderer.max_view_distance = VIEW_DISTANCES.at(distance);
    renderer.resetCameraPerspective();
    PSArea *map = dynamic_cast<PSArea *>(this->current_mission->area);
    if (map != nullptr) {
        map->sky_texture = state.flightOption(PSState::OPTION_SKY_TEXTURE, false) != 0;
        map->water_texture = state.flightOption(PSState::OPTION_WATER_TEXTURE, false) != 0;
        printf("PSStrike: ciel texture %d, mer texturee %d\n", map->sky_texture, map->water_texture);
    }
    printf("PSStrike: textures des objets %d, degrade %d, niveau de detail le plus fin %d, distance de vue %d m\n", renderer.show_textured, renderer.object_gouraud, renderer.lodLevel, renderer.max_view_distance);
}

void PSStrike::keyInfiniteAmmoToggle() {
    PSState &state = PSState::getInstance();
    this->player_plane->infinite_ammo = !this->player_plane->infinite_ammo;
    state.setFlightOption(PSState::OPTION_UNLIMITED_AMMO, false, this->player_plane->infinite_ammo ? 1 : 0);
    printf("PSStrike: munitions illimitees %d\n", this->player_plane->infinite_ammo);
}

SCCockpit *PSStrike::createCockpit() {
    return new PSCockpit();
}

// Cockpit 3D de Pacific Strike ; PSStrike::createCockpit rend toujours un PSCockpit.
SCVirtualCockpit *PSStrike::createVirtualCockpit(SCCockpit *cockpit) {
    return new PSVirtualCockpit(static_cast<PSCockpit *>(cockpit));
}

// Tir de l'arme choisie ; un canon ou une bombe n'ont pas besoin de cible.
void PSStrike::firePrimary() {
    if (this->manned_turret != nullptr) {
        this->manned_turret->manualFire(this->player_plane->infinite_ammo);
        return;
    }
    if (this->player_plane->selected_weapon < 0 || (size_t)this->player_plane->selected_weapon >= this->player_plane->weaps_load.size()) {
        return;
    }
    if (this->player_plane->weaps_load[this->player_plane->selected_weapon] == nullptr) {
        return;
    }
    this->player_plane->Shoot(this->player_plane->selected_weapon, this->target, this->current_mission);
    this->cockpit->is_shooting = true;
}

// Premier point d'emport chargé.
void PSStrike::selectFirstWeapon() {
    for (size_t i = 0; i < this->player_plane->weaps_load.size(); i++) {
        if (this->player_plane->weaps_load[i] != nullptr) {
            this->player_plane->selected_weapon = (int)i;
            printf("PSStrike: arme choisie %s (point %zu)\n", this->player_plane->weaps_load[i]->name.c_str(), i);
            return;
        }
    }
}

void PSStrike::selectNextWeapon() {
    PSPlane *plane = static_cast<PSPlane *>(this->player_plane);
    if (!plane->nextOrdnance()) {
        this->showStatus("None");
        return;
    }
    this->showStatus(plane->weaponText());
}

void PSStrike::showStatus(const std::string &text) {
    this->cockpit->showStatus(text);
}

bool PSStrike::isSystemLost(const char *name) {
    return static_cast<PSPlane *>(this->player_plane)->systemDamagePercent(name) >= 100;
}

void PSStrike::keyMfdWeapons() {
    int modifiers = EventManager::getInstance().getKeyModifiers();
    if ((modifiers & KEY_MOD_ALT) != 0) {
        PSState &state = PSState::getInstance();
        bool shown = !this->current_mission->show_weapons;
        this->current_mission->show_weapons = shown;
        state.setFlightOption(PSState::OPTION_SHOW_WEAPON, false, shown ? 1 : 0);
        printf("PSStrike: armes visibles %d\n", shown ? 1 : 0);
        return;
    }
    if ((modifiers & (KEY_MOD_CTRL | KEY_MOD_SHIFT)) != 0) {
        return;
    }
    this->selectNextWeapon();
}

void PSStrike::keyWeaponModeToggle() {
    PSPlane *plane = static_cast<PSPlane *>(this->player_plane);
    if ((EventManager::getInstance().getKeyModifiers() & KEY_MOD_SHIFT) != 0) {
        bool selected = plane->selectAllGuns();
        printf("PSStrike: tous les canons %d, %d armes\n", selected ? 1 : 0, plane->armedGuns());
        return;
    }
    if (!plane->nextGuns()) {
        this->showStatus("You have no guns");
        return;
    }
    this->showStatus(plane->weaponText());
}

void PSStrike::cycleTarget(int direction, bool friends) {
    const float range = 15000.0f;
    SCMissionActors *player = this->current_mission->player;
    std::multimap<float, SCMissionActors *> by_distance;
    for (auto actor : this->current_mission->actors) {
        if (actor == player || !actor->is_active || actor->is_destroyed || actor->is_hidden || actor->object->entity == nullptr) {
            continue;
        }
        if ((actor->team_id == player->team_id) != friends) {
            continue;
        }
        Vector3D position = actor->object->position;
        if (actor->plane != nullptr) {
            position = Vector3D(actor->plane->x, actor->plane->y, actor->plane->z);
        }
        Vector3D delta(position.x - this->player_plane->x, position.y - this->player_plane->y, position.z - this->player_plane->z);
        if (delta.Length() <= range) {
            by_distance.insert(std::make_pair(delta.Length(), actor));
        }
    }
    std::vector<SCMissionActors *> candidates;
    for (auto &entry : by_distance) {
        candidates.push_back(entry.second);
    }
    if (candidates.empty()) {
        printf("CIBLE: aucune cible %s a moins de 15 km\n", friends ? "alliee" : "ennemie");
        return;
    }
    int total = (int)candidates.size();
    int chosen = direction > 0 ? 0 : total - 1;
    for (int i = 0; i < total; i++) {
        if (candidates[i] == this->target) {
            chosen = (i + direction + total) % total;
            break;
        }
    }
    this->setTarget(candidates[chosen]);
    printf("CIBLE: %s, %d sur %d, %s\n", this->target->actor_name.c_str(), chosen + 1, total, friends ? "allie" : "ennemi");
}

void PSStrike::keyTargetNearest() {
    int modifiers = EventManager::getInstance().getKeyModifiers();
    if ((modifiers & KEY_MOD_SHIFT) != 0) {
        this->setTarget(nullptr);
        printf("CIBLE: abandonnee\n");
        return;
    }
    int direction = (modifiers & KEY_MOD_CTRL) != 0 ? -1 : 1;
    this->cycleTarget(direction, (modifiers & KEY_MOD_ALT) != 0);
}

void PSStrike::keyMfdRadar() {
    if ((EventManager::getInstance().getKeyModifiers() & KEY_MOD_ALT) != 0) {
        return;
    }
    this->keyCommRadio();
}

void PSStrike::keyToggleBrakes() {
    bool on_ground = this->player_plane->on_ground;
    if ((EventManager::getInstance().getKeyModifiers() & KEY_MOD_CTRL) != 0) {
        if (!on_ground) {
            this->keyEject();
        }
        return;
    }
    bool open = this->player_plane->GetSpoilers() != 0;
    if (on_ground) {
        SCStrike::keyToggleBrakes();
        this->showStatus(open ? "Brakes Off" : "Brakes On");
        return;
    }
    if (this->player_plane->object->entity->jdyn->drag_airbrake == 0.0f) {
        return;
    }
    if (this->isSystemLost("BRAKES")) {
        this->showStatus("Speed Brake Jammed");
        return;
    }
    SCStrike::keyToggleBrakes();
    this->showStatus(open ? "Speed Brake Closed" : "Speed Brake Open");
}

void PSStrike::keyLandingGear() {
    if (this->player_plane->on_ground) {
        return;
    }
    if (this->isSystemLost("LANDGEAR")) {
        this->showStatus("Gear Up");
        return;
    }
    SCStrike::keyLandingGear();
    this->showStatus(this->player_plane->GetWheel() != 0 ? "Gear Down" : "Gear Up");
}

void PSStrike::keyToggleFlaps() {
    if ((EventManager::getInstance().getKeyModifiers() & KEY_MOD_SHIFT) != 0) {
        return;
    }
    if (this->isSystemLost("FLAPS")) {
        this->showStatus("Flaps Inoperative");
        return;
    }
    SCStrike::keyToggleFlaps();
    this->showStatus(this->player_plane->GetFlaps() != 0 ? "Flaps Extended" : "Flaps Retracted");
}

void PSStrike::keyThrottleUp() {
    this->player_plane->SetThrottle((std::min)((int)this->player_plane->GetThrottle() + 1, 100));
}

void PSStrike::keyThrottleDown() {
    this->player_plane->SetThrottle((std::max)((int)this->player_plane->GetThrottle() - 1, 0));
}

void PSStrike::keyViewBehind() {
    bool changed = !this->isChaseView();
    this->startChaseView();
    if (changed) {
        this->showStatus("Chase Camera");
    }
}

void PSStrike::showViewedObject(SCMissionActors *actor) {
    PSEntity *entity = static_cast<PSEntity *>(actor->object->entity);
    std::string name = entity->display_name.empty() ? entity->name : entity->display_name;
    if (actor->plane != nullptr && actor->team_id == this->current_mission->player->team_id && actor->profile != nullptr && !actor->profile->radi.info.callsign.empty()) {
        name = actor->profile->radi.info.callsign + "-" + name;
    }
    this->showStatus(name);
}

void PSStrike::viewNextObject(bool on_ground) {
    const uint8_t air_target = 1;
    const uint8_t ground_target = 2;
    const float range = 15000.0f;
    uint8_t wanted = on_ground ? ground_target : air_target;
    SCCameraDirector *director = this->current_mission->camera_director;
    SCMissionActors *player = this->current_mission->player;
    const std::vector<SCMissionActors *> &actors = this->current_mission->actors;
    size_t current = std::find(actors.begin(), actors.end(), director->activeSubject()) - actors.begin();
    for (size_t i = 1; i < actors.size(); i++) {
        SCMissionActors *actor = actors[(current + i) % actors.size()];
        if (this->isActorGone(actor) || actor->object->entity == nullptr || actor->object->entity->target_type != wanted) {
            continue;
        }
        if (actor != player && actor->is_hidden) {
            continue;
        }
        Vector3D position = actor->object->position;
        if (actor->plane != nullptr) {
            position = Vector3D(actor->plane->x, actor->plane->y, actor->plane->z);
        }
        Vector3D delta(position.x - this->player_plane->x, position.y - this->player_plane->y, position.z - this->player_plane->z);
        if (delta.Length() < range) {
            director->follow(actor);
            this->showViewedObject(actor);
            return;
        }
    }
    printf("CAMERA: aucun autre objet %s a moins de 15 km\n", on_ground ? "au sol" : "en vol");
}

void PSStrike::keyViewExternal() {
    int modifiers = EventManager::getInstance().getKeyModifiers();
    if ((modifiers & KEY_MOD_SHIFT) != 0) {
        this->keyViewCockpit();
        return;
    }
    if (this->isExternalView()) {
        this->viewNextObject((modifiers & KEY_MOD_CTRL) != 0);
        return;
    }
    this->startExternalView();
    this->showViewedObject(this->current_mission->player);
}

void PSStrike::keyViewTarget() {
    if (this->manned_turret != nullptr) {
        return;
    }
    PSMissionActorsTurret *turret = this->gunnerTurret();
    if (turret == nullptr) {
        printf("CAMERA: pas de poste de mitrailleur sur cet avion\n");
        return;
    }
    PSCockpit *cockpit = static_cast<PSCockpit *>(this->cockpit);
    cockpit->openGunnerSeat(static_cast<PSEntity *>(this->player_plane->object->entity)->gunner_cockpit);
    this->manned_turret = turret;
    turret->manned = true;
    turret->steer(0.0f, 0.0f);
    this->camera_mode = View::FRONT;
    this->cockpit->is_3d_cockpit = false;
    this->zoom_cockpit = false;
    this->pilote_lookat.x = 0;
    printf("CAMERA: poste du mitrailleur, %s, munitions %d\n", turret->actor_name.c_str(), turret->object->entity->swpn_data->weapons_round);
}

PSMissionActorsTurret *PSStrike::gunnerTurret() {
    PSEntity *entity = static_cast<PSEntity *>(this->player_plane->object->entity);
    PSMission *mission = dynamic_cast<PSMission *>(this->current_mission);
    if (entity->gunner_turret.empty() || mission == nullptr) {
        return nullptr;
    }
    const std::string name = Assets.object_root_path + entity->gunner_turret + ".IFF";
    for (PSMissionActorsTurret *turret : mission->turrets) {
        if (turret->parent == mission->player && turret->mount->name == name) {
            return turret;
        }
    }
    return nullptr;
}

void PSStrike::leaveTurret() {
    if (this->manned_turret == nullptr) {
        return;
    }
    this->manned_turret->manned = false;
    this->manned_turret = nullptr;
    static_cast<PSCockpit *>(this->cockpit)->closeGunnerSeat();
    printf("CAMERA: poste du mitrailleur quitte\n");
}

void PSStrike::keyLookForward() {
    if (this->manned_turret != nullptr) {
        this->leaveTurret();
        return;
    }
    SCStrike::keyLookForward();
}

void PSStrike::steerTurret() {
    const float degrees_per_second = 75.0f;
    const float mouse_range = 180.0f;
    PSMissionActorsTurret *turret = this->manned_turret;
    SCPlane *plane = this->player_plane;
    if (!this->pause_simu) {
        if (this->mouse_control) {
            float side = (float)plane->control_stick_x / ((float)Screen->logical_width / 2.0f);
            float height = (float)plane->control_stick_y / ((float)Screen->logical_height / 2.0f);
            turret->steer(-side * mouse_range, -height * mouse_range);
        } else {
            PSPlane *flown = static_cast<PSPlane *>(plane);
            float side = flown->stickSide(this->max_stick_x);
            float height = flown->stickHeight(this->max_stick_y);
            float step = degrees_per_second * GameTimer::getInstance().getDeltaTime();
            turret->steer(turret->azimuth - side * step, turret->elevation + height * step);
        }
    }
    plane->SetNormalizedStick(false, 0.0f, 0.0f);
    plane->control_stick_x = 0;
    plane->control_stick_y = 0;
}

void PSStrike::afterCameraPlaced() {
    SCStrike::afterCameraPlaced();
    if (this->manned_turret == nullptr) {
        return;
    }
    const float far_away = 10000.0f;
    Vector3D position = this->manned_turret->gunPosition();
    Vector3D aim = position + this->manned_turret->barrelToWorld(Vector3D(1.0f, 0.0f, 0.0f)) * far_away;
    Vector3D up = this->manned_turret->barrelToWorld(Vector3D(0.0f, 1.0f, 0.0f));
    this->camera->SetPosition(&position);
    this->camera->lookAt(&aim, &up);
}

void PSStrike::renderWorld() {
    SCStrike::renderWorld();
    this->renderLandingOfficers();
}

void PSStrike::renderLandingOfficers() {
    for (auto actor : this->current_mission->actors) {
        PSMissionActorsShip *ship = dynamic_cast<PSMissionActorsShip *>(actor);
        if (ship != nullptr && ship->officer != nullptr) {
            ship->officer->render();
        }
    }
}

void PSStrike::afterCockpitSceneRendered() {
    PSCockpitDef *seat = static_cast<PSCockpit *>(this->cockpit)->gunnerSeat();
    if (this->manned_turret == nullptr || seat == nullptr || seat->REAL.OBJS == nullptr) {
        return;
    }
    const size_t offset_size = 12;
    Vector3D offset(0.0f, 0.0f, 0.0f);
    if (seat->REAL.INFO.size() >= offset_size) {
        ByteStream bs(seat->REAL.INFO.data(), seat->REAL.INFO.size());
        offset.z = bs.ReadFixedFloatLE();
        offset.x = bs.ReadFixedFloatLE();
        offset.y = bs.ReadFixedFloatLE();
    }
    SCPlane *plane = this->player_plane;
    Vector3D position = this->manned_turret->gunPosition() + this->manned_turret->parentToWorld(offset);
    Vector3D orientation(tenthOfDegreeToRad(plane->yaw + 900), tenthOfDegreeToRad(plane->pitch), -tenthOfDegreeToRad(plane->roll));
    Renderer.setCockpitModel(seat->REAL.OBJS, true);
    Renderer.drawModel(seat->REAL.OBJS, position, orientation);
}

void PSStrike::keyViewWeapons() {
    bool changed = !this->isPadlockView() && this->current_mission->player->target != nullptr;
    this->viewPadlock();
    if (changed) {
        this->showStatus("Target View");
    }
}

bool PSStrike::toggleCamera(int option, const char *name) {
    PSState &state = PSState::getInstance();
    bool enabled = state.flightOption(option, false) == 0;
    state.setFlightOption(option, false, enabled ? 1 : 0);
    this->showStatus(std::string(name) + (enabled ? " ON" : " OFF"));
    return enabled;
}

void PSStrike::keyMfdTargetCamera() {
    this->victim_view = this->toggleCamera(PSState::OPTION_VICTIM_CAMERA, "Victim Camera");
}

void PSStrike::keySpecKey1() {
    this->weapon_camera = this->toggleCamera(PSState::OPTION_WEAPON_CAMERA, "Weapon Camera");
}

bool PSStrike::isPilotSeatView() {
    switch (this->camera_mode) {
    case View::FRONT:
    case View::RIGHT:
    case View::LEFT:
    case View::REAR:
    case View::REAL:
    case View::EYE_ON_TARGET:
    case View::CONTROLLER_LOOK:
        return true;
    default:
        return false;
    }
}

void PSStrike::afterInput() {
    SCStrike::afterInput();
    PSMission *mission = dynamic_cast<PSMission *>(this->current_mission);
    if (mission != nullptr) {
        mission->pilot_seat_view = this->isPilotSeatView();
    }
    if (this->manned_turret != nullptr) {
        if (this->camera_mode != View::FRONT || this->isPlayerKilled() || this->player_plane->ejected) {
            this->leaveTurret();
        } else {
            this->steerTurret();
        }
    }
    if (this->flight_options != nullptr && this->flight_options->is_open) {
        return;
    }
    if (m_keyboard->isKeyJustPressed(SDL_SCANCODE_GRAVE)) {
        this->player_plane->SetThrottle(0);
        printf("PSStrike: gaz coupes\n");
    }
}

// Joueur à l'arrêt (vitesse 0 dans son PART) : les scènes de départ placent d'abord les navires, puis l'avion est posé sur
// le sol sous lui, pont d'un porte-avions compris, train sorti et manette à 0. Les autres départs sont ceux de SCStrike.
void PSStrike::placePlayer() {
    MISN_PART *part = this->current_mission->player->object;
    if (part->speed != 0) {
        SCStrike::placePlayer();
        return;
    }
    MessageBus::getInstance().processEvents();
    float rest = this->area->getY(this->player_plane->x, this->player_plane->z) + this->player_plane->ground_clearance;
    if (fabsf(rest - this->player_plane->y) > 10.0f) {
        printf("PSStrike: joueur a l'arret, altitude %.1f, trop loin du sol %.1f : depart en vol\n", this->player_plane->y, rest);
        SCStrike::placePlayer();
        return;
    }
    printf("PSStrike: joueur pose a l'arret, altitude du fichier %.1f, altitude posee %.1f\n", this->player_plane->y, rest);
    this->player_plane->y = rest;
    part->position.y = rest;
    this->new_position.y = rest;
    this->player_plane->on_ground = true;
    this->player_plane->SetThrottle(0);
    this->player_plane->vz = 0;
    this->player_plane->velocity = Vector3D(0.0f, 0.0f, 0.0f);
    if (this->player_plane->GetWheel() == 0) {
        this->player_plane->SetWheel();
    }
}

void PSStrike::keyEject() {
    if (this->player_plane->ejected) {
        return;
    }
    SCStrike::keyEject();
    PSMission *mission = dynamic_cast<PSMission *>(this->current_mission);
    PSPlane *plane = dynamic_cast<PSPlane *>(this->player_plane);
    mission->playerEjected(plane->systemDamagePercent("PLAYER"));
}

void PSStrike::endMission() {
    if (this->current_mission->exit_code == 0) {
        uint8_t code = PSState::EXIT_LANDED;
        const char *reason = "fin de mission demandee";
        if (this->player_plane->ejected) {
            code = PSState::EXIT_RESCUED;
            reason = "joueur ejecte et recupere";
        } else if (this->isPlayerKilled()) {
            code = PSState::EXIT_KILLED;
            reason = "joueur tue";
        }
        this->current_mission->setExitCode(code, reason);
    }
    this->stopAllSounds("fin de mission demandee");
}
