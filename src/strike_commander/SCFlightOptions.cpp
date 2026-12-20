//
//  SCFlightOptions.cpp
//  libRealSpace
//
//  Panneau CONFIGURATION du vol (ALT+O) : écrans, boutons et navigation (SCFlightOptions.h).
//

#include "precomp.h"

SCFlightOptions::SCFlightOptions() {
}

SCFlightOptions::~SCFlightOptions() {
}

// Options_DrawPanel_8FA4C : titre en (5, 4), fond en (5, 39).
void SCFlightOptions::loadScreen(Screen screen, const char *file) {
    OptionsScreen &target = this->screens[screen];
    std::string path = std::string("..\\..\\DATA\\FONTS\\") + file;
    TreEntry *entry = Assets.GetEntryByName(path.c_str());
    if (entry == nullptr) {
        printf("OPTIONS: %s absent\n", path.c_str());
        return;
    }
    // l'archive s'arrête à la taille annoncée par son premier mot, qui peut être plus courte que le fichier (RESTART.SHP de
    // Wings of Glory : 28 512 octets sur 29 300) ; PakArchive refuse une taille qui ne concorde pas
    ByteStream header(entry->data, entry->size);
    size_t advertised = header.ReadUInt32LE();
    if (advertised > entry->size) {
        advertised = entry->size;
    }
    target.pack.InitFromRAM(file, entry->data, advertised);
    if (target.pack.GetNumEntries() <= IMAGE_BACKGROUND) {
        printf("OPTIONS: %s sans images (%zu entrees)\n", path.c_str(), target.pack.GetNumEntries());
        return;
    }
    PakEntry *title = target.pack.GetEntry(IMAGE_TITLE);
    target.title.init(title->data, title->size);
    Point2D title_position;
    title_position.x = 5;
    title_position.y = 4;
    target.title.SetPosition(&title_position);
    Point2D panel_position;
    panel_position.x = 5;
    panel_position.y = 39;
    target.panel.init(target.pack.GetEntry(IMAGE_BACKGROUND), panel_position);
    target.loaded = true;
}

// Distances de vue des cinq cases HAZING, de FAR à NEAR (m).
const int SCFlightOptions::HAZING_DISTANCES[5] = {
    160000,
    130000,
    100000,
    70000,
    40000,
};

const int SCFlightOptions::LOD_UP_IMAGES[3] = {
    DETAIL_LOD_HI_UP,
    DETAIL_LOD_MEDIUM_UP,
    DETAIL_LOD_LO_UP,
};

const int SCFlightOptions::LOD_DOWN_IMAGES[3] = {
    DETAIL_LOD_HI_DOWN,
    DETAIL_LOD_MEDIUM_DOWN,
    DETAIL_LOD_LO_DOWN,
};

const int SCFlightOptions::HAZING_UP_IMAGES[5] = {
    DETAIL_HAZING_FAR_UP,
    DETAIL_HAZING_2_UP,
    DETAIL_HAZING_3_UP,
    DETAIL_HAZING_4_UP,
    DETAIL_HAZING_NEAR_UP,
};

const int SCFlightOptions::HAZING_DOWN_IMAGES[5] = {
    DETAIL_HAZING_FAR_DOWN,
    DETAIL_HAZING_2_DOWN,
    DETAIL_HAZING_3_DOWN,
    DETAIL_HAZING_4_DOWN,
    DETAIL_HAZING_NEAR_DOWN,
};

// Position (x, y) à l'écran, comme dans le code du jeu : ramenée au coin du panneau (5, 39).
SCButton *SCFlightOptions::addButton(Screen screen, int x, int y, int width, int height, int up, int down,
                                     std::function<void()> action) {
    OptionsScreen &target = this->screens[screen];
    if (!target.loaded) {
        return nullptr;
    }
    return target.panel.addButton(x - target.panel.position.x, y - target.panel.position.y, width, height,
                                  target.pack.GetEntry(up), target.pack.GetEntry(down), action);
}

SCToggleButton *SCFlightOptions::addToggleButton(Screen screen, int x, int y, int width, int height, int up, int down,
                                                 std::function<void()> action) {
    OptionsScreen &target = this->screens[screen];
    if (!target.loaded) {
        return nullptr;
    }
    return target.panel.addToggleButton(x - target.panel.position.x, y - target.panel.position.y, width, height,
                                        target.pack.GetEntry(up), target.pack.GetEntry(down), action);
}

