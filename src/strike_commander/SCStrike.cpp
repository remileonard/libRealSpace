//
//  SCStrike.cpp
//  libRealSpace
//
//  Created by fabien sanglard on 1/28/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "precomp.h"
#include <cctype>
#include <tuple>
#include <optional>
#include <algorithm>
#include <cmath>
#include "../engine/EventManager.h"
#include "SCStrike.h"
#include "../realspace/block_def.h"
#include "../engine/gametimer.h"
#define SC_WORLD 1100
#define RENDER_DISTANCE 40000.0f
#define AUTOPILOTE_TIMEOUT 1000
#define AUTOPILOTE_SPEED 4

static Matrix invertRigidBodyMatrix(const Matrix& m) {
    Matrix out;
    out.Identity();
    for (int r = 0; r < 3; ++r) {
        for (int c = 0; c < 3; ++c) {
            out.v[c][r] = m.v[r][c];
        }
    }
    const float tx = m.v[3][0];
    const float ty = m.v[3][1];
    const float tz = m.v[3][2];
    out.v[3][0] = -(out.v[0][0] * tx + out.v[1][0] * ty + out.v[2][0] * tz);
    out.v[3][1] = -(out.v[0][1] * tx + out.v[1][1] * ty + out.v[2][1] * tz);
    out.v[3][2] = -(out.v[0][2] * tx + out.v[1][2] * ty + out.v[2][2] * tz);
    return out;
}

static void drawTargetSquareOverlay(int32_t viewportW,
                                int32_t viewportH,
                                const Matrix& projection,
                                const Matrix& view,
                                const Vector3D& targetWorldPos) {
    Vector3DHomogeneous v = {targetWorldPos.x, targetWorldPos.y, targetWorldPos.z, 1.0f};
    Matrix viewM = view;
    Matrix projM = projection;
    Vector3DHomogeneous viewPos = viewM.multiplyMatrixVector(v);
    Vector3DHomogeneous clipPos = projM.multiplyMatrixVector(viewPos);

    if (clipPos.w <= 0.0f) {
        return;
    }

    const float ndcX = clipPos.x / clipPos.w;
    const float ndcY = clipPos.y / clipPos.w;
    const float ndcZ = clipPos.z / clipPos.w;

    if (ndcX < -1.0f || ndcX > 1.0f || ndcY < -1.0f || ndcY > 1.0f || ndcZ < -1.0f || ndcZ > 1.0f) {
        return;
    }

    const int px = (int)((ndcX * 0.5f + 0.5f) * (float)viewportW);
    const int py = (int)((0.5f - ndcY * 0.5f) * (float)viewportH);
    
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0.0, (double)viewportW, (double)viewportH, 0.0, -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    glDisable(GL_DEPTH_TEST);

    glColor3f(0.0f, 1.0f, 0.0f);
    const float s = 8.0f;
    glBegin(GL_LINE_LOOP);
    glVertex2f((float)px - s, (float)py - s);
    glVertex2f((float)px + s, (float)py - s);
    glVertex2f((float)px + s, (float)py + s);
    glVertex2f((float)px - s, (float)py + s);
    glEnd();

    glEnable(GL_DEPTH_TEST);
    

    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

}
void SCStrike::drawEyeVeil(const Matrix &view) {
    const SCCockpit::ScreenEffect &effect = this->cockpit->screen_effect;
    bool active = effect.fade > 0.0f;
    if (active != this->vr_veil_active) {
        printf("VR: voile %s (fondu %.2f, couleur %.2f %.2f %.2f)\n", active ? "actif" : "retire", effect.fade, effect.color.x, effect.color.y, effect.color.z);
        this->vr_veil_active = active;
    }
    if (!active) {
        return;
    }
    const float distance = 1.6f;
    const float half_size = 20.0f;
    Matrix eye = invertRigidBodyMatrix(view);
    Vector3D right = {
        eye.v[0][0],
        eye.v[0][1],
        eye.v[0][2]
    };
    Vector3D up = {
        eye.v[1][0],
        eye.v[1][1],
        eye.v[1][2]
    };
    Vector3D back = {
        eye.v[2][0],
        eye.v[2][1],
        eye.v[2][2]
    };
    Vector3D position = {
        eye.v[3][0],
        eye.v[3][1],
        eye.v[3][2]
    };
    Vector3D center = position - back * distance;
    Vector3D corners[4] = {
        center - right * half_size + up * half_size,
        center + right * half_size + up * half_size,
        center + right * half_size - up * half_size,
        center - right * half_size - up * half_size
    };
    const int order[6] = {
        0,
        1,
        2,
        0,
        2,
        3
    };
    EffectVertex vertices[6];
    for (int i = 0; i < 6; i++) {
        const Vector3D &corner = corners[order[i]];
        vertices[i].x = corner.x;
        vertices[i].y = corner.y;
        vertices[i].z = corner.z;
        vertices[i].u = 0.0f;
        vertices[i].v = 0.0f;
        vertices[i].r = effect.color.x;
        vertices[i].g = effect.color.y;
        vertices[i].b = effect.color.z;
        vertices[i].a = (std::min)(effect.fade, 1.0f);
    }
    Renderer.clearDepth();
    Renderer.drawTriangles(vertices, 6, 0, BlendMode::Alpha, false);
}

void SCStrike::renderVirtualCockpit() {
    if (this->virtual_cockpit != nullptr) {
        VirtualCockpitContext ctx;
        ctx.camera = this->camera;
        ctx.plane = this->player_plane;
        ctx.eye_y = this->eye_y;
        ctx.gunsight_hud_offset = this->gunsight_hud_offset;
        ctx.mouse_control = this->mouse_control;
        this->virtual_cockpit->render(ctx);
    }
    this->afterCockpitSceneRendered();
}

SCStrike::SCStrike() {
    this->camera_mode = 0;
    this->camera_pos = {-169.0f, 79.0f, -189.0f};
    this->counter = 0;
    if (Game == nullptr) {
        Game = &GameEngine::instance();
    }
    this->m_keyboard = Game->getKeyboard();
    if (this->Screen == nullptr) {
        this->Screen = &RSScreen::instance();
    }
    RSScreen &scr = RSScreen::instance();
    this->max_stick_x = scr.width / 2;
    this->max_stick_y = scr.height / 2;
}

SCStrike::~SCStrike() {
    Game->direct_mouse_control = false;
    Mixer.stopAllSoundFx();
    delete this->flight_options;
    this->flight_options = nullptr;
    delete this->virtual_cockpit;
    this->virtual_cockpit = nullptr;
    delete this->cockpit;
    this->cockpit = nullptr;
    for (auto object : this->simulated_objects) {
        delete object;
    }
    this->simulated_objects.clear();
    this->ejected_object = nullptr;
    if (this->current_mission != nullptr) {
        printf("STRIKE: destruction de la mission %s\n", this->miss_file_name.c_str());
        this->current_mission->cleanup();
        delete this->current_mission;
        this->current_mission = nullptr;
    }
    Renderer.forgetObjects();
}
void SCStrike::registerSimulatorInputs() {
    
}
static constexpr float AUTOPILOT_NEAR_DISTANCE = 500.0f;
static constexpr float AUTOPILOT_GROUND_MARGIN = 610.0f;

bool SCStrike::alreadyNear(Vector3D destination) {
    Vector3D position(this->player_plane->x, this->player_plane->y, this->player_plane->z);
    float distance = (destination - position).Length();
    if (distance >= AUTOPILOT_NEAR_DISTANCE || this->current_mission->findSceneAt(position) != this->current_mission->findSceneAt(destination)) {
        return false;
    }
    printf("AUTOPILOTE: refuse, deja a %.0f m du point\n", distance);
    return true;
}

Vector2D SCStrike::autopilotStop(Vector2D origin, Vector2D destination, float altitude) {
    SCMissionScene *found = this->current_mission->findSceneAt({destination.x, altitude, destination.y});
    if (found == nullptr || found->scene->cast.empty()) {
        return destination;
    }
    float dx = destination.x - origin.x;
    float dz = destination.y - origin.y;
    float distance = sqrtf(dx * dx + dz * dz);
    if (distance <= AUTOPILOT_NEAR_DISTANCE) {
        return origin;
    }
    float part = (distance - AUTOPILOT_NEAR_DISTANCE) / distance;
    printf("AUTOPILOTE: arret a %.0f m du point, la scene contient %d objets\n", AUTOPILOT_NEAR_DISTANCE, (int)found->scene->cast.size());
    return Vector2D(origin.x + dx * part, origin.y + dz * part);
}

void SCStrike::applyArrivalPoint(Vector3D reached) {
    const int no_heading = -1;
    SCMissionScene *found = this->current_mission->findSceneAt(reached);
    if (found == nullptr || !found->scene->has_arrival_point) {
        printf("AUTOPILOTE: arrivee en %.0f %.0f %.0f, pas de point d'arrivee dans la scene\n", reached.x, reached.y, reached.z);
        return;
    }
    MISN_SCEN *scene = found->scene;
    this->player_plane->x = scene->arrival_position.x;
    this->player_plane->y = scene->arrival_position.y;
    this->player_plane->z = scene->arrival_position.z;
    if (scene->arrival_heading != no_heading) {
        this->autopilot_target_azimuth = 360.0f - (float)scene->arrival_heading;
    }
    printf("AUTOPILOTE: scene de la zone %d, point d'arrivee %.0f %.0f %.0f, cap %d\n", scene->area_id, scene->arrival_position.x, scene->arrival_position.y, scene->arrival_position.z, scene->arrival_heading);
}

