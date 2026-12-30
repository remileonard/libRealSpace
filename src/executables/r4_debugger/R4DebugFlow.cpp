//
//  R4DebugFlow.cpp
//  libRealSpace
//
//  The windows of DebugGameFlow (executables/debugger/DebugGameFlow.cpp), with the same content and the same actions.
//
#include "R4DebugFlow.h"
#include "../../pacific_strike/PSGameFlow.h"
#include "../../pacific_strike/PSState.h"
#include "../../r4game/R4Screen.h"
#include "../../wings_of_glory/WOGState.h"
#include "R4DebugGame.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace {

constexpr float kWindowGap = 4;

std::string fmt(const char *f, ...) {
    char buf[512];
    va_list args;
    va_start(args, f);
    std::vsnprintf(buf, sizeof buf, f, args);
    va_end(args);
    return buf;
}

r4::ui::Rect rect(float x, float y, float w, float h) {
    r4::ui::Rect r;
    r.x = x;
    r.y = y;
    r.w = w;
    r.h = h;
    return r;
}

void text(r4::ui::Context &gui, const std::string &line) {
    gui.label(line.c_str());
}

std::string opcodeLine(uint8_t opcode, uint16_t value) {
    auto name = game_flow_op_name.find(GameFlowOpCode(opcode));
    if (name != game_flow_op_name.end()) {
        return fmt("OPC:[%03d] %s   VAL: %03d", opcode, name->second.c_str(), value);
    }
    return fmt("OPC: %03d   VAL: %03d", opcode, value);
}

const r4::ui::Color kActive = r4::ui::Color::rgb(0.1f, 0.6f, 0.1f);
const r4::ui::Color kInactive = r4::ui::Color::rgb(0.75f, 0.1f, 0.1f);
const r4::ui::Color kSet = r4::ui::Color::rgb(0.3f, 0.7f, 0.3f, 0.65f);

} // namespace

R4DebugFlow::R4DebugFlow(SCGameFlow *flow) : flow_(flow) {
    R4Screen *screen = R4Screen::current();
    if (screen != nullptr && screen->hasDevice()) {
        this->device_ = &screen->device();
    }
}

R4DebugFlow::~R4DebugFlow() {
    if (this->device_ == nullptr) {
        return;
    }
    this->device_->beginHostInterop();
    R4Screen::countInterop();
    this->releaseImages();
    this->device_->endHostInterop();
}

void R4DebugFlow::releaseImages() {
    for (auto &image : this->images_) {
        this->device_->destroyTexture(image.second.texture);
    }
    this->images_.clear();
}

void R4DebugFlow::debugMenus(r4::ui::Context &gui) {
    if (gui.beginMenu("GameFlow")) {
        gui.menuCheck("Load Miss", this->show_load_miss_);
        gui.menuCheck("Load shots", this->show_shots_);
        gui.menuCheck("Convert player", this->show_conversations_);
        gui.menuCheck("load sprites from current scene", this->show_sprites_);
        gui.menuCheck("Info", this->show_infos_);
        gui.menuCheck("GameState", this->show_gamestate_);
        gui.menuCheck("Music Player", this->show_music_);
        gui.menuSeparator();
        if (gui.menuItem("Credits")) {
            printf("R4DEBUG: generique\n");
            this->flow_->playCredits(false);
        }
        if (gui.menuItem("Credits THE END")) {
            printf("R4DEBUG: generique THE END\n");
            this->flow_->playCredits(true);
        }
        gui.endMenu();
    }
}

std::string R4DebugFlow::debugStatus() {
    SCGameFlow &f = *this->flow_;
    int scene_id = -1;
    auto miss = f.gameFlowParser.game.game.find(f.current_miss);
    if (miss != f.gameFlowParser.game.game.end() && miss->second->scen.size() > f.current_scen) {
        scene_id = miss->second->scen[f.current_scen]->info.ID;
    }
    return fmt("Current Miss %d, Current Scen %d", f.current_miss, scene_id);
}

