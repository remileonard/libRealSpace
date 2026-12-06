//
//  R4DebugGame.h
//  libRealSpace
//
//  The engine of r4_debugger, as DebugGame for the legacy debugger: it starts on R4DebugHome, and the menu File asks it for an
//  activity of a game. The activity is started at the start of the next frame, out of the drawing of the menu. A new game is
//  loaded as its executable loads it (neosc_r4, neops_r4, neowog_r4): all the activities are closed, the mixer and the renderer
//  are made again (they keep the music, the palette and the textures of a game), the archives, the fonts, the conversations,
//  the sounds and the cursor of the game are read, its types of flight, conversation and game
//  flow are registered, and a new R4DebugHome is put at the bottom of the stack.
//
#pragma once

#include "../../strike_commander/precomp.h"

#include <string>

class R4DebugGame : public GameEngine {
public:
    enum class Game {
        NONE,
        STRIKE_COMMANDER,
        TACTICAL_OPERATIONS,
        PACIFIC_STRIKE,
        WINGS_OF_GLORY
    };
    enum class Launch {
        NONE,
        HOME,
        MISSION,
        GAMEFLOW,
        OBJECT_VIEWER,
        SOUND_PLAYER
    };

    R4DebugGame();
    ~R4DebugGame();
    // GameEngine::init without the renderer, made and initialized with the palette of each game by loadGame
    void init(void) override;
    void run(void) override;
    // the activity of a game started at the next frame
    void request(Launch launch, Game game);
    // the activity started at the next frame, with the game loaded now
    void request(Launch launch);
    Game game() const;
    static const char *gameName(Game game);
    // the games in the order of the menus and of the lists of the tools
    static Game gameAt(int index);
    static int gameIndex(Game game);
    static const int GAME_COUNT = 4;
    // loads the archives and the managers of the game, when it is not the one loaded
    void loadGame(Game game);
    // R4DebugGame when the engine of the program is one, else null
    static R4DebugGame *current();

private:
    void launchPending();
    void closeActivities();
    void loadStrikeCommander();
    void loadTacticalOperations();
    void loadPacificStrike();
    void loadWingsOfGlory();
    void setPaths(const std::string &gameflow, const std::string &options, const std::string &conv_data, const std::string &convpak, const std::string &navmap);
    void resetState();
    void startMission();
    void startGameflow();

    Launch pending_{ Launch::NONE };
    Game pending_game_{ Game::NONE };
    Game game_{ Game::NONE };
};