void SCStrike::autopilotCompute() {
    // correction : sans point de navigation (mission sans plan de vol du joueur), pas de pilote automatique au lieu
    // d'une lecture hors du tableau
    if (this->nav_point_id >= this->current_mission->waypoints.size()) {
        return;
    }
    Vector2D destination = {this->current_mission->waypoints[this->nav_point_id]->spot->position.x,
                            this->current_mission->waypoints[this->nav_point_id]->spot->position.z};
    if (this->alreadyNear(this->current_mission->waypoints[this->nav_point_id]->spot->position)) {
        this->cockpit->showStatus("Already near");
        return;
    }
    this->autopilot_target_azimuth = atan2(this->player_plane->x-destination.x, this->player_plane->z-destination.y);
    this->autopilot_target_azimuth = radToDegree(this->autopilot_target_azimuth);
    this->player_plane->yaw = 0.0f;
    this->player_plane->pitch = 0.0f;
    this->player_plane->roll = 0.0f;
    float dest_y = this->current_mission->waypoints[this->nav_point_id]->spot->position.y;
    Vector2D origine = {this->player_plane->x, this->player_plane->z};
    std::vector<Vector2D> path;
    for (auto area: this->current_mission->mission->mission_data.areas) {
        {
            bool area_active = false;
            for (auto scen: this->current_mission->mission->mission_data.scenes) {
                if (scen->area_id == area->id-1) {
                    area_active = area_active || scen->is_enabled;
                }
            }
            if (!area_active) {
                continue;
            }
            printf("check collision with Areas: %s\n", area->AreaName);
            float flight_y = dest_y;
            float circle_radius = area->radius;
            if (area->AreaType == 'S') {
                float dy = flight_y - area->position.y;
                if (fabs(dy) > area->radius) {
                    printf("Area %s: altitude %.0f hors de la sphere\n", area->AreaName, flight_y);
                    continue;
                }
                circle_radius = sqrtf(area->radius * area->radius - dy * dy);
            } else if (flight_y < area->position.y || flight_y > area->position.y + area->height) {
                printf("Area %s: altitude %.0f hors de %.0f .. %.0f\n", area->AreaName, flight_y, area->position.y,
                       area->position.y + area->height);
                continue;
            }
            if (area->AreaType != 'B') {
                float dx = destination.x - origine.x;
                float dz = destination.y - origine.y;
                float fx = origine.x - area->position.x;
                float fz = origine.y - area->position.z;
                float c = fx * fx + fz * fz - circle_radius * circle_radius;
                if (c <= 0.0f) {
                    printf("We are in area: %s\n", area->AreaName);
                    continue;
                }
                float a = dx * dx + dz * dz;
                float b = 2.0f * (fx * dx + fz * dz);
                float discriminant = b * b - 4.0f * a * c;
                if (a > 0.0f && discriminant >= 0.0f) {
                    float t = (-b - sqrtf(discriminant)) / (2.0f * a);
                    if (t >= 0.0f && t <= 1.0f) {
                        printf("Collision detected with area: %s\n", area->AreaName);
                        path.push_back(Vector2D{ origine.x + t * dx, origine.y + t * dz });
                    }
                }
                continue;
            }
        
            float left   = area->position.x - area->west;
            float right  = area->position.x + area->east;
            float top    = area->position.z - area->north;
            float bottom = area->position.z + area->south;

            auto pointInRect = [&](const Vector2D &pt) -> bool {
                return (pt.x >= left && pt.x <= right && pt.y >= top && pt.y <= bottom);
            };
            if (pointInRect(origine)) {
                printf("We are in area: %s\n", area->AreaName);
                continue;
            }

            auto doLinesIntersect = [&](const Vector2D &p1, const Vector2D &p2,
                                            const Vector2D &p3, const Vector2D &p4) -> std::optional<Vector2D> {
                float r_px = p2.x - p1.x;
                float r_py = p2.y - p1.y;
                float s_px = p4.x - p3.x;
                float s_py = p4.y - p3.y;
                float denominator = r_px * s_py - r_py * s_px;
                if (fabs(denominator) < 1e-6f)
                    return std::nullopt; // lines are parallel

                float t = ((p3.x - p1.x) * s_py - (p3.y - p1.y) * s_px) / denominator;
                float u = ((p3.x - p1.x) * r_py - (p3.y - p1.y) * r_px) / denominator;

                if (t >= 0.0f && t <= 1.0f && u >= 0.0f && u <= 1.0f) {
                    // Return the intersection point
                    return Vector2D { p1.x + t * r_px, p1.y + t * r_py };
                }
                return std::nullopt;
            };

            Vector2D r1 = {left, top};
            Vector2D r2 = {right, top};
            Vector2D r3 = {right, bottom};
            Vector2D r4 = {left, bottom};

            std::optional<Vector2D> i1 = doLinesIntersect(origine, destination, r1, r2);
            std::optional<Vector2D> i2 = doLinesIntersect(origine, destination, r2, r3);
            std::optional<Vector2D> i3 = doLinesIntersect(origine, destination, r3, r4);
            std::optional<Vector2D> i4 = doLinesIntersect(origine, destination, r4, r1);

            if (i1 != std::nullopt ||
                i2 != std::nullopt ||
                i3 != std::nullopt ||
                i4 != std::nullopt)
            {
                printf("Collision detected with area: %s\n", area->AreaName);
            }
            if (i1 != std::nullopt) {
                path.push_back(i1.value());
            }
            if (i2 != std::nullopt) {
                path.push_back(i2.value());
            }
            if (i3 != std::nullopt) {
                path.push_back(i3.value());
            }
            if (i4 != std::nullopt) {
                path.push_back(i4.value());
            }
        }
    }
    if (!path.empty()) {
        Vector2D selectedPoint;
        float minDistSq = (std::numeric_limits<float>::max)();
        for (const auto &pt : path) {
            float dx = pt.x - origine.x;
            float dy = pt.y - origine.y;
            float distSq = dx * dx + dy * dy;
            if (distSq < minDistSq) {
                minDistSq = distSq;
                selectedPoint = pt;
            }
        }
        float to_x = destination.x - selectedPoint.x;
        float to_z = destination.y - selectedPoint.y;
        float to_length = sqrtf(to_x * to_x + to_z * to_z);
        if (to_length > 1.0f) {
            selectedPoint.x += to_x / to_length;
            selectedPoint.y += to_z / to_length;
        }
        printf("Selected point: (%.3f, %.3f)\n", selectedPoint.x, selectedPoint.y);

        this->player_plane->x = selectedPoint.x;
        this->player_plane->z = selectedPoint.y;
        
    } else {
        printf("No intersection points found in path.\n");
        
        Vector2D stop = this->autopilotStop(origine, destination, dest_y);
        this->player_plane->x = stop.x;
        this->player_plane->z = stop.y;
    }
    this->player_plane->y = dest_y;
    this->applyArrivalPoint({this->player_plane->x, dest_y, this->player_plane->z});
    float ground_y = this->current_mission->area->getY(this->player_plane->x, this->player_plane->z);
    if (this->player_plane->y < ground_y) {
        printf("AUTOPILOTE: arrivee sous le sol, altitude %.0f, sol %.0f, altitude retenue %.0f\n", this->player_plane->y, ground_y, ground_y + AUTOPILOT_GROUND_MARGIN);
        this->player_plane->y = ground_y + AUTOPILOT_GROUND_MARGIN;
    } else {
        printf("AUTOPILOTE: arrivee a %.0f, sol %.0f\n", this->player_plane->y, ground_y);
    }
    
    
    
    this->player_plane->ptw.Identity();
    this->player_plane->ptw.translateM(this->player_plane->x, this->player_plane->y, this->player_plane->z);
    this->player_plane->ptw.rotateM(0, 0, 1, 0);
    this->player_plane->ptw.rotateM(0, 1, 0, 0);
    this->player_plane->ptw.rotateM(0, 0, 0, 1);
    this->player_plane->Simulate();
    this->player_plane->alignVelocityToNose();
    Vector3D formation_pos_offset{80.0f, 0.0f, 40.0f};
    int team_number = 1;
    Vector3D prev={this->player_plane->x, this->player_plane->y, this->player_plane->z};
    for (auto team: this->current_mission->friendlies) {
        if (team->is_active && team->object->alive) {
            if (team->plane != nullptr && team->plane != this->player_plane) {
                if (team->pilot != nullptr) {
                    team->pilot->disengageAutopilot();
                    team->pilot->CmdKinematic(false, team->plane->worldVelocity(), team->plane->forward, team->pilot->NosePitch());
                    MessageBus::getInstance().processEvents();
                }
                prev += formation_pos_offset;
                team->taken_off = true;
                team->plane->x = prev.x;
                team->plane->z = prev.z;
                team->plane->y = prev.y;
                team->plane->yaw=0;
                team->plane->pitch=0;
                team->plane->roll=0;
                team->plane->ptw.Identity();
                team->plane->ptw.translateM(team->plane->x, team->plane->y, team->plane->z);
                team->plane->ptw.rotateM(0, 0, 1, 0);
                team->plane->ptw.rotateM(0, 1, 0, 0);
                team->plane->ptw.rotateM(0, 0, 0, 1);
                team->plane->Simulate();
                team->plane->alignVelocityToNose();
                team_number++;
            }
        }
    }
    this->camera_mode = View::AUTO_PILOT;
    this->autopilot_timeout = 400.0f;
}

void SCStrike::firePrimary() {
    if (target != nullptr) {
        SCMissionActors *weapon_target = target;
        SCWeaponLoadoutHardPoint *station = this->player_plane->weaps_load[this->player_plane->selected_weapon];
        if (station != nullptr && station->objct->wdat->weapon_aspec != 0 && !this->player_plane->seekerLocks(station->objct, target)) {
            weapon_target = nullptr;
        }
        this->player_plane->Shoot(this->player_plane->selected_weapon, weapon_target, this->current_mission);
        this->cockpit->is_shooting = true;
    }
}
void SCStrike::selectNextWeapon() {
    if (this->cockpit->show_weapons) {
        int nb_hardpoint = this->player_plane->object->entity->hpts.size() / 2 + 1;
        int next_weapon = (this->player_plane->selected_weapon + 1) % nb_hardpoint;
        if (this->air_weapons_mode) {
            while (true) {
                SCWeaponLoadoutHardPoint *station = this->player_plane->weaps_load[next_weapon];
                if (station != nullptr) {
                    int weapon_id = station->objct->wdat->weapon_id;
                    if (weapon_id == weapon_ids::ID_20MM || weapon_id == weapon_ids::ID_AIM120 ||
                        weapon_id == weapon_ids::ID_AIM9J || weapon_id == weapon_ids::ID_AIM9M) {
                        break;
                    }
                }
                next_weapon = (next_weapon + 1) % nb_hardpoint;
                if (next_weapon == this->player_plane->selected_weapon) {
                    break;
                }
            }
        }
        if ((this->player_plane->weaps_load[this->player_plane->selected_weapon] != nullptr) && (this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id == weapon_ids::ID_20MM) && (!this->air_weapons_mode && this->cockpit->weapon_mode == Hud_weapon_mode::WM_HUD_LCOS)) {
            this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_STRAF;
        } else {
            this->player_plane->selected_weapon = next_weapon;
            if (this->player_plane->weaps_load[this->player_plane->selected_weapon] == nullptr) {
                this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_NONE;
            } else {
                switch (this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct->wdat->weapon_id) {
                case weapon_ids::ID_20MM:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_LCOS;
                    break;
                case weapon_ids::ID_AIM120:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_LRM;
                    break;
                case weapon_ids::ID_AIM9J:
                case weapon_ids::ID_AIM9M:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_SRM;
                    break;
                case weapon_ids::ID_AGM65D:
                case weapon_ids::ID_GBU15:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_IRST;
                    break;
                case weapon_ids::ID_MK20:
                case weapon_ids::ID_MK82:
                case weapon_ids::ID_DURANDAL:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_CCIP;
                    break;
                case weapon_ids::ID_LAU3:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_STRAF;
                    break;
                default:
                    this->cockpit->weapon_mode = Hud_weapon_mode::WM_HUD_NONE;
                    break;
                }
            }
        }

        this->mfd_timeout = 400;
    } else {
        this->cockpit->show_weapons = !this->cockpit->show_weapons;
        this->mfd_timeout = 400;
    }
}
std::map<int, SCStrike::KeyCommand> SCStrike::buildKeyCommandTable() {
    std::map<int, KeyCommand> table;
    table[SimActionOfst::THROTTLE_UP] = { &SCStrike::keyThrottleUp, true };
    table[SimActionOfst::THROTTLE_DOWN] = { &SCStrike::keyThrottleDown, true };
    table[SimActionOfst::THROTTLE_10] = { &SCStrike::keyThrottle10 };
    table[SimActionOfst::THROTTLE_20] = { &SCStrike::keyThrottle20 };
    table[SimActionOfst::THROTTLE_30] = { &SCStrike::keyThrottle30 };
    table[SimActionOfst::THROTTLE_40] = { &SCStrike::keyThrottle40 };
    table[SimActionOfst::THROTTLE_50] = { &SCStrike::keyThrottle50 };
    table[SimActionOfst::THROTTLE_60] = { &SCStrike::keyThrottle60 };
    table[SimActionOfst::THROTTLE_70] = { &SCStrike::keyThrottle70 };
    table[SimActionOfst::THROTTLE_80] = { &SCStrike::keyThrottle80 };
    table[SimActionOfst::THROTTLE_90] = { &SCStrike::keyThrottle90 };
    table[SimActionOfst::THROTTLE_100] = { &SCStrike::keyThrottle100 };
    table[SimActionOfst::AUTOPILOT] = { &SCStrike::keyAutopilot };
    table[SimActionOfst::LOOK_LEFT] = { &SCStrike::keyLookLeft };
    table[SimActionOfst::LOOK_RIGHT] = { &SCStrike::keyLookRight };
    table[SimActionOfst::LOOK_BEHIND] = { &SCStrike::keyLookBehind };
    table[SimActionOfst::LOOK_FORWARD] = { &SCStrike::keyLookForward };
    table[SimActionOfst::PITCH_UP] = { &SCStrike::keyPitchUp, true };
    table[SimActionOfst::PITCH_DOWN] = { &SCStrike::keyPitchDown, true };
    table[SimActionOfst::ROLL_LEFT] = { &SCStrike::keyRollLeft, true };
    table[SimActionOfst::ROLL_RIGHT] = { &SCStrike::keyRollRight, true };
    table[SimActionOfst::FIRE_PRIMARY] = { &SCStrike::keyFirePrimary, true };
    table[SimActionOfst::TOGGLE_MOUSE] = { &SCStrike::keyToggleMouse };
    table[SimActionOfst::LANDING_GEAR] = { &SCStrike::keyLandingGear };
    table[SimActionOfst::TOGGLE_BRAKES] = { &SCStrike::keyToggleBrakes };
    table[SimActionOfst::TOGGLE_FLAPS] = { &SCStrike::keyToggleFlaps };
    table[SimActionOfst::TARGET_NEAREST] = { &SCStrike::keyTargetNearest };
    table[SimActionOfst::MDFS_RADAR] = { &SCStrike::keyMfdRadar };
    table[SimActionOfst::MDFS_DAMAGE] = { &SCStrike::keyMfdDamage };
    table[SimActionOfst::MDFS_WEAPONS] = { &SCStrike::keyMfdWeapons };
    table[SimActionOfst::SHOW_NAVMAP] = { &SCStrike::keyShowNavMap };
    table[SimActionOfst::CHAFF] = { &SCStrike::keyChaff };
    table[SimActionOfst::FLARE] = { &SCStrike::keyFlare };
    table[SimActionOfst::RADAR_ZOOM_IN] = { &SCStrike::keyRadarZoomIn };
    table[SimActionOfst::RADAR_ZOOM_OUT] = { &SCStrike::keyRadarZoomOut };
    table[SimActionOfst::COMM_RADIO] = { &SCStrike::keyCommRadio };
    table[SimActionOfst::COMM_RADIO_M1] = { &SCStrike::keyCommRadioM1 };
    table[SimActionOfst::COMM_RADIO_M2] = { &SCStrike::keyCommRadioM2 };
    table[SimActionOfst::COMM_RADIO_M3] = { &SCStrike::keyCommRadioM3 };
    table[SimActionOfst::COMM_RADIO_M4] = { &SCStrike::keyCommRadioM4 };
    table[SimActionOfst::COMM_RADIO_M5] = { &SCStrike::keyCommRadioM5 };
    table[SimActionOfst::VIEW_TARGET] = { &SCStrike::keyViewTarget };
    table[SimActionOfst::VIEW_BEHIND] = { &SCStrike::keyViewBehind };
    table[SimActionOfst::VIEW_COCKPIT] = { &SCStrike::keyViewExternal };
    table[SimActionOfst::VIEW_WEAPONS] = { &SCStrike::keyViewWeapons };
    table[SimActionOfst::MDFS_TARGET_CAMERA] = { &SCStrike::keyMfdTargetCamera };
    table[SimActionOfst::SPEC_KEY_1] = { &SCStrike::keySpecKey1 };
    table[SimActionOfst::PAUSE] = { &SCStrike::keyPause };
    table[SimActionOfst::EYES_ON_TARGET] = { &SCStrike::keyEyesOnTarget };
    table[SimActionOfst::END_MISSION] = { &SCStrike::keyEndMission, false, true };
    table[SimActionOfst::COMM_RADIO_M6] = { &SCStrike::keyCommRadioM6 };
    table[SimActionOfst::COMM_RADIO_M7] = { &SCStrike::keyCommRadioM7 };
    table[SimActionOfst::COMM_RADIO_M8] = { &SCStrike::keyCommRadioM8 };
    table[SimActionOfst::RADAR_MODE_TOGGLE] = { &SCStrike::keyRadarModeToggle };
    table[SimActionOfst::WEAPON_MODE_TOGGLE] = { &SCStrike::keyWeaponModeToggle };
    table[SimActionOfst::INFINIT_AMMO_TOGGLE] = { &SCStrike::keyInfiniteAmmoToggle };
    table[SimActionOfst::SINGLE_TARGET_MODE] = { &SCStrike::keySingleTargetMode };
    table[SimActionOfst::RUDDER_LEFT] = { &SCStrike::keyRudderLeft, true };
    table[SimActionOfst::RUDDER_RIGHT] = { &SCStrike::keyRudderRight, true };
    table[SimActionOfst::EJECT] = { &SCStrike::keyEject };
    return table;
}