// Boutons d'Options_ConfigurationScreen_90D20 et des sept sous-écrans (OPTIONS_SCREEN.md § 5.2). Les boutons à image
// dynamique prennent leur paire par défaut (§ 5.4).
void SCFlightOptions::init() {
    this->loadScreen(SCREEN_MAIN, "MAINOPT.SHP");
    this->loadScreen(SCREEN_DETAIL, "DETLOPT.SHP");
    this->loadScreen(SCREEN_FLIGHT, "FLITOPT.SHP");
    this->loadScreen(SCREEN_GAMEPLAY, "GAMEOPT.SHP");
    this->loadScreen(SCREEN_COCKPIT, "COCKOPT.SHP");
    this->loadScreen(SCREEN_CAMERAS, "CAMROPT.SHP");
    this->loadScreen(SCREEN_AUDIO, "AUDIOPT.SHP");
    this->loadScreen(SCREEN_EXIT_GAME, "RESTART.SHP");

    std::function<void()> back = std::bind(&SCFlightOptions::goTo, this, SCREEN_MAIN);

    // CONFIGURATION (MAINOPT.SHP)
    this->addButton(SCREEN_MAIN, 36, 61, 66, 11, MAIN_DETAIL_UP, MAIN_DETAIL_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_DETAIL));
    this->addButton(SCREEN_MAIN, 106, 61, 66, 11, MAIN_FLIGHT_UP, MAIN_FLIGHT_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_FLIGHT));
    this->addButton(SCREEN_MAIN, 36, 74, 66, 11, MAIN_GAMEPLAY_UP, MAIN_GAMEPLAY_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_GAMEPLAY));
    this->addButton(SCREEN_MAIN, 106, 74, 66, 11, MAIN_COCKPIT_UP, MAIN_COCKPIT_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_COCKPIT));
    this->addButton(SCREEN_MAIN, 36, 87, 66, 11, MAIN_CAMERAS_UP, MAIN_CAMERAS_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_CAMERAS));
    this->addButton(SCREEN_MAIN, 106, 87, 66, 11, MAIN_AUDIO_UP, MAIN_AUDIO_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_AUDIO));
    this->addButton(SCREEN_MAIN, 211, 61, 66, 11, MAIN_ROOKIE_UP, MAIN_ROOKIE_DOWN, std::bind(&SCFlightOptions::onPreset, this, PRESET_ROOKIE));
    this->addButton(SCREEN_MAIN, 211, 74, 66, 11, MAIN_VETERAN_UP, MAIN_VETERAN_DOWN, std::bind(&SCFlightOptions::onPreset, this, PRESET_VETERAN));
    this->addButton(SCREEN_MAIN, 211, 87, 66, 11, MAIN_ACE_UP, MAIN_ACE_DOWN, std::bind(&SCFlightOptions::onPreset, this, PRESET_ACE));
    this->addButton(SCREEN_MAIN, 18, 114, 48, 11, MAIN_SAVE_UP, MAIN_SAVE_DOWN,
                    std::bind(&SCFlightOptions::onSave, this));
    this->addButton(SCREEN_MAIN, 73, 114, 59, 11, MAIN_DEFAULT_UP, MAIN_DEFAULT_DOWN, std::bind(&SCFlightOptions::onDefault, this));
    this->addButton(SCREEN_MAIN, 139, 114, 49, 11, MAIN_EXIT_UP, MAIN_EXIT_DOWN,
                    std::bind(&SCFlightOptions::requestClose, this));
    this->addButton(SCREEN_MAIN, 211, 114, 66, 11, MAIN_EXIT_GAME_UP, MAIN_EXIT_GAME_DOWN,
                    std::bind(&SCFlightOptions::goTo, this, SCREEN_EXIT_GAME));

    // DETAIL (DETLOPT.SHP)
    this->terrain_gouraud_button =
        this->addToggleButton(SCREEN_DETAIL, 22, 67, 73, 11, DETAIL_TERRAIN_GOURAUD_UP, DETAIL_TERRAIN_GOURAUD_DOWN,
                              std::bind(&SCFlightOptions::onTerrainGouraud, this));
    this->addTerrainTexture(TERRAIN_GROUP_TRANSITION, 80, DETAIL_TRANSITION_UP, DETAIL_TRANSITION_DOWN);
    this->addTerrainTexture(TERRAIN_GROUP_INTEREST, 93, DETAIL_INTEREST_UP, DETAIL_INTEREST_DOWN);
    this->addTerrainTexture(TERRAIN_GROUP_RIVERS, 106, DETAIL_RIVERS_UP, DETAIL_RIVERS_DOWN);
    this->addTerrainTexture(TERRAIN_GROUP_FIELDS, 119, DETAIL_FIELDS_UP, DETAIL_FIELDS_DOWN);
    this->addTerrainTexture(TERRAIN_GROUP_CITIES, 132, DETAIL_CITIES_UP, DETAIL_CITIES_DOWN);
    this->runways_button = this->addToggleButton(SCREEN_DETAIL, 22, 145, 73, 11, DETAIL_RUNWAYS_UP, DETAIL_RUNWAYS_DOWN, std::bind(&SCFlightOptions::onRunways, this));
    this->object_gouraud_button =
        this->addToggleButton(SCREEN_DETAIL, 226, 67, 73, 11, DETAIL_OBJECT_GOURAUD_UP, DETAIL_OBJECT_GOURAUD_DOWN,
                              std::bind(&SCFlightOptions::onObjectGouraud, this));
    this->texture_button = this->addToggleButton(SCREEN_DETAIL, 226, 80, 73, 11, DETAIL_TEXTURE_UP, DETAIL_TEXTURE_DOWN,
                                                 std::bind(&SCFlightOptions::onTexture, this));
    // Cases HI à LO en (243 + 14 × k, 93) ; FAR à NEAR en (127 + 14 × k, 159).
    for (int k = 0; k < 3; k++) {
        this->lod_buttons.push_back(this->addToggleButton(SCREEN_DETAIL, 243 + 14 * k, 93, 13, 12, LOD_UP_IMAGES[k],
                                                          LOD_DOWN_IMAGES[k], std::bind(&SCFlightOptions::onLod, this, k)));
    }
    for (int k = 0; k < 5; k++) {
        this->hazing_buttons.push_back(this->addToggleButton(SCREEN_DETAIL, 127 + 14 * k, 159, 13, 12, HAZING_UP_IMAGES[k],
                                                             HAZING_DOWN_IMAGES[k],
                                                             std::bind(&SCFlightOptions::onHazing, this, k)));
    }
    this->addButton(SCREEN_DETAIL, 244, 132, 38, 11, DETAIL_EXIT_UP, DETAIL_EXIT_DOWN, back);

    // FLIGHT (FLITOPT.SHP)
    this->addFlightOption(FLIGHT_OPTION_MIDAIR_COLLISIONS, 62, 17, FLIGHT_MIDAIR_COLLISIONS_UP, FLIGHT_MIDAIR_COLLISIONS_DOWN);
    this->addFlightOption(FLIGHT_OPTION_EASY_LANDINGS, 81, 17, FLIGHT_EASY_LANDINGS_UP, FLIGHT_EASY_LANDINGS_DOWN);
    this->addFlightOption(FLIGHT_OPTION_SHOW_WEAPONS, 100, 17, FLIGHT_SHOW_WEAPONS_UP, FLIGHT_SHOW_WEAPONS_DOWN);
    this->addFlightOption(FLIGHT_OPTION_STALLS, 119, 11, FLIGHT_STALLS_UP, FLIGHT_STALLS_DOWN);
    this->cleanCamerasPanel();
    this->cleanFlightPanel();
    this->addRealisticButton();
    this->addButton(SCREEN_FLIGHT, 131, 176, 59, 11, FLIGHT_EXIT_UP, FLIGHT_EXIT_DOWN, back);

    // GAMEPLAY (GAMEOPT.SHP)
    this->unlimited_ammo_button = this->addToggleButton(SCREEN_GAMEPLAY, 48, 70, 73, 17, GAMEPLAY_UNLIMITED_AMMO_UP, GAMEPLAY_UNLIMITED_AMMO_DOWN, std::bind(&SCFlightOptions::onUnlimitedAmmo, this));
    this->rookie_button = this->addToggleButton(SCREEN_GAMEPLAY, 197, 74, 66, 11, GAMEPLAY_ROOKIE_UP, GAMEPLAY_ROOKIE_DOWN, std::bind(&SCFlightOptions::onEnemyIntelligence, this, SCMission::ENEMY_ROOKIE));
    this->veteran_button = this->addToggleButton(SCREEN_GAMEPLAY, 197, 87, 66, 11, GAMEPLAY_VETERAN_UP, GAMEPLAY_VETERAN_DOWN, std::bind(&SCFlightOptions::onEnemyIntelligence, this, SCMission::ENEMY_VETERAN));
    this->ace_button = this->addToggleButton(SCREEN_GAMEPLAY, 197, 100, 66, 11, GAMEPLAY_ACE_UP, GAMEPLAY_ACE_DOWN, std::bind(&SCFlightOptions::onEnemyIntelligence, this, SCMission::ENEMY_ACE));
    this->easy_gun_hits_button = this->addToggleButton(SCREEN_GAMEPLAY, 48, 90, 73, 17, GAMEPLAY_EASY_GUN_HITS_UP, GAMEPLAY_EASY_GUN_HITS_DOWN, std::bind(&SCFlightOptions::onEasyGunHits, this));
    this->showState(this->easy_gun_hits_button, config.getBool("Gameplay", "easy_gun_hits", true));
    this->addButton(SCREEN_GAMEPLAY, 129, 122, 59, 11, GAMEPLAY_EXIT_UP, GAMEPLAY_EXIT_DOWN, back);

    // COCKPIT (COCKOPT.SHP)
    this->addCockpitOption(COCKPIT_OPTION_LADDER, 45, 62, COCKPIT_LADDER_UP, COCKPIT_LADDER_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_TAPES, 45, 75, COCKPIT_TAPES_UP, COCKPIT_TAPES_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_AUTO_TARGET, 45, 88, COCKPIT_AUTO_TARGET_UP, COCKPIT_AUTO_TARGET_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_360_TARGET_LOCK, 45, 101, COCKPIT_360_TARGET_LOCK_UP, COCKPIT_360_TARGET_LOCK_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_SMART_TARGETING, 45, 114, COCKPIT_SMART_TARGETING_UP, COCKPIT_SMART_TARGETING_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_SUN_GLARE, 162, 62, COCKPIT_SUN_GLARE_UP, COCKPIT_SUN_GLARE_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_G_EFFECTS, 162, 75, COCKPIT_G_EFFECTS_UP, COCKPIT_G_EFFECTS_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_SMART_RADAR, 162, 88, COCKPIT_SMART_RADAR_UP, COCKPIT_SMART_RADAR_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_360_RADAR, 162, 101, COCKPIT_360_AA_RADAR_UP, COCKPIT_360_AA_RADAR_DOWN);
    this->addCockpitOption(COCKPIT_OPTION_SMART_RAWS, 162, 114, COCKPIT_SMART_RAW_SCOPE_UP, COCKPIT_SMART_RAW_SCOPE_DOWN);
    this->addButton(SCREEN_COCKPIT, 129, 142, 59, 11, COCKPIT_EXIT_UP, COCKPIT_EXIT_DOWN, back);

    this->addCameraOption(CAMERA_OPTION_AUTO_SWITCHING, 22, 60, CAMERAS_AUTO_SWITCHING_UP, CAMERAS_AUTO_SWITCHING_DOWN);
    this->addCameraOption(CAMERA_OPTION_VICTIM_VIEW, 164, 60, CAMERAS_VICTIM_VIEW_UP, CAMERAS_VICTIM_VIEW_DOWN);
    this->addCameraOption(CAMERA_OPTION_WEAPON_CAMERA, 22, 73, CAMERAS_WEAPON_CAMERA_UP, CAMERAS_WEAPON_CAMERA_DOWN);
    this->addCameraOption(CAMERA_OPTION_TERRAIN, 164, 73, CAMERAS_TERRAIN_IN_GUN_CAMERA_UP, CAMERAS_TERRAIN_IN_GUN_CAMERA_DOWN);
    this->addButton(SCREEN_CAMERAS, 129, 124, 59, 11, CAMERAS_EXIT_UP, CAMERAS_EXIT_DOWN, back);

    this->addAudioOption(AUDIO_OPTION_MUSIC, 88, 63, AUDIO_MUSIC_UP, AUDIO_MUSIC_DOWN);
    this->addAudioOption(AUDIO_OPTION_SOUND_FX, 88, 76, AUDIO_SOUND_FX_UP, AUDIO_SOUND_FX_DOWN);
    this->addAudioOption(AUDIO_OPTION_SPEECH, 165, 63, AUDIO_SPEECH_UP, AUDIO_SPEECH_DOWN);
    this->addAudioOption(AUDIO_OPTION_DIGITAL_FX, 165, 76, AUDIO_DIGITAL_FX_UP, AUDIO_DIGITAL_FX_DOWN);
    this->addEngineButton();
    this->addButton(SCREEN_AUDIO, 129, 101, 59, 11, AUDIO_EXIT_UP, AUDIO_EXIT_DOWN, back);

    // EXIT GAME (RESTART.SHP) : élément vertical en mode 0.
    this->addButton(SCREEN_EXIT_GAME, 54, 80, 66, 11, EXIT_GAME_RESTART_UP, EXIT_GAME_RESTART_DOWN,
                    std::bind(&SCFlightOptions::onExitRestart, this));
    this->addButton(SCREEN_EXIT_GAME, 126, 80, 66, 11, EXIT_GAME_ABORT_UP, EXIT_GAME_ABORT_DOWN,
                    std::bind(&SCFlightOptions::onExitAbort, this));
    this->addButton(SCREEN_EXIT_GAME, 198, 80, 69, 11, EXIT_GAME_CONTINUE_UP, EXIT_GAME_CONTINUE_DOWN,
                    std::bind(&SCFlightOptions::onExitContinue, this));
    this->exit_vertical_button = this->addButton(SCREEN_EXIT_GAME, 290, 55, 11, 29, EXIT_GAME_VERTICAL_UP, EXIT_GAME_VERTICAL_DOWN,
                                                 std::bind(&SCFlightOptions::onExitVertical, this));
}