bool R4DebugFlow::beginWindow(r4::ui::Context &gui, const char *id, const char *title, bool &open, float width, float height) {
    if (!open) {
        return false;
    }
    const float w = std::min(width, this->window_area_.w);
    const float h = std::min(height, this->window_area_.h);
    if (this->window_y_ + h > this->window_area_.y + this->window_area_.h && this->window_y_ > this->window_area_.y) {
        this->window_x_ += this->window_column_ + kWindowGap;
        this->window_y_ = this->window_area_.y;
        this->window_column_ = 0.0f;
    }
    gui.beginPanel(id, rect(this->window_x_, this->window_y_, w, h), title, &open);
    this->window_y_ += h + kWindowGap;
    this->window_column_ = std::max(this->window_column_, w);
    return true;
}

void R4DebugFlow::debugPanels(r4::ui::Context &gui, r4::ui::Rect windows, r4::ui::Rect side) {
    // the images of a scene are made again for the next one
    if (this->images_scene_ != this->flow_->scene_count && this->device_ != nullptr) {
        this->releaseImages();
        this->images_scene_ = this->flow_->scene_count;
    }
    this->window_area_ = windows;
    this->window_x_ = windows.x;
    this->window_y_ = windows.y;
    this->window_column_ = 0.0f;
    this->sidePanel(gui, side);
    if (beginWindow(gui, "flow_load_miss", "Load Miss", this->show_load_miss_, 360, 110)) {
        this->uiLoadMiss(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "flow_shots", "Shots", this->show_shots_, 360, 110)) {
        this->uiShots(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "flow_conversations", "Convert Player", this->show_conversations_, 360, 110)) {
        this->uiConversations(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "flow_sprites", "Load Sprites", this->show_sprites_, 360, 140)) {
        this->uiSprites(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "flow_music", "Music Player", this->show_music_, 360, 160)) {
        this->uiMusic(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "flow_infos", "Infos", this->show_infos_, 420, 600)) {
        this->uiMissionInfos(gui);
        gui.endPanel();
    }
    if (beginWindow(gui, "flow_gamestate", "GameState", this->show_gamestate_, 520, 600)) {
        this->uiGameState(gui);
        gui.endPanel();
    }
}

// DebugGameFlow::renderUI: the tabs Mission, GameState and GameFlow Content, and the variables of the game
void R4DebugFlow::sidePanel(r4::ui::Context &gui, r4::ui::Rect side) {
    gui.beginPanel("flow_side", side, "GameFlow");
    std::vector<std::string> tabs;
    tabs.push_back("Mission");
    tabs.push_back("GameState");
    tabs.push_back("Content");
    tabs.push_back("Variables");
    gui.tabs("flow_tabs", this->side_tab_, tabs);
    gui.beginBox("flow_tab");
    if (this->side_tab_ == 0) {
        this->uiMissionInfos(gui);
    } else if (this->side_tab_ == 1) {
        this->uiGameState(gui);
    } else if (this->side_tab_ == 2) {
        this->uiContent(gui);
    } else {
        this->uiGameVariables(gui);
    }
    gui.endBox();
    gui.endPanel();
}

void R4DebugFlow::uiEffects(r4::ui::Context &gui, std::vector<EFCT *> *effects) {
    for (auto effect : *effects) {
        text(gui, opcodeLine(effect->opcode, effect->value));
    }
}

// the conditions of a sprite, as SCZone computes them: each line in green when the condition is true at this line
void R4DebugFlow::uiRequiredFlags(r4::ui::Context &gui, std::vector<REQU *> *requ) {
    std::unordered_map<uint8_t, bool> *required = &this->flow_->GameState.requierd_flags;
    bool next_op_is_or = false;
    bool is_first = true;
    bool is_active = false;
    for (auto requ_flag : *requ) {
        bool negate = requ_flag->op == 0 || requ_flag->op == 2;
        if (requ_flag->op <= 3 && required->find((uint8_t)requ_flag->value) != required->end()) {
            bool value = required->at((uint8_t)requ_flag->value);
            if (negate) {
                value = !value;
            }
            if (is_first) {
                is_active = value;
                is_first = false;
            } else if (next_op_is_or) {
                is_active = is_active || value;
            } else {
                is_active = is_active && value;
            }
            next_op_is_or = requ_flag->op >= 2;
        }
        gui.label(fmt("OPC: %03d   VAL: %03d", requ_flag->op, requ_flag->value).c_str(), is_active ? kActive : kInactive);
    }
}