const std::map<int, SCStrike::KeyCommand> &SCStrike::keyCommandTable() {
    static const std::map<int, KeyCommand> table = SCStrike::buildKeyCommandTable();
    return table;
}

void SCStrike::checkKeyboard(void) {
    int msx = 0;
    int msy = 0;
    
    float dx = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::MOUSE_X));
    float dy = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::MOUSE_Y));

    msy = dy - (Screen->logical_height / 2);
    msx = dx - (Screen->logical_width / 2);

    if (this->flight_options != nullptr && this->flight_options->is_open) {
        return;
    }

    if (m_keyboard->isActionJustPressed(CreateAction(InputAction::SIM_START, SimActionOfst::FLIGHT_OPTIONS))) {
        this->openFlightOptions();
        return;
    }
    if (this->camera_mode == View::AUTO_PILOT) {
        return;
    }
    if (!this->autopilot) {
        if (this->mouse_control) {
            this->player_plane->control_stick_x = msx;
            this->player_plane->control_stick_y = msy;
        } else {
            this->player_plane->control_stick_x = 0;
            this->player_plane->control_stick_y = 0;
        }
    }
    if (this->camera_mode == View::REAL) {
        this->pilote_lookat.x = ((Screen->width / 360) * msx) / 6;
        this->pilote_lookat.y = ((Screen->height / 360) * msy) / 6;
    }

    bool disabled = this->isPlayerKilled() || this->player_plane->ejected;
    if (!disabled) {
        this->cockpit->is_shooting = false;
    }
    this->rudder_pressed = false;
    for (const auto &entry : this->keyCommandTable()) {
        const KeyCommand &command = entry.second;
        if (disabled && !command.when_disabled) {
            continue;
        }
        InputAction action = CreateAction(InputAction::SIM_START, entry.first);
        bool active = command.held ? m_keyboard->isActionPressed(action) : m_keyboard->isActionJustPressed(action);
        if (active) {
            (this->*(command.handler))();
        }
    }
    this->updateCameraDistance();
    if (disabled) {
        return;
    }
    if (!this->rudder_pressed) {
        this->player_plane->rudder = 0;
    } else {
        this->player_plane->rudder = (std::clamp)(this->player_plane->rudder, -10.0f, 10.0f);
    }

    float roll = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::AXIS_ROLL));
    float pitch = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::AXIS_PITCH));
    float yaw = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::AXIS_RUDDER));
    float gas = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::AXIS_THROTTLE));
    float rx = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::AXIS_LOOK_X));
    float ry = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::AXIS_LOOK_Y));

    if (fabs(roll) > 0.02f || fabs(pitch) > 0.02f) {
        this->player_plane->SetNormalizedStick(true, roll, pitch);
        this->axis_stick = true;
        this->mouse_control = false;
    } else if (this->axis_stick) {
        this->player_plane->SetNormalizedStick(false, 0.0f, 0.0f);
        this->player_plane->control_stick_x = 0;
        this->player_plane->control_stick_y = 0;
        this->axis_stick = false;
    }
    if (fabs(yaw) > 0.02f) {
        this->player_plane->rudder = yaw * 10.0f;
        this->rudder_pressed = true;
    }
    if (fabs(gas - this->throttle_axis) > 0.02f) {
        if (this->throttle_axis > -1.5f) {
            this->player_plane->SetThrottle(static_cast<int>(std::lround((1.0f - gas) * 50.0f)));
        }
        this->throttle_axis = gas;
    }
    if (this->isExternalView()) {
        this->updateExternalOrbit(rx, ry);
        rx = 0.0f;
        ry = 0.0f;
    }
    if (fabs(rx) > 0.1f) {
        this->pilote_lookat.x = static_cast<int>((rx * Screen->width) / 6);
        this->camera_mode = View::CONTROLLER_LOOK;
    }
    if (fabs(ry) > 0.1f) {
        this->pilote_lookat.y = static_cast<int>((ry * Screen->height) / 6);
        this->camera_mode = View::CONTROLLER_LOOK;
    }
    if (fabs(rx) < 0.1f && fabs(ry) < 0.1f && this->camera_mode == View::CONTROLLER_LOOK) {
        this->camera_mode = View::FRONT;
        this->pilote_lookat.x = 0;
        this->pilote_lookat.y = 0;
    }
    this->cockpit->mouse_control = this->mouse_control;
}

void SCStrike::keyEndMission() {
    this->openFlightOptions();
    this->flight_options->openExitGame(SCFlightOptions::EXIT_MODE_ESCAPE);
}

void SCStrike::updateEndPanel(SCFlightOptions::ExitMode mode) {
    if (this->end_panel_time < 0.0f) {
        return;
    }
    if (this->flight_options != nullptr && this->flight_options->is_open) {
        return;
    }
    this->end_panel_time += GameTimer::getInstance().getDeltaTime();
    if (this->end_panel_time < 4.0f) {
        return;
    }
    this->end_panel_time = -1.0f;
    printf("MISSION: fin de la sequence, ecran EXIT GAME (mode %d)\n", (int)mode);
    this->openFlightOptions();
    this->flight_options->openExitGame(mode);
}

void SCStrike::endMission() {
    if (this->current_mission->exit_code == 0) {
        this->current_mission->setExitCode(this->isPlayerKilled() && !this->player_plane->ejected ? 2 : 1, "touche fin de mission");
    }
    this->stopAllSounds("fin de mission demandee");
}

void SCStrike::restartMission() {
    std::string mission_name = this->miss_file_name;
    printf("MISSION: redemarrage de %s\n", mission_name.c_str());
    this->stopAllSounds("redemarrage de la mission");
    this->autopilot_timeout = 0.0f;
    this->end_panel_time = -1.0f;
    this->pause_simu = false;
    this->autopilot = false;
    this->mouse_control = false;
    Game->direct_mouse_control = true;
    this->zoom_cockpit = false;
    this->pilote_lookat.x = 0;
    this->pilote_lookat.y = 0;
    this->external_linger = 0.0f;
    this->crash_cam_distance = 20.0f;
    this->crash_cam_travel = 0.1f;
    this->eject_cam_y_offset = 15.0f;
    this->eject_cam_z_offset = -20.0f;
    Mixer.stopMusic();
    this->setMission(mission_name.c_str());
    this->current_mission->startMusic();
    printf("MISSION: %s redemarree, pause %d, cap %.1f, musique %d\n", mission_name.c_str(), this->pause_simu ? 1 : 0, this->player_plane->yaw / 10.0f, (int)this->current_mission->mission->mission_data.tune);
}

void SCStrike::keyRudderLeft() {
    this->player_plane->rudder -= 0.1f;
    this->rudder_pressed = true;
}

void SCStrike::keyRudderRight() {
    this->player_plane->rudder += 0.1f;
    this->rudder_pressed = true;
}

void SCStrike::keyThrottleUp() {
    if (this->player_plane->GetThrottle() == 0) {
        this->player_plane->SetThrottle(21);
    }
    if (this->player_plane->GetThrottle() < 100) {
        this->player_plane->SetThrottle(this->player_plane->GetThrottle() + 1);
    }
}

void SCStrike::keyThrottleDown() {
    if (this->player_plane->GetThrottle() > -30) {
        this->player_plane->SetThrottle(this->player_plane->GetThrottle() - 1);
    }
}

void SCStrike::keyFirePrimary() {
    this->firePrimary();
}

void SCStrike::keyToggleMouse() {
    this->mouse_control = !this->mouse_control;
}

void SCStrike::keyAutopilot() {
    this->autopilotCompute();
}

void SCStrike::keyLandingGear() {
    this->player_plane->SetWheel();
    this->current_mission->playEffect(this->player_plane->GetWheel() ? SoundEffectIds::GEARS_UP : SoundEffectIds::GEARS_DOWN, this->player_plane->position);
}

void SCStrike::keyToggleBrakes() {
    this->player_plane->SetSpoilers();
}

void SCStrike::keyToggleFlaps() {
    this->player_plane->SetFlaps();
}

void SCStrike::keyTargetNearest() {
    this->findTarget();
}

void SCStrike::keyMfdRadar() {
    this->cockpit->show_radars = !this->cockpit->show_radars;
}

void SCStrike::keyMfdDamage() {
    this->cockpit->show_damage = !this->cockpit->show_damage;
}

void SCStrike::keyMfdWeapons() {
    this->selectNextWeapon();
}

void SCStrike::keyShowNavMap() {
    SCNavMap *nav_screen = SCNavMap::create();
    nav_screen->init();
    nav_screen->SetName((char *)this->current_mission->world->tera.c_str());
    nav_screen->mission = this->current_mission;
    nav_screen->missionObj = this->current_mission->mission = this->current_mission->mission;
    nav_screen->current_nav_point = &this->nav_point_id;
    Game->addActivity(nav_screen);
}

void SCStrike::keyChaff() {
    this->player_plane->DeployCountermeasure(true);
}

void SCStrike::keyFlare() {
    this->player_plane->DeployCountermeasure(false);
}

void SCStrike::keyRadarZoomIn() {
    if (this->isChaseView() || this->isExternalView()) {
        return;
    }
    if (this->cockpit->radar_mode == RadarMode::ASST) {
        printf("RADAR: zoom ignore en mode STT\n");
        return;
    }
    this->cockpit->radar_zoom -= 1;
    if (this->cockpit->radar_zoom < 1) {
        this->cockpit->radar_zoom = 1;
    }
}

void SCStrike::keyRadarZoomOut() {
    if (this->isChaseView() || this->isExternalView()) {
        return;
    }
    if (this->cockpit->radar_mode == RadarMode::ASST) {
        printf("RADAR: zoom ignore en mode STT\n");
        return;
    }
    this->cockpit->radar_zoom += 1;
    if (this->cockpit->radar_zoom > 4) {
        this->cockpit->radar_zoom = 4;
    }
}

void SCStrike::keyCommRadio() {
    this->cockpit->show_comm = !this->cockpit->show_comm;
    this->mfd_timeout = 400;
}

void SCStrike::keyEject() {
    this->cockpit->frame = 0;
    this->camera_mode = View::EJECT_VIEW_P1;
    this->eject_cam_y_offset = 15.0f;
    this->eject_cam_z_offset = -20.0f;
    this->player_plane->ejected = true;
}

bool SCStrike::isChaseView() const {
    SCCameraDirector *director = this->current_mission->camera_director;
    return this->camera_mode == View::CAM_DIRECTOR && director->hasStrikeCameras() && director->activeCameraType() == RSCameraType::RSCAM_CHAS;
}

bool SCStrike::isExternalView() const {
    SCCameraDirector *director = this->current_mission->camera_director;
    return this->camera_mode == View::CAM_DIRECTOR && director->hasStrikeCameras() && director->activeCameraType() == RSCameraType::RSCAM_ROTA;
}

bool SCStrike::isPadlockView() const {
    SCCameraDirector *director = this->current_mission->camera_director;
    return this->camera_mode == View::CAM_DIRECTOR && director->hasStrikeCameras() && director->activeCameraType() == RSCameraType::RSCAM_TARG;
}

bool SCStrike::isOutsideCockpit() const {
    switch (this->camera_mode) {
    case View::CAM_DIRECTOR:
    case View::MISSILE_CAM:
    case View::TARGET:
    case View::OBJECT:
    case View::AUTO_PILOT:
    case View::FOLLOW:
    case View::CRASH_VIEW_P3:
    case View::EJECT_VIEW_P2:
    case View::EJECT_VIEW_P3:
        return true;
    default:
        return false;
    }
}

bool SCStrike::isActorGone(SCMissionActors *actor) const {
    if (actor == this->current_mission->player) {
        return false;
    }
    return !actor->is_active || (actor->plane == nullptr && actor->is_destroyed);
}

void SCStrike::updateExternalOrbit(float stick_x, float stick_y) {
    const float degrees_per_second = 90.0f;
    const float degrees_per_screen = 360.0f;
    float heading = 0.0f;
    float pitch = 0.0f;
    if (m_keyboard->isActionPressed(InputAction::MOUSE_RIGHT)) {
        int dx = 0;
        int dy = 0;
        EventManager::getInstance().getMouseMotion(dx, dy);
        heading -= (float)dx * degrees_per_screen / (float)Screen->logical_width;
        pitch += (float)dy * degrees_per_screen / (float)Screen->logical_width;
        if (this->mouse_control) {
            this->player_plane->control_stick_x = 0;
            this->player_plane->control_stick_y = 0;
        }
    }
    float step = degrees_per_second * GameTimer::getInstance().getDeltaTime();
    if (fabs(stick_x) > 0.1f) {
        heading -= stick_x * step;
    }
    if (fabs(stick_y) > 0.1f) {
        pitch += stick_y * step;
    }
    this->current_mission->camera_director->turn(heading, pitch);
}

