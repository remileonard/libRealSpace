#pragma once
//
//  SCGameFlow.h
//  libRealSpace
//
//  Created by Rémi LEONARD on 19/08/2024.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//
#ifndef __libRealSpace__SCGameFow__
#define __libRealSpace__SCGameFow__

#include "precomp.h"
#include <queue>




/**
 * SCGameFlow is a class that manages the game flow of the game.
 *
 * It contains a RSGameFlow object which parses the game flow data from a PAK file.
 * It also contains a RSOption object which parses the options from a PAK file.
 * It contains a PakArchive object which stores the shapes and palettes of the game.
 * It contains a vector of background objects which stores the backgrounds of the game.
 * It contains a pointer to a uint8_t array which stores the raw palette of the game.
 * It contains a pointer to a uint8_t array which stores the palette of the game.
 * It contains a map of uint8_t to animatedSprites objects which stores the sprites of the game.
 * It contains a uint8_t variable which stores the ID of the current mission.
 * It contains a uint8_t variable which stores the ID of the current scenario.
 * It contains a uint8_t variable which stores the ID of the next mission.
 * It contains a int variable which stores the current frame rate of the game.
 * It contains a uint8_t variable which stores the ID of the current sprite.
 * It contains a uint8_t variable which stores the ID of the current option.
 * It contains a uint8_t variable which stores an unknown value.
 * It contains a pointer to a char array which stores the name of the mission to fly.
 * It contains a pointer to a vector of EFCT objects which stores the effects of the game.
 * It contains a pointer to a vector of SCZone objects which stores the zones of the game.
 *
 * It contains a queue of SCConvPlayer objects which stores the conversations of the game.
 * It contains a queue of SCShot objects which stores the cutscenes of the game.
 * It contains a queue of SCStrike objects which stores the strikes of the game.
 *
 * It has a constructor which initializes the object.
 * It has a destructor which deletes the object.
 * It has a Init method which initializes the object.
 * It has a createMiss method which creates a new mission.
 * It has a RunFrame method which runs the game frame.
 * It has a renderMenu method which renders the menu of the game.
 * It has a clicked method which handles the clicking of a sprite.
 * It has a runEffect method which runs the effects of the game.
 * It has a checkKeyboard method which checks the keyboard for input.
 * It has a CheckZones method which checks the zones of the game.
 * It has a createScen method which creates a new scenario.
 * It has a getShape method which gets a shape from the PakArchive.
 */
class SCGameFlow : public IActivity, public Creatable<SCGameFlow> {
    // the debug windows of r4_debugger, the same for every game
    friend class R4DebugFlow;

public:
    SCGameFlow();
    ~SCGameFlow();

    // Archives, chemins et données de Strike Commander, lus pendant l'écran de chargement
    static void loadData(Loader *loader, bool floppy);

    virtual void init();
    void InitFromGameState();
    inline static std::string gensave_filename{"scgsave.tmp"};
    inline static std::string save_extension{".SAV"};
    bool mission_script_running{false};
    virtual void autoSave(void);
    void createMiss();
    void loadMiss();
    void runFrame(void);
    void checkKeyboard(void);
    std::string gameflow_file;
protected:
    SCState &GameState = SCState::getInstance();
    RSGameFlow gameFlowParser;
    RSOption optionParser;
    SCEN *sceneOpts;
    int extcpt{0};
    Keyboard *m_keyboard{nullptr};
    PakArchive optShps;
    PakArchive optPals;
    std::vector<background *> layers;
    uint8_t *rawPalette;
    uint8_t *forPalette;
    uint8_t current_miss;
    uint8_t current_scen;
    uint8_t next_miss;
    int fps;
    uint8_t currentSpriteId{0};
    uint16_t currentOptCode;
    uint8_t requ;
    char *missionToFly;
    std::vector<EFCT *> *efect;
    std::vector<SCZone *> *zones;

    // Plans, cartes, cinematiques et conversations, joues dans l'ordre du script (Gameflow_RunScriptPairs_36CF).
    std::queue<IActivity *> pending_activities;
    // Le vol part a la fin du script (Gameflow_MainLoop_3D2E, etat 1).
    std::queue<SCStrike *> fly_mission;
    // Etat des tests du script suspendu, garde jusqu'a sa reprise.
    static constexpr int MAX_IF_DEPTH = 10;
    bool script_execute[MAX_IF_DEPTH]{};
    bool script_else_seen[MAX_IF_DEPTH]{};
    int script_if_depth{ 0 };