const char *const SCFlightOptions::FLIGHT_OPTION_KEYS[FLIGHT_OPTION_TOTAL] = {
    "midair_collisions",
    "easy_landings",
    "show_weapons",
    "stalls",
};

const bool SCFlightOptions::FLIGHT_OPTION_DEFAULTS[FLIGHT_OPTION_TOTAL] = {
    true,
    false,
    true,
    true,
};

void SCFlightOptions::addFlightOption(FlightOption option, int y, int height, int up, int down) {
    this->flight_buttons[option] = this->addToggleButton(SCREEN_FLIGHT, 121, y, 76, height, up, down, std::bind(&SCFlightOptions::onFlightOption, this, option));
    this->showState(this->flight_buttons[option], config.getBool("Gameplay", FLIGHT_OPTION_KEYS[option], FLIGHT_OPTION_DEFAULTS[option]));
}

void SCFlightOptions::onFlightOption(FlightOption option) {
    const char *key = FLIGHT_OPTION_KEYS[option];
    bool active = !config.getBool("Gameplay", key, FLIGHT_OPTION_DEFAULTS[option]);
    config.setBool("Gameplay", key, active);
    config.save("./assets/config.ini");
    this->showState(this->flight_buttons[option], active);
    printf("OPTIONS: %s %s, enregistre dans ./assets/config.ini\n", key, active ? "oui" : "non");
}

