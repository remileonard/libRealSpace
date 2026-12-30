#include "../strike_commander/precomp.h"
#include "EnhancedStrike.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include "../engine/EventManager.h"
#include "EnhancedFlightOptions.h"
#include <fstream>
#include "../engine/SCRenderer.h"
#include "../r4game/R4Renderer.h"
#include "../r4game/R4Screen.h"
#include "../realspace/RSEntity.h"
#include "../realspace/RSMission.h"
#include "../strike_commander/SCPlane.h"

using namespace enhanced;

namespace {

// the camera of the view that R4Renderer draws: world to eye, and the projection
bool cameraMatrices(float *view, float *proj) {
    R4Renderer *renderer = R4Renderer::current();
    if (renderer == nullptr) {
        return false;
    }
    std::memcpy(view, &renderer->viewMatrix()[0][0], 16 * sizeof(float));
    if (proj != nullptr) {
        std::memcpy(proj, &renderer->projectionMatrix()[0][0], 16 * sizeof(float));
    }
    return true;
}

} // namespace

const size_t EnhancedStrike::SMOKE_POINTS = 17;
const float EnhancedStrike::SMOKE_MIN_DAMAGE = 0.2f;
const float EnhancedStrike::FIRE_MIN_DAMAGE = 0.7f;

float EnhancedStrike::damageLevel(SCPlane *plane) const {
    float total = 0.0f;
    float lost = 0.0f;
    for (const auto &sys : plane->object->entity->sysm) {
        auto health = plane->system_health.find(sys.first);
        if (health == plane->system_health.end()) {
            continue;
        }
        for (const auto &sub : sys.second) {
            auto current = health->second.find(sub.first);
            if (current == health->second.end() || sub.second == 0) {
                continue;
            }
            total += (float)sub.second;
            lost += (float)(sub.second - std::min<uint16_t>(sub.second, current->second));
        }
    }
    return total > 0.0f ? (std::min)(1.0f, lost / total) : 0.0f;
}

// Same composition as SCRenderer::drawModelWithChilds: translate * yaw * pitch * roll
Mat4 EnhancedStrike::modelMatrix(SCPlane *plane, Vector3D position) const {
    const r4::Mat4 m = r4::translate({position.x, position.y, position.z}) * r4::rotate(r4::radians((plane->yaw + 900.0f) / 10.0f), {0.0f, 1.0f, 0.0f}) *
                       r4::rotate(r4::radians(plane->pitch / 10.0f), {0.0f, 0.0f, 1.0f}) * r4::rotate(r4::radians(-plane->roll / 10.0f), {1.0f, 0.0f, 0.0f});
    Mat4 model;
    std::memcpy(model.m, &m[0][0], sizeof model.m);
    return model;
}

void EnhancedStrike::forgetOldTrails(float now) {
    for (auto it = this->smoke.begin(); it != this->smoke.end();) {
        if (now - it->second.lastSeen > 6.0f) {
            it = this->smoke.erase(it);
        } else {
            ++it;
        }
    }
}

// The original only smokes destroyed aircraft; here damaged ones leave a trail too, burning when badly hit.
void EnhancedStrike::updateSmoke(SCPlane *plane, Vector3D position, float now, const float *view) {
    const float damage = plane->object->alive ? this->damageLevel(plane) : 0.0f;
    SmokeTrail &trail = this->smoke[plane];
    trail.lastSeen = now;
    const bool emitting = damage >= SMOKE_MIN_DAMAGE && !plane->crached;
    int stage = 0;
    if (emitting) {
        stage = damage >= FIRE_MIN_DAMAGE ? 2 : 1;
    }
    if (stage != trail.stage) {
        printf("[enhanced] smoke %p: %s (damage %.2f)\n", (const void *)plane, stage == 2 ? "fire" : stage == 1 ? "smoke" : "off", damage);
        trail.stage = stage;
    }
    if (now - trail.lastSample >= 1.0f / 30.0f) {
        trail.lastSample = now;
        if (emitting) {
            const Vector3D &p = position;
            if (!trail.points.empty() && (trail.points.front() - p).Length() > 60.0f) {
                trail.points.clear();
            }
            trail.points.insert(trail.points.begin(), p);
            if (trail.points.size() > SMOKE_POINTS) {
                trail.points.pop_back();
            }
        } else if (!trail.points.empty()) {
            trail.points.pop_back();
        }
    }
    if (emitting) {
        this->damageSmoke.draw(trail.points, damage, damage >= FIRE_MIN_DAMAGE, view);
    } else {
        this->damageSmoke.draw(trail.points, SMOKE_MIN_DAMAGE, false, view);
    }
}