void SCStrike::viewNextActor(bool on_ground) {
    const uint8_t air_target = 1;
    const uint8_t ground_target = 2;
    const float max_distance = 40000.0f;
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
        if (delta.Length() < max_distance) {
            director->follow(actor);
            return;
        }
    }
    printf("CAMERA: aucun autre objet %s a moins de 40 km\n", on_ground ? "au sol" : "en vol");
}

void SCStrike::checkExternalView() {
    if (!this->isExternalView() || !this->isActorGone(this->current_mission->camera_director->activeSubject())) {
        return;
    }
    this->external_linger -= GameTimer::getInstance().getDeltaTime();
    if (this->external_linger > 0.0f) {
        return;
    }
    printf("CAMERA: l'objet suivi a disparu, retour au cockpit\n");
    this->camera_mode = View::FRONT;
    this->cockpit->is_3d_cockpit = false;
    this->pilote_lookat.x = 0;
}

void SCStrike::checkAutoSwitching() {
    SCMission *mission = this->current_mission;
    bool hit = mission->player_hit;
    mission->player_hit = false;
    bool outside = this->camera_mode == View::CAM_DIRECTOR || this->camera_mode == View::MISSILE_CAM;
    if (!this->auto_switching || !outside || !mission->camera_director->hasStrikeCameras()) {
        return;
    }
    if (this->isPlayerKilled() || this->player_plane->ejected) {
        return;
    }
    const char *reason = nullptr;
    if (hit) {
        reason = "avion touche";
    } else if (this->cockpit->isPullUpWarning()) {
        reason = "alerte PULL UP";
    } else if (mission->player_tail_threat != nullptr && mission->player_tail_threat->target == mission->player) {
        reason = "ennemi derriere l'avion";
    }
    if (reason == nullptr) {
        return;
    }
    printf("CAMERA: retour automatique au cockpit, %s\n", reason);
    this->camera_mode = View::FRONT;
    this->cockpit->is_3d_cockpit = false;
    this->pilote_lookat.x = 0;
}

bool SCStrike::isActionView() const {
    SCCameraDirector *director = this->current_mission->camera_director;
    RSCameraType type = director->activeCameraType();
    return this->camera_mode == View::CAM_DIRECTOR && (type == RSCameraType::RSCAM_VICT || type == RSCameraType::RSCAM_WEAP);
}

void SCStrike::rememberView() {
    this->view_before_action = this->camera_mode;
    this->camera_before_action = this->current_mission->camera_director->activeCameraType();
}

void SCStrike::restoreView() {
    printf("CAMERA: retour a la vue precedente\n");
    if (this->view_before_action != View::CAM_DIRECTOR) {
        this->camera_mode = this->view_before_action;
        return;
    }
    this->camera_mode = View::FRONT;
    switch (this->camera_before_action) {
    case RSCameraType::RSCAM_CHAS:
        this->startChaseView();
        break;
    case RSCameraType::RSCAM_ROTA:
        this->startExternalView();
        break;
    case RSCameraType::RSCAM_TARG:
        this->viewPadlock();
        break;
    default:
        break;
    }
}

void SCStrike::updateActionCameras() {
    SCCameraDirector *director = this->current_mission->camera_director;
    SCSimulatedObject *weapon = this->current_mission->launched_weapon;
    SCMissionActors *victim = this->current_mission->player_victim;
    this->current_mission->launched_weapon = nullptr;
    this->current_mission->player_victim = nullptr;
    if (this->isActionView() && director->isActiveFinished()) {
        this->restoreView();
    }
    bool player_out = this->isPlayerKilled() || this->player_plane->ejected;
    if (player_out || this->isActionView() || !director->hasStrikeCameras()) {
        return;
    }
    RSCameraType type = director->activeCameraType();
    bool from_outside = this->camera_mode == View::CAM_DIRECTOR && (type == RSCameraType::RSCAM_CHAS || type == RSCameraType::RSCAM_ROTA);
    if (this->victim_view && victim != nullptr) {
        this->rememberView();
        if (director->startVictimCamera(victim, this->current_mission->player_victim_direction)) {
            this->camera_mode = View::CAM_DIRECTOR;
            this->cockpit->showStatus("Victim Camera");
        }
    } else if (this->weapon_camera && weapon != nullptr && weapon->alive) {
        this->rememberView();
        if (director->startWeaponCamera(weapon, from_outside)) {
            this->camera_mode = View::CAM_DIRECTOR;
            this->cockpit->showStatus("Weapon Camera");
        }
    }
}

void SCStrike::updateTimeScale() {
    const float slow_motion = 0.5f;
    bool slow = this->isActionView() && this->current_mission->camera_director->isActiveSlowMotion();
    this->setTimeScale(slow ? slow_motion : 1.0f);
}

void SCStrike::setTimeScale(float scale) {
    GameTimer &timer = GameTimer::getInstance();
    float ratio = scale / timer.getTimeScale();
    if (ratio == 1.0f) {
        return;
    }
    for (auto actor : this->current_mission->actors) {
        if (actor->plane != nullptr) {
            for (auto weapon : actor->plane->weaps_object) {
                weapon->timeScaleChanged(ratio);
            }
        }
        for (auto weapon : actor->weapons_shooted) {
            weapon->timeScaleChanged(ratio);
        }
    }
    timer.setTimeScale(scale);
    printf("CAMERA: vitesse du temps x %.1f\n", scale);
}

void SCStrike::keyViewExternal() {
    int modifiers = EventManager::getInstance().getKeyModifiers();
    if (!this->current_mission->camera_director->hasStrikeCameras() || (modifiers & KEY_MOD_SHIFT) != 0) {
        this->keyViewCockpit();
        return;
    }
    if (this->isExternalView()) {
        this->viewNextActor((modifiers & KEY_MOD_CTRL) != 0);
        return;
    }
    this->startExternalView();
    this->cockpit->showStatus("External View");
}

void SCStrike::startExternalView() {
    const float linger_seconds = 2.0f;
    this->external_linger = linger_seconds;
    this->camera_mode = View::CAM_DIRECTOR;
    CameraViewRequest request;
    request.camera_type = RSCameraType::RSCAM_ROTA;
    request.subject = this->current_mission->player;
    request.restart = true;
    MessageBus::getInstance().publish(std::make_unique<CameraViewRequest>(request));
}

void SCStrike::updateCameraDistance() {
    if (!this->isChaseView() && !this->isExternalView()) {
        return;
    }
    const float meters_per_second = 25.0f;
    float step = meters_per_second * GameTimer::getInstance().getDeltaTime();
    if (m_keyboard->isActionPressed(CreateAction(InputAction::SIM_START, SimActionOfst::RADAR_ZOOM_OUT))) {
        this->current_mission->camera_director->changeDistance(step);
    } else if (m_keyboard->isActionPressed(CreateAction(InputAction::SIM_START, SimActionOfst::RADAR_ZOOM_IN))) {
        this->current_mission->camera_director->changeDistance(-step);
    }
}

void SCStrike::viewPadlock() {
    SCCameraDirector *director = this->current_mission->camera_director;
    CameraViewRequest request;
    request.camera_type = RSCameraType::RSCAM_TARG;
    request.restart = true;
    if (this->camera_mode == View::CAM_DIRECTOR && director->activeCameraType() == RSCameraType::RSCAM_TARG) {
        request.subject = director->activeTarget();
        request.target = director->activeSubject();
    } else {
        request.subject = this->current_mission->player;
        request.target = this->current_mission->player->target;
    }
    if (request.target == nullptr) {
        printf("CAMERA: pas de cible, vue cible refusee\n");
        return;
    }
    this->camera_mode = View::CAM_DIRECTOR;
    MessageBus::getInstance().publish(std::make_unique<CameraViewRequest>(request));
}

void SCStrike::checkPadlockView() {
    SCCameraDirector *director = this->current_mission->camera_director;
    if (!director->hasStrikeCameras() || this->camera_mode != View::CAM_DIRECTOR || director->activeCameraType() != RSCameraType::RSCAM_TARG) {
        return;
    }
    SCMissionActors *player = this->current_mission->player;
    SCMissionActors *other = director->activeSubject() == player ? director->activeTarget() : director->activeSubject();
    if (this->isActorGone(other)) {
        printf("CAMERA: %s a disparu, retour au cockpit\n", other->actor_name.c_str());
        this->camera_mode = View::FRONT;
        this->cockpit->is_3d_cockpit = false;
        this->pilote_lookat.x = 0;
    }
}

void SCStrike::keyViewTarget() {
    if (this->current_mission->camera_director->hasStrikeCameras()) {
        bool changed = !this->isPadlockView() && this->current_mission->player->target != nullptr;
        this->viewPadlock();
        if (changed) {
            this->cockpit->showStatus("Target View");
        }
        return;
    }
    CameraViewRequest target_req;
    this->camera_mode = View::CAM_DIRECTOR;
    target_req.camera_type = RSCameraType::RSCAM_TARG;

    SCMissionActors *player = this->current_mission->player;
    SCMissionActors *enemy  = player->target;
    bool already_on_target = this->current_mission->camera_director->activeCameraType() == RSCameraType::RSCAM_TARG;
    bool player_is_subject = this->current_mission->camera_director->activeSubject() == player;

    if (already_on_target && player_is_subject) {
        target_req.subject = enemy;
        target_req.target  = player;
    } else {
        target_req.subject = player;
        target_req.target  = enemy;
    }
    MessageBus::getInstance().publish(std::make_unique<CameraViewRequest>(target_req));
}

void SCStrike::keyViewBehind() {
    bool changed = this->current_mission->camera_director->hasStrikeCameras() && !this->isChaseView();
    this->startChaseView();
    if (changed) {
        this->cockpit->showStatus("Chase Plane");
    }
}

void SCStrike::startChaseView() {
    CameraViewRequest chase;
    chase.restart = this->current_mission->camera_director->hasStrikeCameras() && !this->isChaseView();
    this->camera_mode = View::CAM_DIRECTOR;
    chase.camera_type = RSCameraType::RSCAM_CHAS;   // = 3, défini dans RSWorld.h
    chase.subject = this->current_mission->player;
    MessageBus::getInstance().publish(std::make_unique<CameraViewRequest>(chase));
}

void SCStrike::keyViewCockpit() {
    this->mouse_control = false;
    this->zoom_cockpit = false;
    this->camera_mode = View::REAL;
    this->cockpit->is_3d_cockpit = true;
}

void SCStrike::keyRadarModeToggle() {
    if (this->cockpit->radar_mode == RadarMode::AARD) {
        this->cockpit->radar_mode = RadarMode::AGRD;
    } else if (this->cockpit->radar_mode == RadarMode::AGRD) {
        this->cockpit->radar_mode = RadarMode::AARD;
    }
}

void SCStrike::keyViewWeapons() {
    bool shift = (EventManager::getInstance().getKeyModifiers() & KEY_MOD_SHIFT) != 0;
    if (this->current_mission->camera_director->hasStrikeCameras() && !shift) {
        this->cockpit->show_cam = !this->cockpit->show_cam;
        printf("COCKPIT: camera de cible du MFD %d\n", this->cockpit->show_cam ? 1 : 0);
        return;
    }
    if (this->camera_mode != View::MISSILE_CAM) {
        this->camera_mode = View::MISSILE_CAM;
    } else {
        this->camera_mode = View::REAL;
    }
}

void SCStrike::keyLookForward() {
    this->camera_mode = View::FRONT;
    this->cockpit->is_3d_cockpit = false;
    zoom_cockpit = !zoom_cockpit;
    this->pilote_lookat.x = 0;
}

void SCStrike::keyLookLeft() {
    this->camera_mode = View::LEFT;
    this->pilote_lookat.x = 270;
}

void SCStrike::keyLookRight() {
    this->camera_mode = View::RIGHT;
    this->pilote_lookat.x = 90;
}

void SCStrike::keyLookBehind() {
    this->camera_mode = View::REAR;
    this->pilote_lookat.x = 180;
}

bool SCStrike::toggleCameraOption(const char *key, bool enabled, const char *name) {
    const char *config_file = "./assets/config.ini";
    Config &config = Config::getInstance();
    bool active = !enabled;
    config.setBool("Cameras", key, active);
    config.save(config_file);
    this->cockpit->showStatus(std::string(name) + (active ? " ON" : " OFF"));
    return active;
}

void SCStrike::keyMfdTargetCamera() {
    if (this->current_mission->camera_director->hasStrikeCameras()) {
        this->victim_view = this->toggleCameraOption("victim_view", this->victim_view, "Victim View");
        return;
    }
    this->cockpit->show_cam = !this->cockpit->show_cam;
}

void SCStrike::keyWeaponModeToggle() {
    this->air_weapons_mode = !this->air_weapons_mode;
}

void SCStrike::keyInfiniteAmmoToggle() {
    this->player_plane->infinite_ammo = !this->player_plane->infinite_ammo;
    Config::getInstance().setBool("Gameplay", "unlimited_ammo", this->player_plane->infinite_ammo);
}

void SCStrike::keySingleTargetMode() {
    if (this->cockpit->radar_mode != RadarMode::ASST && this->target != nullptr) {
        this->cockpit->radar_mode = RadarMode::ASST;
    } else {
        this->cockpit->radar_mode = RadarMode::AARD;
    }
}

void SCStrike::setThrottlePreset(int throttle) {
    this->player_plane->SetThrottle(throttle);
}

void SCStrike::keyThrottle10() {
    if (!this->cockpit->show_comm) {
        this->setThrottlePreset(10);
    }
}

void SCStrike::keyThrottle20() {
    if (!this->cockpit->show_comm) {
        this->setThrottlePreset(20);
    }
}