std::vector<uint8_t> SCFlightOptions::panelPixels(Screen screen) {
    std::vector<uint8_t> pixels(PANEL_SCREEN_WIDTH * PANEL_SCREEN_HEIGHT, 255);
    OptionsScreen &source = this->screens[screen];
    if (!source.loaded) {
        return pixels;
    }
    PakEntry *entry = source.pack.GetEntry(IMAGE_BACKGROUND);
    RLEShape background;
    background.init(entry->data, entry->size);
    background.SetPosition(&source.panel.position);
    background.buffer_size.x = PANEL_SCREEN_WIDTH;
    background.buffer_size.y = PANEL_SCREEN_HEIGHT;
    size_t read = 0;
    background.Expand(pixels.data(), &read);
    return pixels;
}

void SCFlightOptions::copyMetal(Screen screen, PanelArea area) {
    std::vector<uint8_t> source = this->panelPixels(screen);
    for (int y = area.top; y < area.bottom; y++) {
        for (int x = area.left; x < area.right; x++) {
            this->flight_metal[y * PANEL_SCREEN_WIDTH + x] = source[y * PANEL_SCREEN_WIDTH + x];
        }
    }
}

void SCFlightOptions::joinMetal(PanelArea area) {
    for (int y = area.top; y < area.bottom; y++) {
        uint8_t *row = this->flight_metal.data() + y * PANEL_SCREEN_WIDTH;
        int cut = area.left + 1 + (y * 5) % (area.right - area.left - 1);
        for (int x = area.left; x < cut; x++) {
            row[x] = row[2 * area.left - 1 - x];
        }
        for (int x = area.right - 1; x >= cut; x--) {
            row[x] = row[2 * area.right - 1 - x];
        }
    }
}

void SCFlightOptions::weaveMetal(PanelArea area, int rows_above, int rows_below) {
    int height = area.bottom - area.top;
    for (int y = area.top; y < area.bottom; y++) {
        int step = y - area.top;
        int source = area.top - 1 - step % rows_above;
        if (rows_below > 0 && (step * 7) % height < step) {
            source = area.bottom + step % rows_below;
        }
        for (int x = area.left; x < area.right; x++) {
            this->flight_metal[y * PANEL_SCREEN_WIDTH + x] = this->flight_metal[source * PANEL_SCREEN_WIDTH + x];
        }
    }
}

void SCFlightOptions::cleanFlightPanel() {
    const Screen needed[] = {
        SCREEN_FLIGHT,
        SCREEN_GAMEPLAY,
        SCREEN_AUDIO,
        SCREEN_MAIN,
        SCREEN_DETAIL,
        SCREEN_COCKPIT,
        SCREEN_CAMERAS,
    };
    for (Screen screen : needed) {
        if (!this->screens[screen].loaded) {
            printf("OPTIONS: fond de l'ecran FLIGHT garde tel quel\n");
            return;
        }
    }
    this->flight_metal = this->panelPixels(SCREEN_FLIGHT);
    this->copyMetal(SCREEN_GAMEPLAY, {14, 46, 108, 69});
    this->copyMetal(SCREEN_GAMEPLAY, {14, 69, 47, 110});
    this->copyMetal(SCREEN_AUDIO, {47, 69, 87, 110});
    this->copyMetal(SCREEN_DETAIL, {97, 69, 108, 88});
    this->copyMetal(SCREEN_CAMERAS, {87, 88, 108, 101});
    this->copyMetal(SCREEN_MAIN, {87, 101, 108, 110});
    this->copyMetal(SCREEN_GAMEPLAY, {14, 110, 108, 133});
    this->joinMetal({87, 69, 97, 88});
    this->copyMetal(SCREEN_GAMEPLAY, {211, 46, 306, 58});
    this->copyMetal(SCREEN_AUDIO, {211, 58, 306, 62});
    this->copyMetal(SCREEN_GAMEPLAY, {268, 60, 306, 113});
    this->copyMetal(SCREEN_AUDIO, {240, 60, 268, 113});
    this->copyMetal(SCREEN_DETAIL, {212, 60, 225, 88});
    this->copyMetal(SCREEN_AUDIO, {211, 88, 240, 113});
    this->copyMetal(SCREEN_GAMEPLAY, {211, 113, 306, 134});
    this->copyMetal(SCREEN_COCKPIT, {211, 134, 306, 145});
    this->joinMetal({225, 62, 240, 88});
    this->copyMetal(SCREEN_COCKPIT, {94, 145, 128, 154});
    this->copyMetal(SCREEN_DETAIL, {128, 145, 190, 150});
    this->copyMetal(SCREEN_COCKPIT, {190, 145, 224, 154});
    this->copyMetal(SCREEN_DETAIL, {14, 158, 100, 172});
    this->copyMetal(SCREEN_DETAIL, {232, 158, 306, 172});
    this->weaveMetal({128, 150, 190, 172}, 5, 3);
    this->weaveMetal({100, 154, 128, 172}, 8, 3);
    this->weaveMetal({190, 154, 232, 172}, 8, 3);
    this->weaveMetal({94, 154, 100, 158}, 8, 0);
}

void SCFlightOptions::drawFlightMetal(FrameBuffer *frameBuffer) {
    if (this->flight_metal.empty()) {
        return;
    }
    const PanelArea areas[] = {
        {14, 46, 108, 133},
        {211, 46, 306, 145},
        {94, 145, 224, 154},
        {14, 154, 306, 172},
    };
    for (const PanelArea &area : areas) {
        this->drawMetal(frameBuffer, this->flight_metal, area);
    }
}

void SCFlightOptions::drawMetal(FrameBuffer *frameBuffer, const std::vector<uint8_t> &metal, const PanelArea &area) {
    for (int y = area.top; y < area.bottom; y++) {
        for (int x = area.left; x < area.right; x++) {
            frameBuffer->plot_pixel(x, y, metal[y * PANEL_SCREEN_WIDTH + x]);
        }
    }
}

void SCFlightOptions::cleanCamerasPanel() {
    if (!this->screens[SCREEN_CAMERAS].loaded || !this->screens[SCREEN_AUDIO].loaded || !this->screens[SCREEN_MAIN].loaded || !this->screens[SCREEN_GAMEPLAY].loaded) {
        printf("OPTIONS: fond de l'ecran CAMERAS garde tel quel\n");
        return;
    }
    this->flight_metal = this->panelPixels(SCREEN_CAMERAS);
    this->copyMetal(SCREEN_AUDIO, {50, 92, 268, 100});
    this->copyMetal(SCREEN_MAIN, {50, 100, 268, 113});
    this->copyMetal(SCREEN_GAMEPLAY, {50, 113, 268, 116});
    this->cameras_metal = this->flight_metal;
    this->flight_metal.clear();
}

void SCFlightOptions::drawCamerasMetal(FrameBuffer *frameBuffer) {
    if (!this->cameras_metal.empty()) {
        this->drawMetal(frameBuffer, this->cameras_metal, {50, 92, 268, 116});
    }
}