void EnhancedStrike::afterPlaneRendered(SCPlane *plane, Vector3D position, int thrust) {
    if (plane->object == nullptr || plane->object->entity == nullptr) {
        return;
    }
    RSEntity *entity = plane->object->entity;
    const float now = effectTime();
    float view[16];
    if (!cameraMatrices(view, nullptr)) {
        return;
    }
    const Mat4 model = this->modelMatrix(plane, position);

    this->forgetOldTrails(now);
    if (this->enhancedModel && plane->object->alive && !entity->chld.empty()) {
        Vector3D nozzle(entity->chld[0]->z, entity->chld[0]->y, entity->chld[0]->x);
        this->exhaust.draw(plane, model, nozzle, thrust, view);
    }
    this->vortices.draw(plane, entity, model, view, plane->g_load);
    if (this->waterSplashEnabled && !this->splashDrawnThisFrame) {
        this->splashDrawnThisFrame = true;
        this->waterSplash.draw(view);
    }
    this->updateSmoke(plane, position, now, view);
}

void EnhancedStrike::setMission(char const *missionName) {
    this->vortices.forgetPlanes();
    this->smoke.clear();
    EnhancedOrbit<R4Strike>::setMission(missionName);
}

void EnhancedStrike::init() {
    SCStrike::init();
    Config &cfg = Config::getInstance();
    this->exhaust.strength = (std::min)(300, (std::max)(50, cfg.getInt("Video", "exhaust_strength", 100))) / 100.0f;
    this->cockpit3d = cfg.getString("Video", "cockpit", "2d") == "3d";
    this->cockpitFov = (std::min)(100.0f, (std::max)(30.0f, (float)atof(cfg.getString("Video", "cockpit_fov", "45").c_str())));
    printf("[enhanced] cockpit: %s, fov %.0f\n", this->cockpit3d ? "3d (forward, left, right and rear view)" : "2d", this->cockpitFov);
    this->waterSplashEnabled = cfg.getString("Video", "water_splash", "0") == "1";
    printf("[enhanced] water splash: %s\n", this->waterSplashEnabled ? "on" : "off");
    this->orbitInit();
    this->gEffectsEnabled = cfg.getString("Video", "g_effects", "0") == "1";
    this->gForce.configure((float)atof(cfg.getString("Video", "g_effects_threshold", "6").c_str()),
                           (float)atof(cfg.getString("Video", "g_effects_strength", "0.6").c_str()));
    printf("[enhanced] G-force vision effects: %s\n", this->gEffectsEnabled ? "on" : "off");
    this->options.clear();
    // Enhanced Water = splash on hits + animated waves, Enhanced Terrain Textures = detail texture (strengths 1..100), Enhanced Clouds =
    // clouds lit by the sun (the contrast), Enhanced Runway = high resolution runways (the size of a tile): drawn by R4Renderer
    if (R4Renderer *renderer = R4Renderer::current()) {
        const R4Settings &st = renderer->settings();
        this->waveStrength = st.waterWaves > 0 ? st.waterWaves : 25;
        this->detailStrength = st.terrainDetail > 0 ? st.terrainDetail : 25;
        this->cloudStrength = st.cloudShading > 0 ? st.cloudShading : 70;
        this->runwaySize = st.runwayTexture >= 128 ? st.runwayTexture : 2048;
        this->enhancedWater = this->waterSplashEnabled || st.waterWaves > 0;
        this->enhancedTerrain = st.terrainDetail > 0;
        this->enhancedClouds = st.cloudShading > 0;
        this->enhancedRunway = st.runwayTexture >= 128;
    }
    this->applyWater();
    this->options.push_back({"ENHANCED WATER", &this->enhancedWater});
    this->options.push_back({"ENHANCED TERRAIN TEXTURES", &this->enhancedTerrain});
    this->options.push_back({"ENHANCED CLOUDS", &this->enhancedClouds});
    this->options.push_back({"ENHANCED RUNWAY", &this->enhancedRunway});
    this->cockpitMetal = cfg.getString("Video", "cockpit_metal", "0") == "1";
    this->options.push_back({"ENHANCED COCKPIT", &this->cockpit3d});
    this->options.push_back({"ENHANCED OUTSIDE CAMERA", &this->orbitEnabled});
    // the models of ./assets/DATA/OBJECTS in place of those of the game, and the thrust dependent exhaust flame
    // sans [Video] enhanced_f16_model : la valeur de [R4nkine] replacement_models
    std::string model_default = "0";
    if (R4Renderer *renderer = R4Renderer::current()) {
        model_default = renderer->settings().replacementModels ? "1" : "0";
    }
    this->enhancedModel = cfg.getString("Video", "enhanced_f16_model", model_default) != "0";
    if (R4Renderer *renderer = R4Renderer::current()) {
        renderer->showReplacements(this->enhancedModel);
    }
    this->options.push_back({"ENHANCED MODELS", &this->enhancedModel});
    // MSAA of the post process of R4nkine: [Video] msaa samples when on, 1 when off
    this->msaaSamples = (std::max)(1, cfg.getInt("Video", "msaa", 1));
    this->msaaOn = cfg.getString("Video", "msaa_on", "1") != "0";
    this->applyMsaa();
    if (this->msaaSamples > 1) {
        this->options.push_back({"MSAA ANTI-ALIASING", &this->msaaOn});
    }
    this->showFps = cfg.getString("Video", "show_fps", "0") == "1";
    this->options.push_back({"FPS COUNTER", &this->showFps});
    printf("[enhanced] msaa: %s (%d samples), fps counter: %s\n", this->msaaSamples > 1 ? (this->msaaOn ? "on" : "off") : "not available", this->msaaSamples,
           this->showFps ? "on" : "off");
    this->debugKeys = getenv("NEOSC_DEBUG_KEYS") != nullptr;
    printf("[enhanced] debug keys (F12 damage stages): %s\n", this->debugKeys ? "on" : "off (set NEOSC_DEBUG_KEYS=1)");
}