void SCStrike::keyThrottle30() {
    if (!this->cockpit->show_comm) {
        this->setThrottlePreset(30);
    }
}

void SCStrike::keyThrottle40() {
    if (!this->cockpit->show_comm) {
        this->setThrottlePreset(40);
    }
}

void SCStrike::keyThrottle50() {
    if (!this->cockpit->show_comm) {
        this->setThrottlePreset(50);
    }
}

void SCStrike::keyThrottle60() {
    this->setThrottlePreset(60);
}

void SCStrike::keyThrottle70() {
    this->setThrottlePreset(70);
}

void SCStrike::keyThrottle80() {
    this->setThrottlePreset(80);
}

void SCStrike::keyThrottle90() {
    this->setThrottlePreset(90);
}

void SCStrike::keyThrottle100() {
    this->setThrottlePreset(100);
}

void SCStrike::sendCommRadioMessage(int message) {
    if (!this->cockpit->show_comm) {
        return;
    }
    if (this->cockpit->comm_target == 0) {
        this->cockpit->SetCommActorTarget(message);
        return;
    }
    if (this->cockpit->comm_actor != nullptr) {
        this->cockpit->comm_actor->respondToRadioMessage(this->cockpit->CommMessageId(message), this->current_mission, this->current_mission->player);
        this->cockpit->show_comm = false;
    }
    this->cockpit->comm_target = 0;
    this->mfd_timeout = 400;
}

void SCStrike::keyCommRadioM1() {
    this->sendCommRadioMessage(1);
}

void SCStrike::keyCommRadioM2() {
    this->sendCommRadioMessage(2);
}

void SCStrike::keyCommRadioM3() {
    this->sendCommRadioMessage(3);
}

void SCStrike::keyCommRadioM4() {
    this->sendCommRadioMessage(4);
}

void SCStrike::keyCommRadioM5() {
    this->sendCommRadioMessage(5);
}

void SCStrike::keyCommRadioM6() {
    this->sendCommRadioMessage(6);
}

void SCStrike::keyCommRadioM7() {
    this->sendCommRadioMessage(7);
}

void SCStrike::keyCommRadioM8() {
    this->sendCommRadioMessage(8);
}

void SCStrike::keyPause() {
    this->pause_simu = !this->pause_simu;
}

void SCStrike::keyPitchUp() {
    this->player_plane->control_stick_y = -this->max_stick_y;
    this->mouse_control = false;
}

void SCStrike::keyPitchDown() {
    this->player_plane->control_stick_y = this->max_stick_y;
    this->mouse_control = false;
}

void SCStrike::keyRollLeft() {
    this->player_plane->control_stick_x = -this->max_stick_x;
    this->mouse_control = false;
}

void SCStrike::keyRollRight() {
    this->player_plane->control_stick_x = this->max_stick_x;
    this->mouse_control = false;
}

void SCStrike::keyEyesOnTarget() {
    if (this->camera_mode != View::EYE_ON_TARGET) {
        this->camera_mode = View::EYE_ON_TARGET;
        this->cockpit->is_3d_cockpit = true;
    } else {
        this->camera_mode = View::FRONT;
        this->cockpit->is_3d_cockpit = false;
    }
}

void SCStrike::keySpecKey1() {
    bool shift = (EventManager::getInstance().getKeyModifiers() & KEY_MOD_SHIFT) != 0;
    if (this->current_mission->camera_director->hasStrikeCameras() && !shift) {
        this->weapon_camera = this->toggleCameraOption("weapon_camera", this->weapon_camera, "Weapon Camera");
        return;
    }
    this->current_mission->gameflow_registers[0] = 1;
    this->current_mission->gameflow_registers[1] = 2;
    this->current_mission->setExitCode(1, "touche de mise au point SPEC_KEY_1");
}

void SCStrike::keySpecKey2() {
    this->current_mission->gameflow_registers[0] = 0;
    this->current_mission->setExitCode(1, "touche de mise au point SPEC_KEY_2");
}
bool SCStrike::isPlayerKilled() {
    if (this->player_plane->crached) {
        return true;
    }
    return this->isPlayerPlaneLost() && this->player_plane->isPilotKilled();
}

bool SCStrike::isPlayerPlaneLost() {
    bool plane_can_be_lost = this->current_mission->usesComponentDamage() || this->current_mission->usesZoneDamage(this->current_mission->player);
    return plane_can_be_lost && !this->current_mission->player->object->alive;
}

void SCStrike::checkPlayerKilled() {
    if (this->player_wrecked || !this->isPlayerPlaneLost()) {
        return;
    }
    this->player_wrecked = true;
    printf("JOUEUR: avion perdu a %.0f m, ecrase au sol %d, pilote tue %d, ejecte %d\n", this->player_plane->y, this->player_plane->crached, this->player_plane->isPilotKilled(), this->player_plane->ejected);
    if (this->player_plane->crached) {
        return;
    }
    PlaneWreckEvent wreck;
    wreck.plane = this->player_plane;
    MessageBus::getInstance().publish(std::make_unique<PlaneWreckEvent>(wreck));
}

void SCStrike::refreshFlightSettings() {
    Config &config = Config::getInstance();
    bool stalls = config.getBool("Gameplay", "stalls", true);
    bool easy_landings = config.getBool("Gameplay", "easy_landings", false);
    this->current_mission->show_weapons = config.getBool("Gameplay", "show_weapons", true);
    this->current_mission->midair_collisions = config.getBool("Gameplay", "midair_collisions", true);
    this->player_plane->infinite_ammo = config.getBool("Gameplay", "unlimited_ammo", false);
    if (this->current_mission->usesComponentDamage()) {
        this->current_mission->difficulty = config.getInt("Gameplay", "difficulty", SCMission::ENEMY_ACE);
        this->current_mission->applyDifficulty();
        if (this->current_mission->applyAudioOptions()) {
            this->stopAllSounds("reglages audio");
        }
    }
    printf("JEU: munitions illimitees %d, intelligence ennemie %d\n", this->player_plane->infinite_ammo, this->current_mission->difficulty);
    SCJetpPlane *jet = dynamic_cast<SCJetpPlane *>(this->player_plane);
    if (jet != nullptr) {
        jet->setFlightOptions(stalls, easy_landings);
    }
    this->victim_view = config.getBool("Cameras", "victim_view", false);
    this->weapon_camera = config.getBool("Cameras", "weapon_camera", false);
    this->auto_switching = config.getBool("Cameras", "auto_switching", true);
    this->terrain_in_gun_camera = config.getBool("Cameras", "terrain_in_gun_camera", true);
    printf("CAMERA: vue de la victime %d, camera d'arme %d, retour automatique %d, terrain de la camera MFD %d\n", this->victim_view, this->weapon_camera, this->auto_switching, this->terrain_in_gun_camera);
    printf("VOL: decrochage %d, atterrissage facile %d, armes visibles %d, collisions %d\n", stalls, easy_landings, this->current_mission->show_weapons, this->current_mission->midair_collisions);
}

void SCStrike::refreshTargetOptions() {
    Config &config = Config::getInstance();
    this->auto_target = config.getBool("Cockpit", "auto_target", false);
    this->target_lock_360 = config.getBool("Cockpit", "target_lock_360", true);
    this->smart_targeting = config.getBool("Cockpit", "smart_targeting", true);
    this->current_mission->easy_gun_hits = config.getBool("Gameplay", "easy_gun_hits", true);
    this->current_mission->gun_round_by_round = config.getBool("Gameplay", "gun_round_by_round", true);
    this->current_mission->tracer_glow = config.getBool("Game", "tracer_glow", true);
    printf("TRACEUR: halo %d\n", this->current_mission->tracer_glow);
    printf("CANON: decompte %s\n", this->current_mission->gun_round_by_round ? "coup par coup (1 munition et 1 x degats par traceur)" : "du jeu (burst munitions et burst x degats par traceur)");
    printf("CIBLE: automatique %d, verrouillage 360 %d, allies ignores %d\n", this->auto_target, this->target_lock_360, this->smart_targeting);
}

bool SCStrike::isGroundTargeting() {
    SCWeaponLoadoutHardPoint *station = nullptr;
    if (!this->player_plane->weaps_load.empty()) {
        station = this->player_plane->weaps_load[this->player_plane->selected_weapon];
    }
    if (station == nullptr) {
        return this->cockpit->radar_mode == RadarMode::AGRD;
    }
    if (station->objct->wdat->weapon_id == weapon_ids::ID_20MM) {
        return this->cockpit->weapon_mode == Hud_weapon_mode::WM_HUD_STRAF;
    }
    return station->objct->wdat->target_domain != 1;
}

bool SCStrike::canLock(SCMissionActors *candidate, float range, float cone) {
    Vector3D delta(candidate->object->position.x - this->player_plane->x, candidate->object->position.y - this->player_plane->y, candidate->object->position.z - this->player_plane->z);
    if (delta.Length() > range) {
        return false;
    }
    return this->target_lock_360 || this->player_plane->forward.AngleBetween(delta) <= cone;
}

std::vector<SCMissionActors *> SCStrike::lockCandidates() {
    RSEntity *plane_entity = this->player_plane->object->entity;
    float range = 30000.0f;
    float cone = 180.0f;
    bool ground = false;
    if (this->hasTargetLock()) {
        range = plane_entity->lock_range;
        cone = plane_entity->lock_cone;
        ground = this->isGroundTargeting();
        if (ground && !this->player_plane->weaps_load.empty() && this->player_plane->weaps_load[this->player_plane->selected_weapon] != nullptr) {
            RSEntity *weapon = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct;
            if (weapon->wdat->weapon_aspec != 0) {
                range = (float)weapon->wdat->target_range;
                cone = (float)weapon->wdat->tracking_cone;
            }
        }
    }
    SCMissionActors *player = this->current_mission->player;
    const std::vector<SCMissionActors *> &actors = this->smart_targeting ? this->current_mission->enemies : this->current_mission->actors;
    std::multimap<float, SCMissionActors *> by_distance;
    for (auto actor : actors) {
        if (actor == player || !actor->is_active || actor->is_destroyed) {
            continue;
        }
        if (this->smart_targeting && actor->team_id == player->team_id) {
            continue;
        }
        if (this->hasTargetLock()) {
            if (actor->object->entity == nullptr) {
                continue;
            }
            bool in_domain = false;
            switch (actor->object->entity->entity_type) {
            case EntityType::jet:
                in_domain = !ground;
                break;
            case EntityType::ground:
            case EntityType::ornt:
            case EntityType::swpn:
            case EntityType::ship:
            case EntityType::carr:
            case EntityType::lson:
                in_domain = ground;
                break;
            default:
                break;
            }
            if (!in_domain) {
                continue;
            }
        }
        if (!this->canLock(actor, range, cone)) {
            continue;
        }
        Vector3D delta(actor->object->position.x - this->player_plane->x, actor->object->position.y - this->player_plane->y, actor->object->position.z - this->player_plane->z);
        by_distance.insert({delta.Length(), actor});
    }
    std::vector<SCMissionActors *> candidates;
    for (auto &entry : by_distance) {
        candidates.push_back(entry.second);
    }
    return candidates;
}

void SCStrike::setTarget(SCMissionActors *actor) {
    this->target = actor;
    this->current_mission->player->target = actor;
    this->cockpit->target = actor != nullptr ? actor->object : nullptr;
    if (actor == nullptr && this->cockpit->radar_mode == RadarMode::ASST) {
        this->cockpit->radar_mode = RadarMode::AARD;
    }
}

void SCStrike::findTarget() {
    std::vector<SCMissionActors *> candidates = this->lockCandidates();
    if (candidates.empty()) {
        if (!this->hasTargetLock()) {
            this->setTarget(nullptr);
        }
        printf("CIBLE: aucune cible a portee\n");
        return;
    }
    size_t next = 0;
    for (size_t i = 0; i < candidates.size(); i++) {
        if (candidates[i] == this->target) {
            next = (i + 1) % candidates.size();
            break;
        }
    }
    this->setTarget(candidates[next]);
    printf("CIBLE: %s, %zu sur %zu\n", this->target->actor_name.c_str(), next + 1, candidates.size());
}

void SCStrike::updateTargetLock() {
    if (!this->hasTargetLock()) {
        return;
    }
    bool ground = this->isGroundTargeting();
    if (this->target_domain_known && ground != this->ground_targeting) {
        if (this->ground_targeting) {
            this->ground_target = this->target;
            this->setTarget(this->air_target);
        } else {
            this->air_target = this->target;
            this->setTarget(this->ground_target);
        }
        printf("CIBLE: passage au %s, cible %s\n", ground ? "sol" : "air", this->target != nullptr ? this->target->actor_name.c_str() : "aucune");
    }
    this->ground_targeting = ground;
    this->target_domain_known = true;
    RSEntity *plane_entity = this->player_plane->object->entity;
    if (this->target != nullptr && !this->target->is_destroyed && !this->canLock(this->target, plane_entity->lock_range, plane_entity->lock_cone)) {
        printf("CIBLE: %s perdue, hors de portee ou de l'angle\n", this->target->actor_name.c_str());
        this->setTarget(nullptr);
    }
    if (!this->auto_target || (this->target != nullptr && !this->target->is_destroyed)) {
        return;
    }
    if (this->player_plane->weaps_load.empty() || this->player_plane->weaps_load[this->player_plane->selected_weapon] == nullptr) {
        return;
    }
    RSEntity *weapon = this->player_plane->weaps_load[this->player_plane->selected_weapon]->objct;
    if (weapon->wdat->weapon_aspec == 0 && weapon->wdat->weapon_id != weapon_ids::ID_20MM) {
        return;
    }
    std::vector<SCMissionActors *> candidates = this->lockCandidates();
    if (!candidates.empty()) {
        this->setTarget(candidates[0]);
        printf("CIBLE: %s choisie automatiquement\n", this->target->actor_name.c_str());
    }
}