void SCFlightOptions::addRealisticButton() {
    OptionsScreen &target = this->screens[SCREEN_FLIGHT];
    TreEntry *entry = Assets.GetEntryByName("..\\..\\DATA\\FONTS\\NEWBUTNS.SHP");
    if (!target.loaded || entry == nullptr) {
        printf("OPTIONS: pas de case REALISTIC\n");
        return;
    }
    this->new_buttons.InitFromRAM("NEWBUTNS.SHP", entry->data, entry->size);
    this->realistic_button = target.panel.addToggleButton(122 - target.panel.position.x, 132 - target.panel.position.y, 73, 10, this->new_buttons.GetEntry(NEW_BUTTONS_REALISTIC_UP), this->new_buttons.GetEntry(NEW_BUTTONS_REALISTIC_DOWN), std::bind(&SCFlightOptions::onRealistic, this));
    this->showState(this->realistic_button, config.getBool("Gameplay", "realistic_flight", false));
}

const char *const SCFlightOptions::AUDIO_OPTION_KEYS[AUDIO_OPTION_TOTAL] = {
    "music",
    "speech",
    "sound_fx",
    "digital_fx",
    "engine",
};

void SCFlightOptions::addAudioOption(AudioOption option, int x, int y, int up, int down) {
    this->audio_buttons[option] = this->addToggleButton(SCREEN_AUDIO, x, y, 72, 11, up, down, std::bind(&SCFlightOptions::onAudioOption, this, option));
    this->showState(this->audio_buttons[option], config.getBool("Sound", AUDIO_OPTION_KEYS[option], true));
}

void SCFlightOptions::addEngineButton() {
    OptionsScreen &target = this->screens[SCREEN_AUDIO];
    if (!target.loaded || this->realistic_button == nullptr) {
        printf("OPTIONS: pas de case ENGINE\n");
        return;
    }
    this->audio_buttons[AUDIO_OPTION_ENGINE] = target.panel.addToggleButton(126 - target.panel.position.x, 89 - target.panel.position.y, 61, 11, this->new_buttons.GetEntry(NEW_BUTTONS_ENGINE_UP), this->new_buttons.GetEntry(NEW_BUTTONS_ENGINE_DOWN), std::bind(&SCFlightOptions::onAudioOption, this, AUDIO_OPTION_ENGINE));
    this->showState(this->audio_buttons[AUDIO_OPTION_ENGINE], config.getBool("Sound", AUDIO_OPTION_KEYS[AUDIO_OPTION_ENGINE], true));
}

void SCFlightOptions::onAudioOption(AudioOption option) {
    const char *key = AUDIO_OPTION_KEYS[option];
    bool active = !config.getBool("Sound", key, true);
    config.setBool("Sound", key, active);
    config.save("./assets/config.ini");
    this->showState(this->audio_buttons[option], active);
    printf("OPTIONS: son %s %s, enregistre dans ./assets/config.ini\n", key, active ? "oui" : "non");
}

void SCFlightOptions::refreshGameplay() {
    int level = config.getInt("Gameplay", "difficulty", SCMission::ENEMY_ACE);
    this->showState(this->rookie_button, level == SCMission::ENEMY_ROOKIE);
    this->showState(this->veteran_button, level == SCMission::ENEMY_VETERAN);
    this->showState(this->ace_button, level == SCMission::ENEMY_ACE);
    this->showState(this->unlimited_ammo_button, config.getBool("Gameplay", "unlimited_ammo", false));
}

const char *const SCFlightOptions::CAMERA_OPTION_KEYS[CAMERA_OPTION_TOTAL] = {
    "auto_switching",
    "victim_view",
    "weapon_camera",
    "terrain_in_gun_camera"
};

const bool SCFlightOptions::CAMERA_OPTION_DEFAULTS[CAMERA_OPTION_TOTAL] = {
    true,
    false,
    false,
    true
};

void SCFlightOptions::addCameraOption(CameraOption option, int x, int y, int up, int down) {
    this->camera_buttons[option] = this->addToggleButton(SCREEN_CAMERAS, x, y, 136, 11, up, down, std::bind(&SCFlightOptions::onCameraOption, this, option));
    this->showState(this->camera_buttons[option], config.getBool("Cameras", CAMERA_OPTION_KEYS[option], CAMERA_OPTION_DEFAULTS[option]));
}

void SCFlightOptions::onCameraOption(CameraOption option) {
    const char *key = CAMERA_OPTION_KEYS[option];
    bool active = !config.getBool("Cameras", key, CAMERA_OPTION_DEFAULTS[option]);
    config.setBool("Cameras", key, active);
    config.save("./assets/config.ini");
    this->showState(this->camera_buttons[option], active);
    printf("OPTIONS: %s %s, enregistre dans ./assets/config.ini\n", key, active ? "oui" : "non");
}

void SCFlightOptions::onUnlimitedAmmo() {
    bool unlimited = !config.getBool("Gameplay", "unlimited_ammo", false);
    config.setBool("Gameplay", "unlimited_ammo", unlimited);
    config.save("./assets/config.ini");
    this->refreshGameplay();
    printf("OPTIONS: munitions illimitees %s, enregistre dans ./assets/config.ini\n", unlimited ? "oui" : "non");
}

void SCFlightOptions::onEnemyIntelligence(SCMission::EnemyIntelligence level) {
    config.setInt("Gameplay", "difficulty", level);
    config.save("./assets/config.ini");
    this->refreshGameplay();
    printf("OPTIONS: intelligence ennemie %d, enregistre dans ./assets/config.ini\n", level);
}

void SCFlightOptions::onEasyGunHits() {
    bool easy = !config.getBool("Gameplay", "easy_gun_hits", true);
    config.setBool("Gameplay", "easy_gun_hits", easy);
    config.save("./assets/config.ini");
    this->showState(this->easy_gun_hits_button, easy);
    printf("OPTIONS: tir facile au canon %s, enregistre dans ./assets/config.ini\n", easy ? "oui" : "non");
}

void SCFlightOptions::onRealistic() {
    bool realistic = !config.getBool("Gameplay", "realistic_flight", false);
    config.setBool("Gameplay", "realistic_flight", realistic);
    config.save("./assets/config.ini");
    this->showState(this->realistic_button, realistic);
    printf("OPTIONS: vol realiste %s, enregistre dans ./assets/config.ini\n", realistic ? "oui" : "non");
}

const char *const SCFlightOptions::COCKPIT_OPTION_KEYS[COCKPIT_OPTION_TOTAL] = {
    "ladder",
    "tapes",
    "sun_glare",
    "g_effects",
    "auto_target",
    "target_lock_360",
    "smart_targeting",
    "smart_radar",
    "radar_360",
    "smart_raws",
};