// F12 steps the player's aircraft through damage stages (repaired, light, heavy), never destroyed
void EnhancedStrike::debugDamage() {
    static const float remaining[3] = {1.0f, 0.65f, 0.25f};
    const bool down = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_F12] != 0;
    const bool pressed = down && !this->debugF12Down;
    this->debugF12Down = down;
    if (!pressed) {
        return;
    }
    this->debugDamageStage = (this->debugDamageStage + 1) % 3;
    const float keep = remaining[this->debugDamageStage];
    for (auto &sys : this->player_plane->object->entity->sysm) {
        for (auto &sub : sys.second) {
            this->player_plane->system_health[sys.first][sub.first] = (uint16_t)(sub.second * keep);
        }
    }
    printf("[enhanced] debug damage stage %d (remaining health %.2f)\n", this->debugDamageStage, keep);
}

void EnhancedStrike::keyViewCockpit() {
    SCStrike::keyViewCockpit();
    this->cockpitKeyPressed = true;
}

// [Video] cockpit = 3d: the forward and the left/right/rear views use the 3D virtual cockpit with the head fixed in that
// direction (the mouse keeps flying the aircraft). The explicit cockpit key keeps the classic free mouse look.
void EnhancedStrike::updateCockpit3D() {
    const bool cockpitKey = this->cockpitKeyPressed;
    this->cockpitKeyPressed = false;
    if (!this->cockpit3d || this->cockpit == nullptr) {
        return;
    }
    if (cockpitKey) {
        this->cockpitLookFixed = false;
        return;
    }
    float yaw = -1.0f;
    switch (this->camera_mode) {
    case View::FRONT:
        yaw = 0.0f;
        break;
    case View::LEFT:
        yaw = 270.0f;
        break;
    case View::RIGHT:
        yaw = 90.0f;
        break;
    case View::REAR:
        yaw = 180.0f;
        break;
    default:
        break;
    }
    if (yaw >= 0.0f) {
        if (!this->cockpitLookFixed || this->cockpitLookYaw != yaw) {
            printf("[enhanced] 3D cockpit view, head yaw %.0f\n", yaw);
        }
        this->camera_mode = View::REAL;
        this->cockpit->is_3d_cockpit = true;
        this->cockpitLookFixed = true;
        this->cockpitLookYaw = yaw;
    } else if (this->camera_mode != View::REAL) {
        this->cockpitLookFixed = false;
    }
    if (this->camera_mode == View::REAL && this->cockpitLookFixed) {
        this->pilote_lookat.x = this->cockpitLookYaw;
        this->pilote_lookat.y = 0;
    }
}