void R4DebugFlow::uiMissionInfos(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    auto miss_it = f.gameFlowParser.game.game.find(f.current_miss);
    if (miss_it == f.gameFlowParser.game.game.end()) {
        text(gui, fmt("No mission %d in the game flow", f.current_miss));
        return;
    }
    auto miss = miss_it->second;
    text(gui, this->debugStatus());
    text(gui, fmt("Nb Miss %zu", f.gameFlowParser.game.game.size()));
    text(gui, fmt("Nb Layers %zu", f.layers.size()));
    text(gui, fmt("Nb Scenes %zu", miss->scen.size()));
    gui.columns(6);
    for (size_t j = 0; j < miss->scen.size(); j++) {
        std::string label = std::to_string(miss->scen.at(j)->info.ID) + "##scene" + std::to_string(j);
        if (gui.button(label.c_str())) {
            f.current_scen = (uint8_t)j;
            f.currentSpriteId = 0;
            f.createScen();
            printf("R4DEBUG: scene %d du deroulement\n", miss->scen.at(j)->info.ID);
        }
    }
    gui.columns(1);
    if (miss->efct != nullptr) {
        text(gui, "Miss has efct");
        if (gui.treeNode("Miss Efect", true)) {
            this->uiEffects(gui, miss->efct);
            gui.treePop();
        }
    }
    if (f.zones == nullptr) {
        return;
    }
    text(gui, fmt("Nb Zones %d", (int)f.zones->size()));
    if (f.zones->size() > 1 && gui.treeNode("Zones", true)) {
        for (auto zone : *f.zones) {
            std::string node = fmt("Zone %d##zone%d", zone->id, zone->id);
            if (!gui.treeNode(node.c_str(), true)) {
                continue;
            }
            if (zone->label != nullptr) {
                text(gui, *zone->label);
            }
            animatedSprites *sprite = zone->sprite;
            if (sprite == nullptr) {
                text(gui, "No sprite");
                gui.treePop();
                continue;
            }
            if (zone->active) {
                text(gui, "Active");
            }
            std::string sprite_node = fmt("Sprite, Frame %d, %d %d##sprite%d", sprite->frameCounter, sprite->shapid, sprite->unkown, zone->id);
            if (gui.treeNode(sprite_node.c_str(), true)) {
                if (sprite->frames != nullptr) {
                    text(gui, fmt("Frames %zu", sprite->frames->size()));
                }
                if (sprite->quad != nullptr) {
                    text(gui, "Quad selection area");
                }
                if (sprite->rect != nullptr) {
                    text(gui, "Rect selection area");
                }
                if (sprite->efect != nullptr && sprite->efect->size() > 0 && gui.treeNode("Efect", true)) {
                    this->uiEffects(gui, sprite->efect);
                    gui.treePop();
                }
                if (sprite->requ != nullptr && sprite->requ->size() > 0 && gui.treeNode("Required Flags", true)) {
                    this->uiRequiredFlags(gui, sprite->requ);
                    gui.treePop();
                }
                gui.treePop();
            }
            gui.treePop();
        }
        gui.treePop();
    }
    if (gui.treeNode("Scene Info", true)) {
        this->uiSceneImages(gui);
        gui.treePop();
    }
}

void R4DebugFlow::shapeImage(r4::ui::Context &gui, const std::string &key, RSImageSet *set, bool all_images) {
    if (set == nullptr || this->device_ == nullptr) {
        text(gui, "No shape for this image");
        return;
    }
    RLEShape *shp = set->GetShape(0);
    if (shp != nullptr && all_images && shp->GetWidth() <= 2) {
        shp = set->GetShape(1);
    }
    if (shp == nullptr) {
        text(gui, "No shape for this image");
        return;
    }
    text(gui, fmt("Width %d Height %d", shp->GetWidth(), shp->GetHeight()));
    if (shp->GetWidth() <= 1 || shp->GetHeight() <= 1) {
        return;
    }
    auto found = this->images_.find(key);
    if (found == this->images_.end()) {
        FrameBuffer fb(320, 200);
        fb.clear();
        fb.drawShape(shp);
        fb.rect_slow(0, 0, 319, 199, 0x1F);
        if (all_images) {
            for (size_t j = 1; j < set->GetNumImages(); j++) {
                RLEShape *more = set->GetShape(j);
                if (more != nullptr) {
                    fb.drawShape(more);
                }
            }
        }
        Texel *pixels = fb.getTexture(this->flow_->VGA.getPalette());
        r4::gpu::TextureDesc desc;
        desc.width = 320;
        desc.height = 200;
        desc.format = r4::gpu::TextureFormat::RGBA8;
        desc.minFilter = r4::gpu::Filter::NEAREST;
        desc.magFilter = r4::gpu::Filter::NEAREST;
        desc.mipmaps = false;
        desc.wrapS = r4::gpu::Wrap::CLAMP;
        desc.wrapT = r4::gpu::Wrap::CLAMP;
        // the rows of the frame buffer from the top; the images of the GUI have their first row at the bottom
        std::vector<uint8_t> flipped((size_t)320 * 200 * 4);
        const uint8_t *src = reinterpret_cast<const uint8_t *>(pixels);
        for (int y = 0; y < 200; y++) {
            std::memcpy(&flipped[(size_t)(199 - y) * 320 * 4], &src[(size_t)y * 320 * 4], 320 * 4);
        }
        delete[] pixels;
        Image image;
        image.texture = this->device_->createTexture(desc, flipped.data());
        found = this->images_.emplace(key, image).first;
    }
    gui.image(found->second.texture, 320.0f / 200.0f, 200);
}