const bool SCFlightOptions::COCKPIT_OPTION_DEFAULTS[COCKPIT_OPTION_TOTAL] = {
    true,
    true,
    true,
    true,
    false,
    true,
    true,
    true,
    true,
    true,
};

void SCFlightOptions::addCockpitOption(CockpitOption option, int x, int y, int up, int down) {
    this->cockpit_buttons[option] = this->addToggleButton(SCREEN_COCKPIT, x, y, 111, 11, up, down, std::bind(&SCFlightOptions::onCockpitOption, this, option));
    this->showState(this->cockpit_buttons[option], config.getBool("Cockpit", COCKPIT_OPTION_KEYS[option], COCKPIT_OPTION_DEFAULTS[option]));
}

void SCFlightOptions::setCockpitOption(CockpitOption option, bool active) {
    const char *key = COCKPIT_OPTION_KEYS[option];
    config.setBool("Cockpit", key, active);
    this->showState(this->cockpit_buttons[option], active);
    printf("OPTIONS: cockpit %s %s\n", key, active ? "oui" : "non");
}

void SCFlightOptions::onCockpitOption(CockpitOption option) {
    bool active = !config.getBool("Cockpit", COCKPIT_OPTION_KEYS[option], COCKPIT_OPTION_DEFAULTS[option]);
    this->setCockpitOption(option, active);
    if (option == COCKPIT_OPTION_360_RADAR && active) {
        this->setCockpitOption(COCKPIT_OPTION_SMART_RADAR, true);
    }
    if (option == COCKPIT_OPTION_SMART_RADAR && !active) {
        this->setCockpitOption(COCKPIT_OPTION_360_RADAR, false);
    }
    config.save("./assets/config.ini");
}

void SCFlightOptions::open() {
    this->refreshDetail();
    this->refreshGameplay();
    for (int option = 0; option < CAMERA_OPTION_TOTAL; option++) {
        this->showState(this->camera_buttons[option], config.getBool("Cameras", CAMERA_OPTION_KEYS[option], CAMERA_OPTION_DEFAULTS[option]));
    }
    this->current = SCREEN_MAIN;
    this->screen_pending = false;
    this->close_pending = false;
    this->is_open = true;
    this->exit_choice = EXIT_CHOICE_NONE;
    this->opened_on_exit_game = false;
    this->exit_mode = EXIT_MODE_CONFIGURATION;
    this->setExitVerticalImages(EXIT_GAME_VERTICAL_UP, EXIT_GAME_VERTICAL_DOWN);
    printf("OPTIONS: panneau ouvert\n");
}

// Options_ExitGameScreen_9277C appelé hors du panneau de configuration (mode non nul) : pas de bandeau CONFIGURATION, et
// l'élément vertical prend l'image 10, sans « EXIT ».
void SCFlightOptions::openExitGame(ExitMode mode) {
    this->open();
    this->current = SCREEN_EXIT_GAME;
    this->opened_on_exit_game = true;
    this->exit_mode = mode;
    this->setExitVerticalImages(EXIT_GAME_VERTICAL_PLAIN, EXIT_GAME_VERTICAL_PLAIN);
    printf("OPTIONS: écran EXIT GAME, mode %d\n", (int)mode);
}

void SCFlightOptions::setExitVerticalImages(int up, int down) {
    OptionsScreen &target = this->screens[SCREEN_EXIT_GAME];
    if (this->exit_vertical_button == nullptr || !target.loaded) {
        return;
    }
    PakEntry *up_entry = target.pack.GetEntry(up);
    PakEntry *down_entry = target.pack.GetEntry(down);
    if (up_entry == nullptr || down_entry == nullptr) {
        return;
    }
    Point2D position = this->exit_vertical_button->position;
    this->exit_vertical_button->appearance[SCButton::APR_UP].InitWithPosition(up_entry->data, up_entry->size, &position);
    this->exit_vertical_button->appearance[SCButton::APR_DOWN].InitWithPosition(down_entry->data, down_entry->size, &position);
}

// RESTART : la mission recommence (code 6 de l'original).
void SCFlightOptions::onExitRestart() {
    this->exit_choice = EXIT_CHOICE_RESTART;
    printf("OPTIONS: EXIT GAME, RESTART\n");
    this->requestClose();
}

// ABORT : la mission se termine (code 4 de l'original).
void SCFlightOptions::onExitAbort() {
    this->exit_choice = EXIT_CHOICE_ABORT;
    printf("OPTIONS: EXIT GAME, ABORT\n");
    this->requestClose();
}

// CONTINUE : le vol reprend ; ouvert par Échap, le panneau se ferme, sinon retour à l'écran principal.
void SCFlightOptions::onExitContinue() {
    // code 1 seulement avec les modes 0 et 3 : après une éjection ou un crash, CONTINUE n'agit pas
    if (this->exit_mode == EXIT_MODE_EJECTED || this->exit_mode == EXIT_MODE_DIED) {
        printf("OPTIONS: EXIT GAME, CONTINUE sans effet (mode %d)\n", (int)this->exit_mode);
        return;
    }
    printf("OPTIONS: EXIT GAME, CONTINUE\n");
    if (this->opened_on_exit_game) {
        this->requestClose();
        return;
    }
    this->goTo(SCREEN_MAIN);
}

// EXIT (élément vertical) : sans effet, comme avant ; les classes dérivées peuvent le surcharger.
void SCFlightOptions::onExitVertical() {
}

void SCFlightOptions::checkButtons() {
    this->screens[this->current].panel.checkButtons();
}

void SCFlightOptions::draw(FrameBuffer *frameBuffer) {
    OptionsScreen &target = this->screens[this->current];
    if (!target.loaded) {
        return;
    }
    if (!this->opened_on_exit_game) {
        frameBuffer->drawShape(&target.title);
    }
    target.panel.draw(frameBuffer);
    if (this->current == SCREEN_DETAIL) {
        this->drawDetailPreview(frameBuffer);
    }
    if (this->current == SCREEN_FLIGHT) {
        this->drawFlightMetal(frameBuffer);
    }
    if (this->current == SCREEN_CAMERAS) {
        this->drawCamerasMetal(frameBuffer);
    }
}

// Image de DETLOPT.SHP en coordonnées locales, origine en (114, 69) : coin de la zone vide au centre du fond.
void SCFlightOptions::drawPreviewImage(FrameBuffer *frameBuffer, int image) {
    PakEntry *entry = this->screens[SCREEN_DETAIL].pack.GetEntry(image);
    if (entry == nullptr) {
        return;
    }
    RLEShape shape;
    shape.init(entry->data, entry->size);
    Point2D position;
    position.x = 114 - shape.leftDist;
    position.y = 69 - shape.topDist;
    shape.SetPosition(&position);
    frameBuffer->drawShape(&shape);
}