void EnhancedStrike::afterInput() {
    this->handleOptionsKey();
    if (this->endPrompt) {
        this->pause_simu = true;
        if (m_keyboard->isKeyJustPressed(SDL_SCANCODE_RETURN) || m_keyboard->isKeyJustPressed(SDL_SCANCODE_KP_ENTER)) {
            this->finishEndPrompt(true);
        } else if (m_keyboard->isKeyJustPressed(SDL_SCANCODE_N)) {
            this->finishEndPrompt(false);
        }
    }
    if (this->debugKeys) {
        this->debugDamage();
    }
    this->updateCockpit3D();
    this->updateCockpitMetal();
    this->orbitAfterInput(this->optionsOpen || this->endPrompt);
}

void EnhancedStrike::afterCameraPlaced() {
    this->splashDrawnThisFrame = false;
    if (this->waterSplashEnabled) {
        this->waterSplash.scan(this->current_mission);
    }
    if (!this->zoom_cockpit && (this->camera_mode == View::REAL || this->camera_mode == View::CONTROLLER_LOOK ||
                                this->camera_mode == View::EYE_ON_TARGET)) {
        Renderer.camera.fovy = this->cockpitFov;
        Renderer.camera.update();
    }
    this->orbitAfterCameraPlaced();
    // the APP step of the graph of the mission, with the camera of this frame
    R4Strike::afterCameraPlaced();
}

void EnhancedStrike::afterCockpitSceneRendered() {
    if (this->player_plane == nullptr || this->player_plane->object == nullptr || this->player_plane->object->entity == nullptr) {
        return;
    }
    float view[16];
    float proj[16];
    if (!cameraMatrices(view, proj)) {
        return;
    }
    const Vector3D &light = SCRenderer::getInstance().object_light_direction;
    if (!this->glassEnabled) {
        return;
    }
    this->cockpitGlass.draw(view, proj, light, this->damageLevel(this->player_plane));
}

bool EnhancedStrike::confirmEndMission() {
    if (this->optionsOpen) {
        // ESC closes the options screen first
        this->optionsOpen = false;
        this->pause_simu = this->optionsWasPaused;
        return false;
    }
    if (this->endPrompt) {
        // ESC again closes the question
        this->finishEndPrompt(false);
        return false;
    }
    if (!this->endMissionPrompt.available()) {
        return true;
    }
    this->endPrompt = true;
    this->endPromptWasPaused = this->pause_simu;
    this->pause_simu = true;
    return false;
}

void EnhancedStrike::afterFrameRendered() {
    if (this->gEffectsEnabled) {
        // only in the first person views and while the pilot is on board
        const bool firstPerson = this->camera_mode == View::REAL || this->camera_mode == View::FRONT ||
                                 this->camera_mode == View::LEFT || this->camera_mode == View::RIGHT ||
                                 this->camera_mode == View::REAR;
        const bool onBoard = this->player_plane && !this->player_plane->crached && !this->player_plane->ejected;
        this->gForce.update(onBoard ? this->player_plane->g_load : 1.0f, firstPerson && onBoard);
        this->gForce.draw();
    }
    this->fpsFrames++;
    const uint32_t now = SDL_GetTicks();
    if (now - this->fpsStart >= 500) {
        this->fpsValue = this->fpsFrames * 1000.0f / (float)(now - this->fpsStart);
        this->fpsFrames = 0;
        this->fpsStart = now;
    }
    if (this->showFps && !this->optionsOpen && !this->endPrompt && this->fpsValue > 0.0f && this->fpsUi.init()) {
        char text[48];
        snprintf(text, sizeof(text), "%d FPS  %d MS", (int)(this->fpsValue + 0.5f), (int)(1000.0f / this->fpsValue + 0.5f));
        this->fpsUi.hud(text);
    }
    if (this->optionsOpen) {
        this->drawOptions();
        return;
    }
    if (!this->endPrompt) {
        return;
    }
    const float mx = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::MOUSE_X));
    const float my = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::MOUSE_Y));
    const bool down = m_keyboard->isActionPressed(InputAction::MOUSE_LEFT);
    const bool pressed = m_keyboard->isActionJustPressed(InputAction::MOUSE_LEFT);
    const enhanced::EndMissionPrompt::Result result =
        this->endMissionPrompt.draw(mx, my, (float)Screen->logical_width, (float)Screen->logical_height, down, pressed);
    if (result == enhanced::EndMissionPrompt::Result::End) {
        this->finishEndPrompt(true);
    } else if (result == enhanced::EndMissionPrompt::Result::Stay) {
        this->finishEndPrompt(false);
    }
}