void R4DebugFlow::uiSceneImages(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    if (f.scen == nullptr) {
        return;
    }
    f.sceneOpts = f.scen->sceneOpts;
    if (f.sceneOpts == nullptr) {
        return;
    }
    if (f.sceneOpts->foreground != nullptr && gui.treeNode("Forground Sprites", true)) {
        for (auto sprt : f.sceneOpts->foreground->sprites) {
            text(gui, fmt("Sprite %d", sprt.second->sprite.SHP_ID));
            this->shapeImage(gui, "fg" + std::to_string(sprt.first), f.getShape(sprt.second->sprite.SHP_ID), true);
        }
        gui.treePop();
    }
    if (f.sceneOpts->background != nullptr && gui.treeNode("Background", true)) {
        int index = 0;
        for (auto bg : f.sceneOpts->background->images) {
            text(gui, fmt("Image %d", bg->ID));
            this->shapeImage(gui, "bg" + std::to_string(index), f.getShape(bg->ID), false);
            index++;
        }
        gui.treePop();
    }
    if (gui.treeNode("Extras", true)) {
        int index = 0;
        for (auto extra : f.sceneOpts->extr) {
            text(gui, fmt("Extra %d", extra->SHAPE_ID));
            this->shapeImage(gui, "ex" + std::to_string(index), f.getShape(extra->SHAPE_ID), false);
            index++;
        }
        gui.treePop();
    }
}