void SCStrike::start(void) {
    IActivity::start();
    if (this->current_mission != nullptr) {
        this->current_mission->startMusic();
    }
}

void SCStrike::init(void) {
    this->mouse_control = false;
    Game->direct_mouse_control = true;
    this->pilote_lookat = {0, 0};
    this->registerSimulatorInputs();
    Config &cfg = Config::getInstance();
    this->world_lod = cfg.getInt("Game", "world_detail", 0);
    GameState.f16_replacements=0;
}

RSEntity * SCStrike::loadWeapon(std::string name) {
    std::string tmpname = Assets.object_root_path + name + ".IFF";
    RSEntity *objct = new RSEntity();
    TreEntry *entry = Assets.GetEntryByName(tmpname);
    if (entry != nullptr) {
        objct->InitFromRAM(entry->data, entry->size, tmpname);
        return objct;
    }
    delete objct;
    return nullptr;
}

SCFlightOptions *SCStrike::createFlightOptions() {
    return new SCFlightOptions();
}
SCCockpit *SCStrike::createCockpit() {
    return new SCCockpit();
}
SCVirtualCockpit *SCStrike::createVirtualCockpit(SCCockpit *cockpit) {
    return new SCJetVirtualCockpit(
        cockpit, cockpit->is_f16_cockpit ? SCJetVirtualCockpit::f16Layout() : SCJetVirtualCockpit::f22Layout());
}
void SCStrike::initCockpit() {
    delete this->virtual_cockpit;
    this->virtual_cockpit = nullptr;
    delete this->cockpit;
    this->cockpit = this->createCockpit();
    this->cockpit->player_plane = this->player_plane;
    this->cockpit->init();
    this->cockpit->refreshOptions();
    this->refreshTargetOptions();
    this->refreshFlightSettings();
    this->cockpit->current_mission = this->current_mission;
    this->cockpit->nav_point_id = &this->nav_point_id;
    this->virtual_cockpit = this->createVirtualCockpit(this->cockpit);
}
SCMission *SCStrike::createMission(char const *missionName) {
    return new SCMission(missionName, &object_cache);
}
void SCStrike::placePlayer() {
    float ground = this->area->getY(new_position.x, new_position.z);
    if (fabs(ground - new_position.y) > 10.0f) {
        this->player_plane->on_ground = 0;
        this->player_plane->SetThrottle(100);
        this->player_plane->SetWheel();
        this->player_plane->vz = -20;
        // départ en vol : au moins la vitesse minimale de la mission le long du nez, sinon l'avion décroche
        float min_air_speed = this->current_mission->minAirSpeed(this->player_plane);
        float start_speed = this->player_plane->velocity.Length();
        if (start_speed < min_air_speed) {
            float start_yaw = tenthOfDegreeToRad(this->player_plane->yaw);
            this->player_plane->velocity = Vector3D(-sinf(start_yaw) * min_air_speed, 0.0f, -cosf(start_yaw) * min_air_speed);
            printf("STRIKE: depart en vol a %.0f m d'altitude, vitesse %.1f m/s portee a %.1f m/s\n", new_position.y - ground, start_speed, min_air_speed);
        }
        this->player_plane->Simulate();
    }
}
void SCStrike::setMission(char const *missionName) {
    GameTimer::getInstance().setTimeScale(1.0f);
    printf("MISSION: %zu objets ejectes retires avant %s\n", this->simulated_objects.size(), missionName);
    for (auto object : this->simulated_objects) {
        delete object;
    }
    this->simulated_objects.clear();
    this->ejected_object = nullptr;
    if (this->current_mission != nullptr) {
        this->current_mission->cleanup();
        delete this->current_mission;
        this->current_mission = nullptr;
    } 
    Renderer.forgetObjects();
    this->miss_file_name = missionName;
    this->current_mission = this->createMission(missionName);
    
    MISN_PART *playerCoord = this->current_mission->player->object;
    this->area = this->current_mission->area;
    new_position.x = playerCoord->position.x;
    new_position.z = playerCoord->position.z;
    new_position.y = playerCoord->position.y;

    camera = Renderer.getCamera();
    camera->SetPosition(&new_position);
    this->current_target = 0;
    this->target = this->current_mission->enemies[this->current_target];
    this->air_target = nullptr;
    this->ground_target = nullptr;
    this->target_domain_known = false;
    this->player_wrecked = false;
    this->nav_point_id = 0;
    this->player_plane = this->current_mission->player->plane;
    this->player_plane->yaw = (360 - playerCoord->azymuth) * 10.0f;
    this->player_plane->object = playerCoord;
    this->placePlayer();
    if (this->player_loadout && GameState.weapon_load_out.size() > 1) {
        this->player_plane->object->entity->weaps.clear();
        std::unordered_map<weapon_type_shp_id, std::string> weapon_names = {
            {AIM9J, "SWINDERJ"},
            {AIM9M, "SWINDERM"},
            {AIM120, "AMRAAM"},
            {AGM65D, "AGM-65D"},
            {DURANDAL, "DURANDAL"},
            {MK20, "MK20"},
            {MK82, "MK82"},
            {GBU15, "GBU-15G"},
            {LAU3, "POD"}
        };
        RSEntity::WEAPS *weap = new RSEntity::WEAPS();
        weap->name = "20MM";
        weap->nb_weap = 1000;
        weap->objct = loadWeapon(weap->name);
        if (weap->objct != nullptr) {
            this->player_plane->object->entity->children.push_back(weap->objct);
        }
        this->player_plane->object->entity->addWeapon(weap);
        std::unordered_map<weapon_type_shp_id, bool> loaded;
        for (int i=1; i<5; i++) {
            if (loaded.find(weapon_type_shp_id(GameState.weapon_load_out[i])) != loaded.end()) {
                continue;
            }
            RSEntity::WEAPS *weap = new RSEntity::WEAPS();
            weap->name = weapon_names[weapon_type_shp_id(GameState.weapon_load_out[i])];
            weap->nb_weap = GameState.weapon_load_out[GameState.weapon_load_out[i]];
            weap->objct = loadWeapon(weap->name);
            if (weap->objct != nullptr) {
                this->player_plane->object->entity->children.push_back(weap->objct);
            }
            this->player_plane->object->entity->addWeapon(weap);
            loaded[weapon_type_shp_id(GameState.weapon_load_out[i])] = true;
        }
        this->player_plane->object->entity->chaff_count = GameState.chaff_load_out;
        this->player_plane->object->entity->flare_count = GameState.flare_load_out;
        this->player_plane->InitLoadout();
    }
    this->current_mission->takeTeamWeaponsFromStock(this->player_loadout);
    this->player_prof = this->current_mission->player->profile;
    this->initCockpit();

    SCCameraSequence::s_debug = false;
    this->camera_mode = View::CAM_DIRECTOR;
    this->last_director_view = View::CAM_DIRECTOR;
    CameraViewRequest startcam;
    startcam.view = View::CAM_DIRECTOR;
    startcam.sequence_name = "STARTCAM";
    startcam.subject = this->current_mission->player;
    MessageBus::getInstance().publish(std::make_unique<CameraViewRequest>(startcam));
}
void SCStrike::setCameraFront() {
    Vector3D pos = this->cockpit->eyePosition();
    camera->SetPosition(&pos);
    camera->resetRotate();
    camera->rotate(
        -tenthOfDegreeToRad(this->player_plane->elevationf),
        -tenthOfDegreeToRad(this->player_plane->azimuthf),
        -tenthOfDegreeToRad(this->player_plane->twist)
    );
}
void SCStrike::setCameraFollow(SCPlane *plane) {
    const float distanceBehind = -60.0f;
    float r_azim = tenthOfDegreeToRad(plane->azimuthf);
    float r_elev = tenthOfDegreeToRad(plane->elevationf-100.0f);
    float r_twist = tenthOfDegreeToRad(plane->twist);
    Vector3D camPos;
    camPos.x = plane->x - distanceBehind * cos(r_elev) * sin(r_azim);
    camPos.y = plane->y + distanceBehind * sin(r_elev);
    camPos.z = plane->z - distanceBehind * cos(r_elev) * cos(r_azim);
    camera->SetPosition(&camPos);

    Vector3D camLookAt = {plane->x, plane->y, plane->z};
    float cosT = cos(r_twist), sinT = sin(r_twist);
    float cosE = cos(r_elev), sinE = sin(r_elev);
    float cosA = cos(r_azim), sinA = sin(r_azim);

    Vector3D up;
    up.x = -cosA * sinT + sinA * sinE * cosT;
    up.y = cosE * cosT;
    up.z = sinA * sinT + cosA * sinE * cosT;
    if (follow_dynamic) {
        camera->lookAt(&camLookAt, &up);
    } else {
        camera->lookAt(&camLookAt);
    }
}
void SCStrike::setCameraRLR() {
    Vector3D pos = this->cockpit->eyePosition();
    camera->SetPosition(&pos);
    camera->resetRotate();
    camera->rotate(0.0f, this->pilote_lookat.x * ((float)M_PI / 180.0f), 0.0f);
    camera->rotate(
        -tenthOfDegreeToRad(this->player_plane->elevationf),
        -tenthOfDegreeToRad(this->player_plane->azimuthf),
        -tenthOfDegreeToRad(this->player_plane->twist)
    );
}
void SCStrike::setCameraRLRUpDown() {
    Vector3D pos = this->cockpit->eyePosition();
    camera->SetPosition(&pos);
    camera->resetRotate();
    camera->rotate(-this->pilote_lookat.y * ((float)M_PI / 180.0f), this->pilote_lookat.x * ((float)M_PI / 180.0f), 0.0f);
    camera->rotate(
        -tenthOfDegreeToRad(this->player_plane->elevationf),
        -tenthOfDegreeToRad(this->player_plane->azimuthf),
        -tenthOfDegreeToRad(this->player_plane->twist)
    );
}
void SCStrike::setCameraLookat(Vector3D obj_pos, Vector3D offset) {
    Vector3D pos = {
        this->player_plane->x + offset.x,
        this->player_plane->y + offset.y,
        this->player_plane->z + offset.z
    };
    Vector3D dir = {
        obj_pos.x - pos.x,
        obj_pos.y - pos.y,
        obj_pos.z - pos.z
    };
    Vector3D lookAt;
    Vector3D camPos;

    float len = dir.Length();
    if (len > 20000.0f) {
        Vector3D forward = this->player_plane->forward;
        forward.Normalize();
        lookAt = {
            pos.x + forward.x * 10.0f,
            pos.y + forward.y * 10.0f,
            pos.z + forward.z * 10.0f
        };
        camPos = pos;
    } else {
        dir.Normalize();

        float targetSize = 30.0f; // valeur par défaut
        if (this->target != nullptr && this->target->object != nullptr && this->target->object->entity != nullptr) {
            BoudingBox *bb = this->target->object->entity->GetBoudingBpx();
            if (bb != nullptr) {
                float sizeX = bb->max.x - bb->min.x;
                float sizeY = bb->max.y - bb->min.y;
                float sizeZ = bb->max.z - bb->min.z;
                targetSize = sqrt(sizeX*sizeX + sizeY*sizeY + sizeZ*sizeZ);
            }
        }

        const float TARGET_ANGULAR_SIZE = 15.0f;
        float camDist = targetSize / (2.0f * tan(TARGET_ANGULAR_SIZE * ((float)M_PI / 180.0f) / 2.0f));

        camDist = (std::max)(camDist, 10.0f);
        camDist = (std::min)(camDist, len);

        camPos = {
            obj_pos.x - dir.x * camDist,
            obj_pos.y - dir.y * camDist,
            obj_pos.z - dir.z * camDist
        };
        lookAt = {
            obj_pos.x,
            obj_pos.y + 10.0f,
            obj_pos.z
        };
    }
    Vector3D up;

    float r_twist = tenthOfDegreeToRad(this->player_plane->twist);
    float r_elev  = tenthOfDegreeToRad(this->player_plane->elevationf);
    float r_azim  = tenthOfDegreeToRad(this->player_plane->azimuthf);
    float cosT = cos(r_twist), sinT = sin(r_twist);
    float cosE = cos(r_elev), sinE = sin(r_elev);
    float cosA = cos(r_azim), sinA = sin(r_azim);
    up.x = -cosA * sinT + sinA * sinE * cosT;
    up.y = cosE * cosT;
    up.z = sinA * sinT + cosA * sinE * cosT;
    camera->SetPosition(&camPos);
    camera->lookAt(&lookAt ,&up);
}
void SCStrike::setCameraLookat(Vector3D obj_pos) {
    Vector3D offset = {0, 0, 0};
    this->setCameraLookat(obj_pos, offset);
}