void EnhancedStrike::finishEndPrompt(bool end) {
    this->endPrompt = false;
    this->pause_simu = this->endPromptWasPaused;
    if (end) {
        this->current_mission->mission_ended = true;
        Mixer.stopSound();
        Mixer.stopSound(5);
        Mixer.stopAllSoundFx();
    }
    printf("[enhanced] end mission asked: %s\n", end ? "end" : "continue");
}

// the flight options with the working EXIT element ([Input] exit_button)
SCFlightOptions *EnhancedStrike::createFlightOptions() {
    return new EnhancedFlightOptions();
}

// ALT+O opens the options screen, the simulation stays paused while it is open; ALT+X ends the program with [Input] exit_button = 1
void EnhancedStrike::handleOptionsKey() {
    const bool alt = m_keyboard->isKeyPressed(SDL_SCANCODE_LALT) || m_keyboard->isKeyPressed(SDL_SCANCODE_RALT);
    if (alt && m_keyboard->isKeyJustPressed(SDL_SCANCODE_X) && EnhancedFlightOptions::exitButtonEnabled()) {
        printf("[enhanced] ALT+X: quit\n");
        EnhancedFlightOptions::quit();
        return;
    }
    if (!alt || !m_keyboard->isKeyJustPressed(SDL_SCANCODE_O) || this->endPrompt) {
        if (this->optionsOpen) {
            this->pause_simu = true;
        }
        return;
    }
    if (!this->optionsPanel.available()) {
        printf("[enhanced] options: game menu assets not found\n");
        return;
    }
    this->optionsOpen = !this->optionsOpen;
    if (this->optionsOpen) {
        this->optionsWasPaused = this->pause_simu;
        this->pause_simu = true;
    } else {
        this->pause_simu = this->optionsWasPaused;
    }
    printf("[enhanced] options: %s\n", this->optionsOpen ? "open" : "closed");
}

void EnhancedStrike::drawOptions() {
    const float mx = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::MOUSE_X));
    const float my = m_keyboard->getActionValue(CreateAction(InputAction::SIM_START, SimActionOfst::MOUSE_Y));
    const bool down = m_keyboard->isActionPressed(InputAction::MOUSE_LEFT);
    const bool pressed = m_keyboard->isActionJustPressed(InputAction::MOUSE_LEFT);
    int toggled = -1;
    const enhanced::OptionsPanel::Action action = this->optionsPanel.draw(
        this->options, mx, my, (float)Screen->logical_width, (float)Screen->logical_height, down, pressed, toggled);
    if (action == enhanced::OptionsPanel::Action::Toggled) {
        this->applyOption(toggled);
    } else if (action == enhanced::OptionsPanel::Action::Close) {
        this->optionsOpen = false;
        this->pause_simu = this->optionsWasPaused;
        printf("[enhanced] options: closed\n");
    }
}