// Options_DetailPreview_Draw_91B70 : images dessinées l'une sur l'autre, dans cet ordre.
void SCFlightOptions::drawDetailPreview(FrameBuffer *frameBuffer) {
    if (!this->screens[SCREEN_DETAIL].loaded) {
        return;
    }
    const DetailPreview &p = this->detail_preview;
    this->drawPreviewImage(frameBuffer, p.terrain_gouraud ? DETAIL_PREVIEW_TERRAIN_GOURAUD : DETAIL_PREVIEW_TERRAIN_FLAT);
    if (p.transition) {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_TRANSITION);
    }
    if (p.rivers) {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_RIVERS);
    }
    if (p.interest) {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_INTEREST);
    }
    if (p.fields) {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_FIELDS);
    }
    if (p.cities) {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_CITIES);
    }
    this->drawPreviewImage(frameBuffer, p.runways ? DETAIL_PREVIEW_RUNWAYS : DETAIL_PREVIEW_NO_RUNWAYS);
    this->drawPreviewImage(frameBuffer, p.object_gouraud ? DETAIL_PREVIEW_OBJECT_GOURAUD : DETAIL_PREVIEW_OBJECT_FLAT);
    if (p.texture) {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_TEXTURED);
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_OBJECT_TEXTURE);
    } else {
        this->drawPreviewImage(frameBuffer, DETAIL_PREVIEW_UNTEXTURED);
    }
}

void SCFlightOptions::applyPending() {
    if (this->close_pending) {
        this->close_pending = false;
        this->screen_pending = false;
        this->is_open = false;
        printf("OPTIONS: panneau fermé\n");
        return;
    }
    if (this->screen_pending) {
        this->screen_pending = false;
        this->current = this->pending_screen;
        printf("OPTIONS: écran %d\n", (int)this->current);
    }
}

void SCFlightOptions::goTo(Screen screen) {
    this->pending_screen = screen;
    this->screen_pending = true;
}

void SCFlightOptions::requestClose() {
    this->close_pending = true;
}

void SCFlightOptions::noAction() {
}

// Bouton qui porte l'état d'un réglage : enfoncé si le réglage est actif, relevé sinon.
void SCFlightOptions::showState(SCToggleButton *button, bool active) {
    if (button == nullptr) {
        return;
    }
    button->setActive(active);
}

void SCFlightOptions::showSelected(std::vector<SCToggleButton *> &boxes, int selected) {
    for (int k = 0; k < (int)boxes.size(); k++) {
        this->showState(boxes[k], k == selected);
    }
}

void SCFlightOptions::addTerrainTexture(TerrainTextureGroup group, int y, int up, int down) {
    this->terrain_texture_buttons[group] = this->addToggleButton(SCREEN_DETAIL, 22, y, 73, 11, up, down, std::bind(&SCFlightOptions::onTerrainTexture, this, group));
}

void SCFlightOptions::onTerrainTexture(TerrainTextureGroup group) {
    bool shown = !this->area->isTextureGroupShown(group);
    const char *key = RSArea::textureGroupKey(group);
    this->area->setTextureGroupShown(group, shown);
    config.setBool("Game", key, shown);
    config.save("./assets/config.ini");
    this->refreshDetail();
    printf("OPTIONS: %s %s, enregistre dans ./assets/config.ini\n", key, shown ? "oui" : "non");
}

void SCFlightOptions::onRunways() {
    bool detailed = !this->area->areRunwaysDetailed();
    this->area->setRunwaysDetailed(detailed);
    config.setBool("Game", "terrain_runways", detailed);
    config.save("./assets/config.ini");
    this->refreshDetail();
    printf("OPTIONS: terrain_runways %s, enregistre dans ./assets/config.ini\n", detailed ? "oui" : "non");
}

void SCFlightOptions::refreshDetail() {
    this->detail_preview.terrain_gouraud = !this->area->isTerrainFlat();
    this->showState(this->terrain_gouraud_button, !this->area->isTerrainFlat());
    for (int group = 0; group < TERRAIN_GROUP_OTHERS; group++) {
        this->showState(this->terrain_texture_buttons[group], this->area->isTextureGroupShown((TerrainTextureGroup)group));
    }
    this->detail_preview.runways = this->area->areRunwaysDetailed();
    this->showState(this->runways_button, this->area->areRunwaysDetailed());
    this->detail_preview.transition = this->area->isTextureGroupShown(TERRAIN_GROUP_TRANSITION);
    this->detail_preview.interest = this->area->isTextureGroupShown(TERRAIN_GROUP_INTEREST);
    this->detail_preview.rivers = this->area->isTextureGroupShown(TERRAIN_GROUP_RIVERS);
    this->detail_preview.fields = this->area->isTextureGroupShown(TERRAIN_GROUP_FIELDS);
    this->detail_preview.cities = this->area->isTextureGroupShown(TERRAIN_GROUP_CITIES);
    this->detail_preview.object_gouraud = Renderer.object_gouraud;
    this->showState(this->object_gouraud_button, Renderer.object_gouraud);
    this->detail_preview.texture = Renderer.show_textured;
    this->showState(this->texture_button, Renderer.show_textured);
    int lod = Renderer.lodLevel;
    if (lod < 0) {
        lod = 0;
    }
    if (lod > 2) {
        lod = 2;
    }
    this->showSelected(this->lod_buttons, lod);
    int hazing = 0;
    for (int k = 1; k < 5; k++) {
        if (std::abs(HAZING_DISTANCES[k] - Renderer.max_view_distance) <
            std::abs(HAZING_DISTANCES[hazing] - Renderer.max_view_distance)) {
            hazing = k;
        }
    }
    this->showSelected(this->hazing_buttons, hazing);
}

// SAVE : écrit les réglages dans le fichier lu au démarrage par les main.cpp (config.load("./assets/config.ini")).
const SCFlightOptions::PresetOption SCFlightOptions::PRESET_OPTIONS[] = {
    {
        "Gameplay",
        "stalls",
        {
            false,
            true,
            true,
        },
    },
    {
        "Gameplay",
        "easy_landings",
        {
            true,
            true,
            false,
        },
    },
    {
        "Gameplay",
        "midair_collisions",
        {
            false,
            true,
            true,
        },
    },
    {
        "Gameplay",
        "unlimited_ammo",
        {
            true,
            false,
            false,
        },
    },
    {
        "Gameplay",
        "easy_gun_hits",
        {
            true,
            true,
            false,
        },
    },
    {
        "Cockpit",
        "auto_target",
        {
            true,
            true,
            false,
        },
    },
    {
        "Cockpit",
        "target_lock_360",
        {
            true,
            true,
            false,
        },
    },
    {
        "Cockpit",
        "smart_targeting",
        {
            true,
            true,
            false,
        },
    },
    {
        "Cockpit",
        "smart_radar",
        {
            true,
            false,
            false,
        },
    },
    {
        "Cockpit",
        "radar_360",
        {
            true,
            false,
            false,
        },
    },
    {
        "Cockpit",
        "smart_raws",
        {
            true,
            false,
            false,
        },
    },
    {
        "Cockpit",
        "g_effects",
        {
            false,
            true,
            true,
        },
    },
    {
        "Cockpit",
        "sun_glare",
        {
            false,
            true,
            true,
        },
    },
};