void SCStrike::runFrame(void) {
    Mixer.setVolume(this->engine_channel_volume, 5);
    this->checkKeyboard();
    this->afterInput();
    View director_view = this->current_mission->camera_director->currentView();
    if (director_view != this->last_director_view) {
        this->camera_mode = director_view;
        this->last_director_view = director_view;
    }
    Renderer.setLight(&this->light);
    if (!this->pause_simu && this->camera_mode!=View::AUTO_PILOT) {
        this->mfd_timeout--;
        this->player_plane->Simulate();
        this->current_mission->cockpit_view = this->camera_mode == View::FRONT || this->camera_mode == View::RIGHT || this->camera_mode == View::LEFT || this->camera_mode == View::REAR;
        this->current_mission->update();
        this->simulated_objects.insert(this->simulated_objects.end(), this->current_mission->ejected_pilots.begin(), this->current_mission->ejected_pilots.end());
        this->current_mission->ejected_pilots.clear();
        if (this->current_mission->mission_ended) {
            this->setTimeScale(1.0f);
            GameState.mission_report = this->current_mission->buildReport(this->miss_file_name);
            Renderer.clear();
            Screen->refresh();
            Renderer.clear();
            if (this->virtual_cockpit != nullptr) {
                this->virtual_cockpit->releaseTextures();
            }
            this->stopAllSounds("fin de la simulation");
            Game->stopTopActivity();
            return;
        }
        this->checkPlayerKilled();
        this->updateTargetLock();
        this->checkPadlockView();
        this->checkExternalView();
        this->updateActionCameras();
        this->checkAutoSwitching();
        this->updateTimeScale();
    }
    if (this->camera_mode == View::CAM_DIRECTOR) {
        Renderer.camera.fovy = this->current_mission->camera_director->fov();
        Renderer.camera.update();
    } else if (this->zoom_cockpit) {
        Renderer.camera.fovy = 30.0f;
        Renderer.camera.update();
    } else {
        Renderer.camera.fovy = 45.0f;
        Renderer.camera.update();
    }
    this->player_plane->getPosition(&new_position);
    if (this->player_plane->object != nullptr) {
        this->player_plane->object->position.x = new_position.x;
        this->player_plane->object->position.z = new_position.z;
        this->player_plane->object->position.y = new_position.y;
    }
    this->cockpit->Update();
    if (this->mfd_timeout <= 0) {
        if (this->cockpit->show_comm) {
            this->cockpit->show_comm = false;
        }
        if (this->cockpit->show_weapons) {
            this->cockpit->show_weapons = false;
        }
    }

    Vector3D target_position = {0,0,0};
    if (this->target != nullptr) {
        if (this->target->object != nullptr) {
            target_position = {
                this->target->object->position.x, 
                this->target->object->position.y, 
                this->target->object->position.z
            };
        }
    }
    this->setCameraLookat(target_position);
    Renderer.initRenderToTexture();
    Renderer.verticalOffset = 0.0f;
    Renderer.initRenderCameraView();
    if (this->terrain_in_gun_camera || !this->current_mission->camera_director->hasStrikeCameras()) {
        Renderer.renderWorldToTexture(area);
    }
    
    if (this->target != nullptr) {
        if (this->target->plane != nullptr) {
            this->target->plane->Render();    
        } else {
            Renderer.drawModel(this->target->object->entity, target_position, {0.0f, 0.0f, 0.0f});
        }
    }
    
    Renderer.getRenderToTexture();
    Renderer.verticalOffset = -0.45f;
    Renderer.initRenderCameraView();
    if (this->isPlayerKilled() && !this->player_plane->ejected && this->camera_mode != View::CRASH_VIEW_P2 && this->camera_mode != View::CRASH_VIEW_P3 && this->camera_mode != View::CRASH_VIEW_P1) {
        this->camera_mode = View::CRASH_VIEW_P1;
        this->cockpit->frame = 0;
        this->crash_cam_distance = 20.0f;
        this->crash_cam_travel = 0.1f;
    }
    switch (this->camera_mode) {
    case View::CAM_DIRECTOR: {
        Vector3D scripted_pos = this->current_mission->camera_director->position();
        Vector3D scripted_aim = this->current_mission->camera_director->aimPoint();
        Vector3D scripted_up = this->current_mission->camera_director->up();
        this->camera->SetPosition(&scripted_pos);
        this->camera->lookAt(&scripted_aim, &scripted_up);
    } break;
    case View::AUTO_PILOT: {
        if (this->autopilot_timeout > -AUTOPILOTE_TIMEOUT) {
            this->autopilot_timeout -= (float)AUTOPILOTE_SPEED / TUNED_FRAME_SECONDS * GameTimer::getInstance().getDeltaTime();
            Vector3D pos = {this->new_position.x +5, this->new_position.y + 5, 
                this->new_position.z - (autopilot_timeout)};
            camera->SetPosition(&pos);
            camera->lookAt(&this->new_position);
        } else {
            this->player_plane->ptw.Identity();
            this->player_plane->ptw.translateM(this->player_plane->x, this->player_plane->y, this->player_plane->z);
            this->player_plane->ptw.rotateM(degreeToRad(this->autopilot_target_azimuth), 0, 1, 0);
            this->player_plane->yaw = this->autopilot_target_azimuth * 10.0f;
            this->player_plane->Simulate();
            this->player_plane->alignVelocityToNose();
            this->camera_mode = View::FRONT;
            for (auto team: this->current_mission->friendlies) {
                if (team->is_active && team->object->alive) {
                    if (team->plane != nullptr && team->plane != this->player_plane) {                       
                        Vector3D place(team->plane->x - new_position.x, 0.0f, team->plane->z - new_position.z);
                        place = place.RotateAzimuth(-this->autopilot_target_azimuth);
                        team->plane->x = new_position.x + place.x;
                        team->plane->z = new_position.z + place.z;
                        printf("AUTOPILOTE: %s place a %.0f m du joueur\n", team->actor_name.c_str(), place.Length());
                        team->plane->yaw=this->autopilot_target_azimuth * 10.0f;
                        team->plane->Simulate();
                        team->plane->alignVelocityToNose();
                    }
                }
            }
        }
    } break;
    case View::EJECT_VIEW_P1:
        this->pilote_lookat.y = -45;
        this->pilote_lookat.x = 0;
        this->setCameraRLRUpDown();
    break;
    case View::FRONT: {
        this->setCameraFront();
    } break;
    case View::FOLLOW: {
        this->setCameraFollow(this->player_plane);
    } break;
    case View::RIGHT:
    case View::LEFT:
    case View::REAR:
        this->setCameraRLR();
        break;
    case View::CRASH_VIEW_P1:
        this->pilote_lookat.x = 180;
        this->setCameraRLR();
    break;
    case View::CRASH_VIEW_P2:
        this->pilote_lookat.x = 0;
        this->setCameraRLR();
    break;
    case View::CRASH_VIEW_P3:
        {   
            const float crash_cam_distance_max = 100.0f;
            if (this->crash_cam_distance > crash_cam_distance_max) {
                this->crash_cam_distance = crash_cam_distance_max;
            }
            if (this->crash_cam_travel > crash_cam_distance_max) {
                this->crash_cam_travel = crash_cam_distance_max;
            }
            float crash_cam_step = 0.1f / TUNED_FRAME_SECONDS * GameTimer::getInstance().getDeltaTime();
            this->crash_cam_distance += crash_cam_step;
            this->crash_cam_travel += crash_cam_step;
            this->setCameraLookat(this->player_plane->position, {this->crash_cam_travel, 20, this->crash_cam_distance});
            this->updateEndPanel(SCFlightOptions::EXIT_MODE_DIED);
        }
        
    break;
    case View::EJECT_VIEW_P2:
        {
            if (this->ejected_object == nullptr) {
                this->ejected_object = new EjectionSeatSimulatedObject();
                this->ejected_object->x = this->player_plane->position.x;
                this->ejected_object->y = this->player_plane->position.y;
                this->ejected_object->z = this->player_plane->position.z;
                this->ejected_object->mission = this->current_mission;
                this->simulated_objects.push_back(this->ejected_object);
            }
            Vector3D pos = {
                this->ejected_object->x,
                this->ejected_object->y,
                this->ejected_object->z
            };
            if (this->ejected_object->vy < 0.0f) {
                SCSimulatedObject *pilot = this->ejected_object;
                this->ejected_object = new EjectedPilotSimulatedObject();
                this->ejected_object->x = pilot->x;
                this->ejected_object->y = pilot->y;
                this->ejected_object->z = pilot->z;
                this->ejected_object->mission = this->current_mission;
                this->simulated_objects.push_back(this->ejected_object);
                this->camera_mode = View::EJECT_VIEW_P3;
                this->end_panel_time = 0.0f;
            }
            Vector3D cam_eject_pos = {
                this->ejected_object->x,
                this->ejected_object->y + 15.0f,
                this->ejected_object->z - 20.0f
            };
            this->camera->SetPosition(&cam_eject_pos);
            this->camera->lookAt(&pos);
        }
    break;
    case EJECT_VIEW_P3:
        {
            Vector3D pos = {
                this->ejected_object->x,
                this->ejected_object->y,
                this->ejected_object->z
            };
            Vector3D cam_eject_pos = {
                this->ejected_object->x,
                this->ejected_object->y + this->eject_cam_y_offset,
                this->ejected_object->z - this->eject_cam_z_offset
            };
            float eject_cam_step = 0.1f / TUNED_FRAME_SECONDS * GameTimer::getInstance().getDeltaTime();
            this->eject_cam_y_offset -= eject_cam_step;
            this->eject_cam_z_offset -= eject_cam_step;
            if (this->eject_cam_y_offset < -25.0f) {
                this->eject_cam_y_offset = -25.0f;
            }
            if (this->eject_cam_z_offset < -160.0f) {
                this->eject_cam_z_offset = -160.0f;
            }
            this->updateEndPanel(SCFlightOptions::EXIT_MODE_EJECTED);
            this->camera->SetPosition(&cam_eject_pos);
            this->camera->lookAt(&pos);
        }
    break;
    case View::TARGET: {
        if (this->target == nullptr) {
            this->camera_mode = View::FRONT;
            break;
        }
        if (this->target->object == nullptr) {
            this->camera_mode = View::FRONT;
            break;
        }
        setCameraLookat(this->target->object->position);
    }
    break;
    case View::OBJECT: {
        setCameraLookat(this->current_mission->actors[this->current_object_to_view]->object->position);
    }
    break;
    case View::MISSILE_CAM: {
        if (this->player_plane->weaps_object.size() == 0) {
            this->camera_mode = View::FRONT;
            break;
        }
        SCSimulatedObject *missile = this->player_plane->weaps_object.back();
        if (missile == nullptr) {
            this->camera_mode = View::FRONT;
            break;
        }
        Vector3D missil_pos{0,0,0};
        missile->GetPosition(&missil_pos);
        Vector3D mpos = {
            missil_pos.x+this->camera_pos.x,
            missil_pos.y+this->camera_pos.y,
            missil_pos.z+this->camera_pos.z
        };
        const float distanceBehind = -60.0f;
        float r_azim = degreeToRad(missile->azimuthf);
        float r_elev = degreeToRad(missile->elevationf);
        Vector3D camPos;
        camPos.x = missil_pos.x - distanceBehind * cos(r_elev) * sin(r_azim);
        camPos.y = missil_pos.y + distanceBehind * sin(r_elev);
        camPos.z = missil_pos.z - distanceBehind * cos(r_elev) * cos(r_azim);
        camera->SetPosition(&camPos);
        camera->lookAt(&missil_pos);
    }
    break;
    case View::EYE_ON_TARGET: {
        if (this->target == nullptr) {
            this->camera_mode = View::FRONT;
            break;
        }
        Vector3D pos = {this->new_position.x, this->new_position.y + this->eye_y, this->new_position.z};
        

        Vector3D camPos = this->cockpit->eyePosition();

        Vector3D up;

        float r_twist = tenthOfDegreeToRad(this->player_plane->twist);
        float r_elev  = tenthOfDegreeToRad(this->player_plane->elevationf);
        float r_azim  = tenthOfDegreeToRad(this->player_plane->azimuthf);
        float cosT = cos(r_twist), sinT = sin(r_twist);
        float cosE = cos(r_elev), sinE = sin(r_elev);
        float cosA = cos(r_azim), sinA = sin(r_azim);
        up.x = -cosA * sinT + sinA * sinE * cosT;
        up.y = cosE * cosT;
        up.z = sinA * sinT + cosA * sinE * cosT;
        
        Vector3D targetPos = {target->object->position.x, target->object->position.y,target->object->position.z };
        camera->SetPosition(&camPos);
        camera->lookAt(&targetPos, &up);
    } break;
    case View::REAL:
    case View::CONTROLLER_LOOK:
    default: {
        Vector3D pos = {this->new_position.x, this->new_position.y + this->eye_y, this->new_position.z};
        camera->SetPosition(&pos);
        camera->resetRotate();

        camera->rotate(-this->pilote_lookat.y * ((float)M_PI / 180.0f), 0.0f, 0.0f);
        camera->rotate(0.0f, this->pilote_lookat.x * ((float)M_PI / 180.0f), 0.0f);

        camera->rotate(
            -tenthOfDegreeToRad(this->player_plane->elevationf),
            -tenthOfDegreeToRad(this->player_plane->azimuthf),
            -tenthOfDegreeToRad(this->player_plane->twist)
        );
    } break;
    }
    this->afterCameraPlaced();
    if (this->virtual_cockpit != nullptr) {
        this->virtual_cockpit->beginFrame();
    }


    bool vrShouldRender = false;
    const uint32_t eyeCount = Screen ? Screen->vrStereoEyeCount() : 0;
    const bool options_open = this->flight_options != nullptr && this->flight_options->is_open;
    if (eyeCount >= 2 && options_open && !this->vr_flat_for_options) {
        printf("VR: panneau des options ouvert, image plate dans le casque\n");
    }
    if (eyeCount >= 2 && !options_open && this->vr_flat_for_options) {
        printf("VR: panneau des options ferme, retour a la vue a deux yeux\n");
    }
    this->vr_flat_for_options = eyeCount >= 2 && options_open;
    if (eyeCount >= 2 && !options_open && Screen->vrPrepareStereoFrame(vrShouldRender)) {
        if (!vrShouldRender) {
            this->updateScreenEffect(camera->getForward());
            Screen->vrEndStereoFrame();
            return;
        }

        const float metersToWorld = 1.0f;
        const float zNear = 1.5f;
        const float zFar = (float)(BLOCK_WIDTH * BLOCK_PER_MAP_SIDE * 4);

        const Point3D camPos = camera->getPosition();
        Quaternion camOri = camera->getOrientation();
        Matrix worldFromLocal = camOri.ToMatrix();
        worldFromLocal.Transpose();
        worldFromLocal.v[3][0] = camPos.x;
        worldFromLocal.v[3][1] = camPos.y;
        worldFromLocal.v[3][2] = camPos.z;
        worldFromLocal.v[3][3] = 1.0f;

        bool outside_messages = this->isOutsideCockpit() && this->virtual_cockpit != nullptr && this->virtual_cockpit->prepareOutsideMessages();
        bool screen_effect_updated = false;
        for (uint32_t eye = 0; eye < eyeCount; ++eye) {
            VRStereoEyeRenderInfo eyeInfo;
            if (!Screen->vrBeginStereoEye(eye, worldFromLocal, metersToWorld, zNear, zFar, eyeInfo)) {
                continue;
            }
            if (!screen_effect_updated) {
                Matrix eye_world = invertRigidBodyMatrix(eyeInfo.view);
                Vector3D look = {
                    -eye_world.v[2][0],
                    -eye_world.v[2][1],
                    -eye_world.v[2][2]
                };
                this->updateScreenEffect(look);
                screen_effect_updated = true;
            }
            camera->setCustomMatrices(eyeInfo.projection, eyeInfo.view);
            this->cockpit->is_3d_cockpit = true;
            renderScene(eyeInfo.width, eyeInfo.height, 0.0f, true);
            if (outside_messages) {
                this->virtual_cockpit->renderOutsideMessages(camera);
            }
            this->drawEyeVeil(eyeInfo.view);

			if (this->cockpit && this->cockpit->target) {
				drawTargetSquareOverlay(
					eyeInfo.width,
					eyeInfo.height,
					eyeInfo.projection,
					eyeInfo.view,
					this->cockpit->target->position);
			}
        }

        camera->clearCustomMatrices();
        if (!screen_effect_updated) {
            this->updateScreenEffect(camera->getForward());
        }
        Screen->vrEndStereoFrame();
        return;
    }
    this->updateScreenEffect(camera->getForward());

    float vertical_offset = this->verticalOffset;
    if (this->isOutsideCockpit() && this->current_mission->camera_director->hasStrikeCameras()) {
        vertical_offset = 0.0f;
    }
    renderScene(Renderer.width, Renderer.height, vertical_offset, false);
    if (this->isOutsideCockpit()) {
        this->cockpit->renderStatusOutside();
    }
    this->afterFrameRendered();
    if (this->flight_options != nullptr && this->flight_options->is_open) {
        this->renderFlightOptions();
    }
}