void R4DebugFlow::uiPacificState(r4::ui::Context &gui) {
    SCState &names = this->flow_->GameState;
    PSState &state = PSState::getInstance();
    text(gui, fmt("Player   %s %s (%s)", names.player_firstname.c_str(), names.player_name.c_str(), names.player_callsign.c_str()));
    text(gui, fmt("Mission  %d", this->flow_->current_miss));
    text(gui, fmt("Date     month %d, year %d", state.getFlag(PSGameFlow::VAR_MONTH), state.getFlag(PSGameFlow::VAR_YEAR)));
    text(gui, fmt("Score    %d", state.score));
    if (gui.treeNode("Pilots")) {
        std::vector<std::string> headers;
        headers.push_back("Pilot");
        headers.push_back("Status");
        headers.push_back("Air");
        headers.push_back("Ground");
        headers.push_back("Ships");
        gui.beginTable("ps_pilots", headers);
        for (int i = 0; i < PSState::PILOT_COUNT; i++) {
            const PSState::PilotRecord &pilot = state.pilots[i];
            const int16_t status = state.getFlag(PSState::pilotStatusVariable(i));
            std::string status_text = "-";
            if (PSState::pilotDeathFlag(i) != 0) {
                status_text = "available";
                if (status == PSState::PILOT_KILLED) {
                    status_text = "killed";
                } else if (status != PSState::PILOT_AVAILABLE) {
                    status_text = "away";
                }
            }
            std::vector<std::string> cells;
            cells.push_back(i == PSState::PILOT_PLAYER ? names.player_callsign : pilot.name);
            cells.push_back(status_text);
            cells.push_back(std::to_string(pilot.air));
            cells.push_back(std::to_string(pilot.ground));
            cells.push_back(std::to_string(pilot.ships));
            gui.tableRow(cells);
        }
        gui.endTable();
        gui.treePop();
    }
    if (gui.treeNode("Last flight")) {
        const PSState::FlightReport &report = state.report;
        if (report.mission_name.empty()) {
            gui.message("No flight yet");
        } else {
            std::string exit_text = "other";
            switch (report.exit_code) {
            case PSState::EXIT_LANDED:
                exit_text = "landed";
                break;
            case PSState::EXIT_RESCUED:
                exit_text = "shot down and rescued";
                break;
            case PSState::EXIT_KILLED:
                exit_text = "killed";
                break;
            case PSState::EXIT_ABORTED:
                exit_text = "aborted";
                break;
            default:
                break;
            }
            text(gui, fmt("%s, exit %d (%s), score %d", report.mission_name.c_str(), report.exit_code, exit_text.c_str(), report.score));
            std::string results;
            for (int16_t value : report.results) {
                results += std::to_string(value) + " ";
            }
            text(gui, "Results  " + results);
            for (const PSState::FlightKills &kills : report.kills) {
                text(gui, fmt("%s: air %d, ground %d, ships %d", kills.player ? "Player" : kills.pilot.c_str(), kills.air, kills.ground, kills.ships));
            }
        }
        gui.treePop();
    }
    if (gui.treeNode("Campaign flags")) {
        struct NamedFlag {
            uint16_t number;
            const char *name;
        };
        static const NamedFlag FLAGS[] = {
            {
                PSState::FLAG_PLAYER_KILLED,
                "player killed"
            },
            {
                PSState::FLAG_PLAYER_RESCUED,
                "player rescued"
            },
            {
                PSState::FLAG_MISSION_COMPLETE,
                "mission complete"
            },
            {
                PSState::FLAG_WINGMAN_KILLED,
                "wingman killed"
            },
            {
                PSState::FLAG_PLAYER_WOUNDED,
                "player wounded (Purple Heart)"
            },
            {
                PSState::FLAG_CARRIER_SUNK,
                "enemy carrier sunk (Medal of Honor)"
            },
            {
                PSState::FLAG_SCORE_MEDAL,
                "medal earned by the score"
            }
        };
        for (const NamedFlag &flag : FLAGS) {
            const bool set = state.getFlag(flag.number) != 0;
            gui.label(fmt("[%d] %s", flag.number, flag.name).c_str(), set ? kActive : kInactive);
        }
        gui.treePop();
    }
}