    RLEShape *test_shape{nullptr};
    SCScene *scen{nullptr};
    std::vector<SCScene *> retired_scenes;
    std::vector<SCZone *> no_zones;
    int scene_count{0};
    void retireScene();
    void releaseRetiredScenes();
    void clearSceneZones();
    SCFileRequester *frequest{nullptr};
    bool isGameOver{false};
    bool mission_report_pending{false};
    // WEAPON_LOADOUT : le script attend la sortie de l'écran d'armement (loadoutExit).
    bool script_waiting{ false };
    // Le script s'arrête après l'instruction en cours (commandes de Pacific Strike : PLAY_SCENE, RETURN_TO_MENU…).
    bool script_stopped{ false };
    bool player_loadout_pending{false};
    uint8_t weapon_loadout_id{ 255 };
    virtual void applyMissionReport(void);
    virtual void chargeFlightCosts(void);
    void setMusic(uint8_t track);
    void clicked(std::vector<EFCT *> *script, uint8_t id);
    virtual void loadGame(std::string filename);
    virtual void saveGame(std::string filename);
    void returnFromScene(std::vector<EFCT *> *script, uint8_t id);
    void loadoutExit(bool fly);
    virtual void runEffect();
    void runEffectAfterLoad();
    void restartMusicAfterLoad(void);
    // Instructions du script : numéro de commande → fonction (initInstructions). Chaque fonction lit et modifie l'état
    // des tests (script_execute, script_else_seen, script_if_depth) : un test ouvre un niveau, une commande n'agit que
    // si scriptExecuting().
    std::map<uint8_t, std::function<void(EFCT *)>> instructions;
    virtual void initInstructions();
    bool scriptExecuting();
    void openTest(bool result, const char *name);
    virtual void opConv(EFCT *instruction);
    virtual void opScen(EFCT *instruction);
    virtual void opPlayMidgame(EFCT *instruction);
    virtual void opFlym2(EFCT *instruction);
    virtual void opNop(EFCT *instruction);
    virtual void opSelectMissionAlt(EFCT *instruction);
    virtual void opSetFlagTrue(EFCT *instruction);
    virtual void opSetFlagFalse(EFCT *instruction);
    virtual void opShot(EFCT *instruction);
    virtual void opIfNotFlag(EFCT *instruction);
    virtual void opIfFlag(EFCT *instruction);
    virtual void opFlym(EFCT *instruction);
    virtual void opMis2(EFCT *instruction);
    virtual void opStartFlight(EFCT *instruction);
    virtual void opGo(EFCT *instruction);
    virtual void opSaveGame(EFCT *instruction);
    virtual void opLoadGame(EFCT *instruction);
    virtual void opShowMap(EFCT *instruction);
    virtual void opLookAtKillboard(EFCT *instruction);
    virtual void opMissAccepted(EFCT *instruction);
    virtual void opMissRejected(EFCT *instruction);
    virtual void opWeaponLoadout(EFCT *instruction);
    virtual void opViewCatalog(EFCT *instruction);
    virtual void opSetMusic(EFCT *instruction);
    virtual void opLookAtLedger(EFCT *instruction);
    virtual void opShowKillMarks(EFCT *instruction);
    virtual void opRemovePilot(EFCT *instruction);
    virtual void opIfTrue(EFCT *instruction);
    virtual void opCheckBalance(EFCT *instruction);
    virtual void opElse(EFCT *instruction);
    virtual void opEndif(EFCT *instruction);
    virtual void opIfMissSuccess(EFCT *instruction);
    virtual void opOrGroup(EFCT *instruction);
    virtual void opApplyChange(EFCT *instruction);
    virtual void opIfPlanesLost(EFCT *instruction);
    virtual void opPlanesLostConv(EFCT *instruction);
    virtual void opIfLastMissSuccess(EFCT *instruction);
    virtual void opTuneModifier(EFCT *instruction);
    virtual void opIfResult4(EFCT *instruction);
    virtual void opIfResult5(EFCT *instruction);
    virtual void opIfResult6(EFCT *instruction);
    virtual void opIfLoadedFlag(EFCT *instruction);
    virtual SCZone *CheckZones(void);
    virtual void createScen();
    virtual void playMapShot(std::vector<MAP_POINT *> *points, float speed);
    virtual void flyMission(uint8_t missionid);
    virtual void playShot(uint8_t shotId);
    virtual void playConv(uint16_t convId);
    virtual void playMidGame(uint8_t midGameId);
    virtual void playCredits(bool the_end_only, bool wait_music_end = false);
    virtual void playShowMap(uint8_t mapId);
    virtual void playEndMission();
    virtual bool playFlyMission(uint8_t flyMissionId);
    virtual bool playFlyMission2(uint8_t flyMissionId);
    virtual void lookAtLedger();
    virtual void lookAtKillBoard();
    virtual void viewCatalog();

    RSImageSet *getShape(uint8_t shpid);
    std::unordered_map<uint8_t, RSImageSet*> shape_cache;
};

#endif