const SCMission::EnemyIntelligence SCFlightOptions::PRESET_INTELLIGENCE[PRESET_TOTAL] = {
    SCMission::ENEMY_ROOKIE,
    SCMission::ENEMY_VETERAN,
    SCMission::ENEMY_ACE,
};

const char *const SCFlightOptions::PRESET_NAMES[PRESET_TOTAL] = {
    "ROOKIE",
    "VETERAN",
    "ACE",
};

void SCFlightOptions::applyPreset(PresetLevel level) {
    for (const PresetOption &option : PRESET_OPTIONS) {
        config.setBool(option.section, option.key, option.values[level]);
        printf("OPTIONS: %s %s\n", option.key, option.values[level] ? "oui" : "non");
    }
    config.setInt("Gameplay", "difficulty", PRESET_INTELLIGENCE[level]);
}

void SCFlightOptions::onPreset(PresetLevel level) {
    printf("OPTIONS: niveau %s\n", PRESET_NAMES[level]);
    this->applyPreset(level);
    config.save("./assets/config.ini");
    this->refreshButtons();
}

void SCFlightOptions::onDefault() {
    printf("OPTIONS: reglages d'origine du jeu\n");
    this->applyPreset(PRESET_ACE);
    config.setBool("Gameplay", "show_weapons", false);
    config.setBool("Gameplay", "realistic_flight", false);
    config.setBool("Cockpit", "ladder", true);
    config.setBool("Cockpit", "tapes", true);
    for (int option = 0; option < CAMERA_OPTION_TOTAL; option++) {
        config.setBool("Cameras", CAMERA_OPTION_KEYS[option], CAMERA_OPTION_DEFAULTS[option]);
    }
    for (int option = 0; option < AUDIO_OPTION_TOTAL; option++) {
        config.setBool("Sound", AUDIO_OPTION_KEYS[option], true);
    }
    this->area->setTerrainFlat(false);
    config.setBool("Game", "terrain_flat", false);
    for (int group = 0; group < TERRAIN_GROUP_OTHERS; group++) {
        this->area->setTextureGroupShown((TerrainTextureGroup)group, true);
        config.setBool("Game", RSArea::textureGroupKey((TerrainTextureGroup)group), true);
    }
    this->area->setRunwaysDetailed(true);
    config.setBool("Game", "terrain_runways", true);
    Renderer.object_gouraud = true;
    config.setBool("Game", "object_gouraud", true);
    Renderer.show_textured = true;
    config.setBool("Game", "show_texture", true);
    this->onLod(0);
    this->onHazing(0);
    config.save("./assets/config.ini");
    this->refreshButtons();
}

void SCFlightOptions::refreshButtons() {
    for (int option = 0; option < FLIGHT_OPTION_TOTAL; option++) {
        this->showState(this->flight_buttons[option], config.getBool("Gameplay", FLIGHT_OPTION_KEYS[option], FLIGHT_OPTION_DEFAULTS[option]));
    }
    for (int option = 0; option < COCKPIT_OPTION_TOTAL; option++) {
        this->showState(this->cockpit_buttons[option], config.getBool("Cockpit", COCKPIT_OPTION_KEYS[option], COCKPIT_OPTION_DEFAULTS[option]));
    }
    for (int option = 0; option < CAMERA_OPTION_TOTAL; option++) {
        this->showState(this->camera_buttons[option], config.getBool("Cameras", CAMERA_OPTION_KEYS[option], CAMERA_OPTION_DEFAULTS[option]));
    }
    for (int option = 0; option < AUDIO_OPTION_TOTAL; option++) {
        this->showState(this->audio_buttons[option], config.getBool("Sound", AUDIO_OPTION_KEYS[option], true));
    }
    this->showState(this->easy_gun_hits_button, config.getBool("Gameplay", "easy_gun_hits", true));
    this->showState(this->realistic_button, config.getBool("Gameplay", "realistic_flight", false));
    this->refreshGameplay();
    this->refreshDetail();
}

void SCFlightOptions::onSave() {
    config.save("./assets/config.ini");
    printf("OPTIONS: réglages enregistrés dans ./assets/config.ini\n");
}

// TERRAIN GOURAUD : teintes du terrain dégradées entre les sommets, ou une teinte par triangle (RSArea::terrain_flat,
// [Game] terrain_flat). Les couleurs des triangles sont recalculées tout de suite.
void SCFlightOptions::onTerrainGouraud() {
    this->area->setTerrainFlat(!this->area->isTerrainFlat());
    config.setBool("Game", "terrain_flat", this->area->isTerrainFlat());
    this->refreshDetail();
    printf("OPTIONS: terrain gouraud %s\n", this->area->isTerrainFlat() ? "non" : "oui");
}

// OBJECTS GOURAUD : objets éclairés par les normales des sommets, ou par celle de la face (SCRenderer::object_gouraud,
// [Game] object_gouraud).
void SCFlightOptions::onObjectGouraud() {
    Renderer.object_gouraud = !Renderer.object_gouraud;
    config.setBool("Game", "object_gouraud", Renderer.object_gouraud);
    this->refreshDetail();
    printf("OPTIONS: objets gouraud %s\n", Renderer.object_gouraud ? "oui" : "non");
}

// TEXTURE : textures des objets (SCRenderer::show_textured, [Game] show_texture).
void SCFlightOptions::onTexture() {
    Renderer.show_textured = !Renderer.show_textured;
    config.setBool("Game", "show_texture", Renderer.show_textured);
    this->refreshDetail();
    printf("OPTIONS: textures %s\n", Renderer.show_textured ? "oui" : "non");
}

// HI à LO : niveau de détail des objets (SCRenderer::lodLevel, [Game] object_detail ; 0 = le plus détaillé).
void SCFlightOptions::onLod(int level) {
    Renderer.lodLevel = level;
    config.setInt("Game", "object_detail", level);
    this->refreshDetail();
    printf("OPTIONS: niveau de détail %d\n", level);
}

// FAR à NEAR : distance de vue (SCRenderer::max_view_distance, [Game] max_view_distance).
void SCFlightOptions::onHazing(int box) {
    Renderer.max_view_distance = HAZING_DISTANCES[box];
    Renderer.resetCameraPerspective();
    config.setInt("Game", "max_view_distance", HAZING_DISTANCES[box]);
    this->refreshDetail();
    printf("OPTIONS: distance de vue %d m\n", HAZING_DISTANCES[box]);
}