void R4DebugFlow::uiGameState(r4::ui::Context &gui) {
    R4DebugGame *engine = R4DebugGame::current();
    if (engine != nullptr && engine->game() == R4DebugGame::Game::PACIFIC_STRIKE) {
        this->uiPacificState(gui);
        return;
    }
    SCState &state = this->flow_->GameState;
    if (gui.treeNode("Requierd Flags")) {
        std::map<uint8_t, bool> sorted(state.requierd_flags.begin(), state.requierd_flags.end());
        std::string set_flags;
        for (auto &flag : sorted) {
            if (flag.second) {
                set_flags += std::to_string(flag.first) + " ";
            }
        }
        gui.message(("Set: " + (set_flags.empty() ? std::string("none") : set_flags)).c_str());
        std::vector<std::string> headers;
        for (int j = 0; j < 8; j++) {
            headers.push_back("");
        }
        gui.beginTable("required_flags", headers);
        auto it = sorted.begin();
        while (it != sorted.end()) {
            std::vector<std::string> cells;
            for (int j = 0; j < 8 && it != sorted.end(); j++) {
                cells.push_back(fmt("[%03d]=%d", it->first, it->second));
                ++it;
            }
            gui.tableRow(cells);
        }
        gui.endTable();
        gui.treePop();
    }
    if (gui.treeNode("Mission Success")) {
        std::string flown;
        for (int i = 0; i < 48; i++) {
            if (state.mission_flyed_success.find(i) != state.mission_flyed_success.end() && state.mission_flyed_success[i]) {
                flown += std::to_string(i) + " ";
            }
        }
        gui.message(("Success: " + (flown.empty() ? std::string("none") : flown)).c_str());
        std::vector<std::string> headers;
        for (int j = 0; j < 8; j++) {
            headers.push_back("");
        }
        gui.beginTable("mission_success", headers);
        for (int i = 0; i < 6; i++) {
            std::vector<std::string> cells;
            for (int j = 0; j < 8; j++) {
                bool success = false;
                if (state.mission_flyed_success.find(i * 8 + j) != state.mission_flyed_success.end()) {
                    success = state.mission_flyed_success[i * 8 + j];
                }
                cells.push_back(fmt("[%03d]=%d", i * 8 + j, success));
            }
            gui.tableRow(cells);
        }
        gui.endTable();
        gui.treePop();
    }
    text(gui, fmt("Tune Modifier %d", state.tune_modifier));
    if (gui.treeNode("Missions")) {
        text(gui, fmt("Mission ID %d", state.mission_id));
        text(gui, fmt("Mission Flyed %d", state.mission_flyed));
        text(gui, fmt("Mission Accepted %d", state.mission_accepted));
        gui.treePop();
    }
    text(gui, fmt("Current Cash         %d", state.proj_cash));
    text(gui, fmt("Proj Overhead        %d", state.over_head));
    text(gui, fmt(" -- Weapons Cost     %d", state.weapons_costs));
    text(gui, fmt(" -- F16 Replacements %d", state.f16_replacements));
    text(gui, fmt("Proj Cash            %d", state.proj_cash - state.over_head - state.weapons_costs - state.f16_replacements));
    if (gui.treeNode("Pilots")) {
        for (auto killboard : state.kill_board) {
            text(gui, fmt("Pilote %d, ground[%d] air[%d]", killboard.first, killboard.second[1], killboard.second[0]));
        }
        gui.treePop();
    }
    if (gui.treeNode("Weapon Inventory")) {
        for (auto weapon : state.weapon_inventory) {
            text(gui, fmt("Weapon %d, count %d", weapon.first, weapon.second));
        }
        gui.treePop();
    }
}

// the variables of the game that SCState does not have: the flags of Pacific Strike (PSState), the variables of Wings of Glory
// (WOGState, words below 256, bits from 256)
void R4DebugFlow::uiGameVariables(r4::ui::Context &gui) {
    R4DebugGame *engine = R4DebugGame::current();
    const R4DebugGame::Game game = engine != nullptr ? engine->game() : R4DebugGame::Game::NONE;
    std::vector<std::string> headers;
    headers.push_back("Variable");
    headers.push_back("Value");
    if (game == R4DebugGame::Game::PACIFIC_STRIKE) {
        PSState &ps = PSState::getInstance();
        text(gui, fmt("PSState: %zu flags set", ps.flags.size()));
        std::map<uint16_t, int16_t> sorted(ps.flags.begin(), ps.flags.end());
        gui.beginTable("ps_flags", headers);
        for (auto &flag : sorted) {
            std::vector<std::string> cells;
            cells.push_back(std::to_string(flag.first));
            cells.push_back(std::to_string(flag.second));
            gui.tableRow(cells, false, flag.second != 0 ? kSet : r4::ui::Color::rgb(0, 0, 0, 0));
        }
        gui.endTable();
        return;
    }
    if (game == R4DebugGame::Game::WINGS_OF_GLORY) {
        WOGState &wog = WOGState::getInstance();
        text(gui, fmt("WOGState: work register %d, mission accepted %d, rank %s", wog.work_register, wog.mission_accepted, wog.rank.c_str()));
        gui.beginTable("wog_variables", headers);
        for (uint16_t n = 0; n < 2048; n++) {
            int16_t value = wog.getVariable(n);
            if (value == 0) {
                continue;
            }
            std::vector<std::string> cells;
            cells.push_back(std::to_string(n));
            cells.push_back(std::to_string(value));
            gui.tableRow(cells, false, kSet);
        }
        gui.endTable();
        return;
    }
    gui.message("Strike Commander and Tactical Operations:\nthe state of the game is in the tab GameState.");
}

void R4DebugFlow::uiContent(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    if (f.gameFlowParser.game.mlst == nullptr) {
        text(gui, "No list of missions (MLST)");
        return;
    }
    int i = 0;
    for (auto flymiss : f.gameFlowParser.game.mlst->data) {
        text(gui, fmt("Mission [%03d]ID: %s", i, flymiss->c_str()));
        i++;
    }
}