void SCStrike::renderScene(int32_t viewportW, int32_t viewportH, float projVerticalOffset, bool forceVirtualCockpit) {
    Renderer.bindCameraProjectionAndViewViewport(viewportW, viewportH, projVerticalOffset);
    this->renderWorld();
    this->cockpit->cam = camera;
    switch (this->camera_mode) {
    case View::CAM_DIRECTOR:
    case View::MISSILE_CAM:
    case View::TARGET:
    case View::OBJECT:
    case View::AUTO_PILOT:
    case View::CRASH_VIEW_P3:
    case View::FOLLOW:
        if (!this->show_bbox) {
            this->renderPlayerPlane();
        } else {
            this->player_plane->renderPlaneLined();
        }
        break;
    case View::FRONT:
        if (!forceVirtualCockpit) {
            this->afterCockpitSceneRendered();
            if (this->zoom_cockpit) {
                this->cockpit->Render(CockpitFace::CP_BIG);
            } else {
                this->cockpit->Render(CockpitFace::CP_FRONT);
            }
            break;
        }
    case View::RIGHT:
        if (!forceVirtualCockpit) {
            this->afterCockpitSceneRendered();
            this->cockpit->Render(CockpitFace::CP_RIGHT);
            break;    
        }
    case View::LEFT:
        if (!forceVirtualCockpit) {
            this->afterCockpitSceneRendered();
            this->cockpit->Render(CockpitFace::CP_LEFT);
            break;
        }
    case View::REAR:
        if (!forceVirtualCockpit) {
            this->afterCockpitSceneRendered();
            this->cockpit->Render(CockpitFace::CP_REAR);
            break;
        }
    case View::CRASH_VIEW_P1:
        if (!forceVirtualCockpit) {
            if (this->cockpit->RenderCrashAnimationP1()) {
                this->camera_mode = View::CRASH_VIEW_P2;
                this->cockpit->frame = 0;
            }
            break;
        }
    case View::CRASH_VIEW_P2:
        if (!forceVirtualCockpit) {
            if (this->cockpit->RenderCrashAnimationP2()) {
                this->camera_mode = View::CRASH_VIEW_P3;
                this->end_panel_time = 0.0f;
            }
            break;
        }
    case View::EJECT_VIEW_P1:
        if (!forceVirtualCockpit) {
            if (this->cockpit->RenderEjectionAnimation()) {
                this->camera_mode = View::EJECT_VIEW_P2;
            }
            break;
        }
    case View::EYE_ON_TARGET:
    case View::REAL:
    case View::CONTROLLER_LOOK:
        this->renderVirtualCockpit();
        break;
    case View::EJECT_VIEW_P2:
    case View::EJECT_VIEW_P3:
        this->renderPlayerPlane();
        break;
    
    }
}

void SCStrike::renderWorld() {
    Renderer.renderWorldSolid(area, this->world_lod, 400);

    if (this->show_bbox) {
        for (auto rrarea: this->current_mission->mission->mission_data.areas) {
            Renderer.renderLineCube(rrarea->position, rrarea->AreaWidth);
        }
    }

    for (auto actor: this->current_mission->actors) {
        if (actor->is_hidden) {
            continue;
        }
        if (actor->plane != nullptr) {
            if (actor->plane != this->player_plane) {
                Vector3D distance = {
                    actor->plane->x - this->player_plane->x,
                    actor->plane->y - this->player_plane->y,
                    actor->plane->z - this->player_plane->z
                };
                if (distance.Length() > RENDER_DISTANCE) {
                    continue;
                }
                if (this->show_bbox) {
                    actor->plane->renderPlaneLined();
                    BoudingBox *bb = actor->plane->object->entity->GetBoudingBpx();
                    Vector3D position = {actor->plane->x, actor->plane->y, actor->plane->z};
                    Vector3D orientation = {
                        actor->plane->azimuthf/10.0f + 90,
                        actor->plane->elevationf/10.0f,
                        -actor->plane->twist/10.0f
                    };
                    for (auto vertex: actor->plane->object->entity->vertices) {
                        if (vertex.x == bb->min.x) {
                            Renderer.drawPoint(vertex, {1.0f,0.0f,0.0f}, position, orientation);
                        }
                        if (vertex.x == bb->max.x) {
                            Renderer.drawPoint(vertex, {0.0f,1.0f,0.0f}, position, orientation);
                        }
                        if (vertex.z == bb->min.z) {
                            Renderer.drawPoint(vertex, {1.0f,0.0f,0.0f}, position, orientation);
                        }
                        if (vertex.z == bb->max.z) {
                            Renderer.drawPoint(vertex, {0.0f,1.0f,0.0f}, position, orientation);
                        }
                    }
                    Renderer.renderBBox(position, orientation, bb->min, bb->max);
                } else {
                    actor->plane->Render();
                    this->afterPlaneRendered(actor->plane, Vector3D(actor->plane->x, actor->plane->y, actor->plane->z), actor->plane->getThrust());
                }
            }
        } else if (actor->object->entity != nullptr) {
            Vector3D actor_position = {actor->object->position.x, actor->object->position.y, actor->object->position.z};
            Vector3D actor_orientation = {(360.0f - static_cast<float>(actor->object->azymuth) + 90.0f), static_cast<float>(actor->object->pitch), -static_cast<float>(actor->object->roll)};
            Vector3D distance = {
                actor_position.x - this->player_plane->x,
                actor_position.y - this->player_plane->y,
                actor_position.z - this->player_plane->z
            };
            if (distance.Length() > RENDER_DISTANCE) {
                continue;
            }
            Renderer.drawModel(actor->object->entity, Renderer.lodLevel, actor_position, actor_orientation);
            if (actor->smoke != nullptr) {
                actor->smoke->render(Renderer.camera.getPosition());
            }
            if (this->show_bbox) {
                if (actor->aiming_vector.x != 0.0f || actor->aiming_vector.y != 0.0f || actor->aiming_vector.z != 0.0f) {
                    Vector3D aim_pos = {actor->aiming_vector.x, actor->aiming_vector.y, actor->aiming_vector.z};
                    Renderer.drawLine(actor_position, aim_pos, {1.0f, 0.0f, 0.0f});
                }
            }
            for (auto weapons : actor->weapons_shooted) {
                if (weapons->alive) {
                    weapons->Render();
                }
            }
            if (this->show_bbox) {
                BoudingBox *bb = actor->object->entity->GetBoudingBpx();
                Vector3D position = {actor->object->position.x, actor->object->position.y, actor->object->position.z};
                Renderer.renderBBox(position, actor_orientation, bb->min, bb->max);
            }
        }
    }

    this->current_mission->removeFinishedExplosions();
    for (auto expl: this->current_mission->explosions) {
        expl->render();
    }

    Vector3D centerPoint = {0,0,-10};
    
    centerPoint = camera->getPosition()+camera->getForward()*10.0f;
    //Renderer.drawPoint(centerPoint, {0.0f, 1.0f, 0.0f}, {0,0,0}, {0.0f, 0.0f, 0.0f});
    Renderer.drawPoint(this->cockpit->targetImpactPointWorld, {0.0f, 1.0f, 1.0f}, {0,0,0}, {0.0f, 0.0f, 0.0f});
    this->player_plane->RenderSimulatedObject();
    for (auto objs: this->simulated_objects) {
        if (objs->alive) {
            objs->Simulate(this->player_plane->tps);
            objs->Render();
        }
    }
}

void SCStrike::renderPlayerPlane() {
    this->player_plane->Render();
    this->afterPlaneRendered(this->player_plane, Vector3D(this->player_plane->x, this->player_plane->y, this->player_plane->z), this->player_plane->getThrust());
}

void SCStrike::stopAllSounds(const char *reason) {
    //printf("SOUND: arret de tous les sons (%s)\n", reason);
    Mixer.stopSound();
    Mixer.stopSound(5);
    Mixer.stopAllSoundFx();
}

void SCStrike::openFlightOptions() {
    if (this->flight_options == nullptr) {
        this->flight_options = this->createFlightOptions();
        this->flight_options->init();
    }
    this->flight_options->area = this->area;
    this->options_pause_before = this->pause_simu;
    this->options_mouse_before = Game->direct_mouse_control;
    this->pause_simu = true;
    Game->direct_mouse_control = false;
    this->stopAllSounds("options de vol");
    this->flight_options->open();
}

void SCStrike::closeFlightOptions() {
    this->pause_simu = this->options_pause_before;
    Game->direct_mouse_control = this->options_mouse_before;
    SCJetpPlane *jet = dynamic_cast<SCJetpPlane *>(this->player_plane);
    if (jet != nullptr) {
        jet->refreshDynamics();
    }
    this->cockpit->refreshOptions();
    this->refreshTargetOptions();
    this->refreshFlightSettings();
}

void SCStrike::updateScreenEffect(Vector3D look) {
    bool options_open = this->flight_options != nullptr && this->flight_options->is_open;
    bool cockpit_view = false;
    switch (this->camera_mode) {
    case View::FRONT:
    case View::RIGHT:
    case View::LEFT:
    case View::REAR:
    case View::REAL:
    case View::EYE_ON_TARGET:
    case View::CONTROLLER_LOOK:
        cockpit_view = true;
        break;
    default:
        break;
    }
    float seconds = 0.0f;
    if (!this->pause_simu) {
        seconds = GameTimer::getInstance().getDeltaTime();
    }
    this->cockpit->updateScreenEffect(look, cockpit_view && !options_open, seconds);
    const SCCockpit::ScreenEffect &effect = this->cockpit->screen_effect;
    Screen->setScreenEffect(effect.saturation, effect.fade, effect.color.x, effect.color.y, effect.color.z);
}

void SCStrike::renderFlightOptions() {
    bool upscale = VGA.upscale;
    bool wide_screen = VGA.wide_screen;
    VGA.upscale = false;
    VGA.wide_screen = false;
    VGA.activate();
    VGA.setPalette(&this->cockpit->palette);
    FrameBuffer *fb = VGA.getFrameBuffer();
    fb->clear();
    this->flight_options->checkButtons();
    this->flight_options->draw(fb);
    this->flight_options->applyPending();
    if (!this->flight_options->is_open) {
        this->closeFlightOptions();
        SCFlightOptions::ExitChoice choice = this->flight_options->exit_choice;
        this->flight_options->exit_choice = SCFlightOptions::EXIT_CHOICE_NONE;
        if (choice == SCFlightOptions::EXIT_CHOICE_ABORT) {
            this->endMission();
        } else if (choice == SCFlightOptions::EXIT_CHOICE_RESTART) {
            this->restartMission();
        }
    }
    Mouse.draw();
    VGA.vSync();
    VGA.upscale = upscale;
    VGA.wide_screen = wide_screen;
}