// the value itself is flipped here, the bundle behind a switch and config.ini follow
void EnhancedStrike::applyOption(int index) {
    if (index < 0 || index >= (int)this->options.size()) {
        return;
    }
    bool *value = this->options[index].value;
    *value = !*value;
    if (value == &this->cockpit3d) {
        this->glassEnabled = this->cockpit3d;
        if (!this->cockpit3d) {
            this->cockpitLookFixed = false;
        }
    }
    if (value == &this->msaaOn) {
        this->applyMsaa();
    }
    if (value == &this->enhancedWater) {
        this->applyWater();
    }
    if (value == &this->enhancedTerrain) {
        this->applyTerrain();
    }
    if (value == &this->enhancedClouds) {
        this->applyClouds();
    }
    if (value == &this->enhancedRunway) {
        this->applyRunway();
    }
    if (value == &this->enhancedModel) {
        if (R4Renderer *renderer = R4Renderer::current()) {
            renderer->showReplacements(this->enhancedModel);
        }
    }
    printf("[enhanced] option %s: %s\n", this->options[index].label, *value ? "on" : "off");
    this->saveConfig();
}

void EnhancedStrike::saveConfig() const {
    Config &cfg = Config::getInstance();
    cfg.setString("Video", "water_splash", this->waterSplashEnabled ? "1" : "0");
    cfg.setString("Video", "water_waves", std::to_string(this->enhancedWater ? this->waveStrength : 0));
    cfg.setString("Video", "terrain_detail", std::to_string(this->enhancedTerrain ? this->detailStrength : 0));
    cfg.setString("Video", "cloud_shading", std::to_string(this->enhancedClouds ? this->cloudStrength : 0));
    cfg.setString("Video", "runway_texture", std::to_string(this->enhancedRunway ? this->runwaySize : 0));
    cfg.setString("Video", "cockpit", this->cockpit3d ? "3d" : "2d");
    cfg.setString("Video", "camera_mouse_orbit", this->orbitEnabled ? "1" : "0");
    cfg.setString("Video", "enhanced_f16_model", this->enhancedModel ? "1" : "0");
    cfg.setString("Video", "msaa_on", this->msaaOn ? "1" : "0");
    cfg.setString("Video", "show_fps", this->showFps ? "1" : "0");
    static bool backedUp = false;
    if (!backedUp) {
        backedUp = true;
        std::ifstream in("./assets/config.ini", std::ios::binary);
        std::ofstream out("./assets/config.ini.bak", std::ios::binary);
        out << in.rdbuf();
    }
    cfg.save("./assets/config.ini");
    printf("[enhanced] options saved to ./assets/config.ini\n");
}

void EnhancedStrike::applyMsaa() {
    R4Screen *screen = R4Screen::current();
    r4::render::PostSettings *post = screen != nullptr ? screen->postSettings() : nullptr;
    if (post == nullptr || this->msaaSamples <= 1) {
        return;
    }
    post->msaa = this->msaaOn ? this->msaaSamples : 1;
}

// the area is made again by R4Renderer at the next frame, with the new settings
void EnhancedStrike::applyWater() {
    this->waterSplashEnabled = this->enhancedWater;
    if (R4Renderer *renderer = R4Renderer::current()) {
        const int waves = this->enhancedWater ? this->waveStrength : 0;
        if (renderer->settings().waterWaves != waves) {
            renderer->settings().waterWaves = waves;
            renderer->remakeArea();
        }
    }
}

void EnhancedStrike::applyTerrain() {
    if (R4Renderer *renderer = R4Renderer::current()) {
        renderer->settings().terrainDetail = this->enhancedTerrain ? this->detailStrength : 0;
        renderer->remakeArea();
    }
}

void EnhancedStrike::applyClouds() {
    if (R4Renderer *renderer = R4Renderer::current()) {
        renderer->settings().cloudShading = this->enhancedClouds ? this->cloudStrength : 0;
        renderer->remakeArea();
    }
}

void EnhancedStrike::applyRunway() {
    if (R4Renderer *renderer = R4Renderer::current()) {
        renderer->settings().runwayTexture = this->enhancedRunway ? this->runwaySize : 0;
        renderer->remakeArea();
    }
}

// the brushed metal on the model of the 3D cockpit, with the 3D cockpit
void EnhancedStrike::updateCockpitMetal() {
    R4Renderer *renderer = R4Renderer::current();
    if (renderer == nullptr || this->cockpit == nullptr || this->cockpit->cockpit == nullptr) {
        return;
    }
    renderer->metalDetail(this->cockpit->cockpit->REAL.OBJS, this->cockpitMetal && this->cockpit3d);
}