void R4DebugFlow::uiLoadMiss(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    std::vector<std::string> names;
    std::vector<int> keys;
    int selected = -1;
    for (auto miss : f.gameFlowParser.game.game) {
        names.push_back(std::to_string(miss.second->info.ID));
        keys.push_back(miss.first);
        if (miss.first == this->miss_selected_) {
            selected = (int)names.size() - 1;
        }
    }
    if (gui.select("Liste des missions", selected, names) && selected >= 0) {
        this->miss_selected_ = keys[selected];
    }
    if (gui.button("Load Mission")) {
        f.current_miss = (uint8_t)this->miss_selected_;
        f.current_scen = 0;
        f.currentSpriteId = 0;
        f.efect = nullptr;
        f.createMiss();
        printf("R4DEBUG: mission %d du deroulement\n", this->miss_selected_);
    }
}

void R4DebugFlow::uiShots(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    std::vector<std::string> names;
    std::vector<int> ids;
    for (auto shot : f.optionParser.estb) {
        names.push_back(std::to_string(shot.first));
        ids.push_back(shot.first);
    }
    gui.select("List des shots", this->shot_selected_, names);
    if (gui.button("Play the Shot") && this->shot_selected_ >= 0 && this->shot_selected_ < (int)ids.size()) {
        SCShot *sht = SCShot::create();
        sht->init();
        sht->SetShotId((uint8_t)ids[this->shot_selected_]);
        f.pending_activities.push(sht);
        printf("R4DEBUG: plan %d\n", ids[this->shot_selected_]);
    }
}

void R4DebugFlow::uiConversations(r4::ui::Context &gui) {
    gui.inputInt("Conversation", this->conversation_id_, 1);
    this->conversation_id_ = std::max(0, this->conversation_id_);
    if (gui.button("Play the Conversation")) {
        SCConvPlayer *conv = SCConvPlayer::create();
        conv->init();
        conv->SetID(this->conversation_id_);
        this->flow_->pending_activities.push(conv);
        printf("R4DEBUG: conversation %d\n", this->conversation_id_);
    }
}

void R4DebugFlow::uiSprites(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    if (f.scen == nullptr || f.scen->sceneOpts == nullptr) {
        text(gui, "No scene");
        return;
    }
    std::vector<std::string> extras;
    for (size_t i = 0; i < f.scen->sceneOpts->extr.size(); i++) {
        extras.push_back(std::to_string(i));
    }
    if (gui.select("List des extras", this->extra_selected_, extras) && this->extra_selected_ >= 0) {
        f.test_shape = f.getShape(f.scen->sceneOpts->extr[this->extra_selected_]->SHAPE_ID)->GetShape(0);
    }
    if (f.scen->sceneOpts->foreground == nullptr) {
        return;
    }
    std::vector<std::string> sprites;
    std::vector<uint8_t> shapes;
    for (auto sprite : f.scen->sceneOpts->foreground->sprites) {
        sprites.push_back(std::to_string(sprites.size()));
        shapes.push_back(sprite.second->sprite.SHP_ID);
    }
    if (gui.select("List des sprites", this->sprite_selected_, sprites) && this->sprite_selected_ >= 0) {
        f.test_shape = f.getShape(shapes[this->sprite_selected_])->GetShape(0);
    }
}

void R4DebugFlow::uiMusic(r4::ui::Context &gui) {
    SCGameFlow &f = *this->flow_;
    RSMixer &mixer = f.Mixer;
    std::vector<std::string> bank1;
    for (size_t i = 0; i < mixer.music->musics[1].size(); i++) {
        bank1.push_back(std::to_string(i));
    }
    if (gui.select("Music list Bank 1", this->music_bank_1_, bank1) && this->music_bank_1_ >= 0) {
        if (f.scen != nullptr) {
            f.scen->stopMusic();
        }
        mixer.switchBank(1);
        mixer.playMusic(this->music_bank_1_);
    }
    std::vector<std::string> bank0;
    for (size_t i = 0; i < mixer.music->musics[0].size(); i++) {
        bank0.push_back(std::to_string(i));
    }
    if (gui.select("Music list Bank 0", this->music_bank_0_, bank0) && this->music_bank_0_ >= 0) {
        mixer.switchBank(0);
        mixer.playMusic(this->music_bank_0_);
    }
}
