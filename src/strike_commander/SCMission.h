#pragma once
#include "precomp.h"

struct SCAiPlane {
    SCPlane *plane{nullptr};
    SCPilot *pilot{nullptr};
    MISN_PART *object{nullptr};
    RSProf *ai{nullptr};
    std::string name;
};

struct SCMissionWaypoint {
    SPOT *spot{nullptr};
    std::string *message{nullptr};
    std::string *objective{nullptr};
};

struct RadioMessages {
    std::string message;
    MemSound *sound{nullptr};
};

// evenements du cycle radio (byte_6E4BC..6E4C7, word_722E8), decales au cycle suivant par RadioFlags_ShiftHistory_28F08
struct RadioEvents {
    bool player_hit_enemy{false};     // byte_6E4BC : une arme du joueur touche un avion ennemi
    bool player_hit_friend{false};    // byte_6E4BD : une arme du joueur touche un avion ami
    bool friend_killed{false};        // byte_6E4BE : objet detruit par son propre camp
    bool enemy_killed{false};         // byte_6E4BF : objet detruit par le camp adverse
    bool missile_at_player{false};    // byte_6E4C0 : une IA tire une arme autre que le canon sur le joueur
    bool enemy_air_active{false};     // byte_6E4C1 : un pilote ennemi a reflechi
    bool enemy_ground_active{false};  // byte_6E4C2 : une defense au sol ennemie cherche une cible
    bool player_struck{false};        // byte_6E4C3 : l'avion du joueur lui-meme (pas une arme) touche ou detruit un objet
    bool gun_kill{false};             // byte_6E4C4 : l'objet detruit l'a ete par un obus (categorie 13)
    bool player_fired{false};         // byte_6E4C7 : le joueur a tire
    SCMissionActors *killer{nullptr}; // word_722E8 : tireur du dernier objet detruit
};


class SCProg;
class SCCameraDirector;

class SCMission {
    
protected:
    MessageBus::SubscriptionId subscription_id{-1};
    std::string mission_name;
    std::unordered_map<std::string, RSEntity *> *obj_cache{nullptr};
    
    virtual RSProf * LoadProfile(std::string name);
    uint32_t last_time{0};
    uint32_t last_tick{0};
    uint32_t tick_counter{0};
    
    float ai_refresh_accumulator{0.0f};
    static constexpr float AI_REFRESH_INTERVAL = 1.0f / 25.0f;
    float music_accumulator{0.0f};
    static constexpr float MUSIC_UPDATE_INTERVAL = 16.0f / 25.0f;
    bool music_combat_happened{false};
    uint8_t music_enemy_flags{0};
    int music_resume_tune{-1};
    bool music_end_played{false};
    bool music_eject_requested{false};
    bool music_shot_down_requested{false};
    bool music_landing_requested{false};
    virtual void onMusicUpdate();
    // morceaux demandés une fois : éjection, avion détruit, atterrissage du joueur
    virtual void updatePlayerMusic();
    virtual void onActorDestroyed(SCMissionActors *actor);
    void musicPollEvents();
    void musicRequest(int tune, const char *reason);
    virtual uint8_t musicScanEnemies(SCMissionActors *excluded);
    virtual bool musicFallback();
    virtual bool musicIsPunctuation(int tune);
    float playerDamage();
    bool enemyOnPlayerSix();
    
    SCState &GameState = SCState::getInstance();
    AssetManager &Assets = AssetManager::getInstance();
    SCRenderer &Renderer = SCRenderer::getInstance();
    RSMixer &Mixer = RSMixer::getInstance();
    MessageBus &messageBus = MessageBus::getInstance();
    void onEvent(const EventMessage &event);
public:
    // vitesse minimale d'un avion qui commence la mission en vol : 150 noeuds, en m/s
    static constexpr float kMinAirSpeed = 150.0f / 1.944f;
    // virtuelle : WOGMission prend la vitesse de décrochage de l'avion (chunk JDYN)
    virtual float minAirSpeed(SCPlane *plane);
    virtual void startMusic();
    std::vector<SCMissionScene *> scenes;
    SCMissionScene *global_scene{nullptr};
    SCMissionScene *current_scene{nullptr};
    std::vector<SCMissionActors *> actors;
    std::vector<SCMissionActors *> enemies;
    std::vector<SCMissionActors *> friendlies;
    std::vector<SCMissionWaypoint *> waypoints;
    std::vector<SCExplosion *> explosions;
    std::unordered_map<uint16_t, int16_t> gameflow_registers;
    std::unordered_map<uint8_t, std::vector<uint8_t>> progs_traces;
    bool success{false};
    bool failure{false};
    bool mission_ended{false};
    uint8_t exit_code{ 0 };
    std::vector<SCMissionActors *> team;
    std::unordered_map<uint8_t, int16_t> stock_left;
    bool stock_taken{false};
    uint8_t current_area_id{0};
    SCMissionActors *player{nullptr};
    RSArea *area{nullptr};
    RSMission *mission{nullptr};
    RSIntel intel;
    SCMissionActors *player_tail_seen{nullptr};
    SCMissionActors *player_tail_threat{nullptr};  
    bool aa_missile_launched{false};               
    bool aa_missile_launched_last{false};          
    float ai_clock_stagger{0.0f};                  
    RadioEvents radio_events;           // cycle en cours
    RadioEvents radio_events_last;      // cycle precedent (byte_6E4C8..6E4D8, word_722EC)
    bool opening_chatter_said{false};   // byte_6E4BA : messages 11 et 12 deja dits dans la mission
    bool friend_kill_pending{false};    // byte_6E4BB : message 14 a dire apres un ami abattu par le joueur
    void noteDestroyed(SCMissionActors *victim, SCSimulatedObject *weapon, SCMissionActors *attacker);
    // décompte des victoires, commun à tous les jeux ; l'état du jeu les attribue ensuite à ses pilotes
    void countKill(SCMissionActors *victim);
    std::vector<PilotKills> teamKills();
    void onWeaponSpawned(SCSimulatedObject *weapon);
    void playOrUpdateEffect(SoundEffectIds id, const void *emitter, Vector3D position, bool loop = false, float gain = 1.0f);
    bool isEffectPlaying(SoundEffectIds id, const void *emitter);
    int vocKey(SoundEffectIds id);
    bool digitalChosen(SoundEffectIds id);
    // Gain des moteurs ([Sound] engine_volume, 0 à 128) ; avion dont on entend le moteur quand un seul est suivi (le plus proche
    // de la caméra) : sans placement dans l'espace (SDL_mixer) ou avec [Sound] engine_nearest_only.
    float engine_gain{1.0f};
    bool engine_nearest_only{false};
    SCPlane *engine_plane{nullptr};
    void updateEnginePlane();
    void loadEngineSettings();
    void playEffect(SoundEffectIds id, Vector3D position);
    void playEffect(SoundEffectIds id);
    void stopEffect(SoundEffectIds id, const void *emitter);
    void traceEffect(const char *kind, SoundEffectIds id, float distance, const char *played);
    bool digital_fx{false};
    bool synth_fx{true};
    bool speech_on{true};
    bool music_on{true};
    bool engine_on{true};
    bool effects_by_option{false};
    int music_wanted{-1};
    bool applyAudioOptions();
    bool isEngineAudible();
    bool isSynthMuted();
    void resumeMusic();
    // Vue du cockpit (avant, droite, gauche, arrière), tenue à jour par SCStrike : sons du joueur joués sans distance.
    bool cockpit_view{false};
    void onWeaponRemoved(SCSimulatedObject *weapon);
    std::vector<SCSimulatedObject *> removed_weapons;
    void keepRemovedWeapon(SCSimulatedObject *weapon);
    std::vector<SCExplosion *> finished_explosions;
    void removeFinishedExplosions();
    std::vector<RSEntity *> entities;
    RSEntity *ownEntity(RSEntity *entity);
    std::unordered_map<std::string, RSEntity *> decoy_entities;
    RSEntity *decoyEntity(const std::string &name);
    std::vector<RSProf *> profiles;
    std::vector<MISN_PART *> added_parts;
    template <class T> size_t release(std::vector<T *> &list) {
        size_t count = list.size();
        for (T *item : list) {
            delete item;
        }
        list.clear();
        return count;
    }
    RSWorld *world{nullptr};
    RSEntity *sun{nullptr};
    enum EnemyIntelligence {
        ENEMY_ACE = 0,
        ENEMY_VETERAN = 1,
        ENEMY_ROOKIE = 2
    };
    int32_t difficulty{ENEMY_ACE};
    SCSimulatedObject *launched_weapon{nullptr};
    SCMissionActors *player_victim{nullptr};
    bool player_hit{false};
    Vector3D player_victim_direction{0.0f, 0.0f, 0.0f};
    void applyDifficulty();
    bool easy_gun_hits{true};
    bool gun_round_by_round{true};
    bool tracer_glow{true};
    int gunRoundsPerTracer(RSEntity *shot);
    bool show_weapons{true};
    bool midair_collisions{true};
    static constexpr float CONTACT_DAMAGE = 10.0f;
    struct PlaneBox {
        std::string zone;
        Vector3D center{0.0f, 0.0f, 0.0f};
        Vector3D axes[3];
        float half[3]{0.0f, 0.0f, 0.0f};
    };
    std::vector<PlaneBox> planeBoxes(SCMissionActors *actor, Vector3D position);
    static bool boxesTouch(const PlaneBox &first, const PlaneBox &second);
    bool planesTouch(SCMissionActors *first, SCMissionActors *second, float seconds, std::string &first_zone, std::string &second_zone);
    virtual void checkMidairCollisions(float seconds);
    virtual bool usesComponentDamage() { return true; }
    virtual bool usesHitBoxes(SCSimulatedObject *weapon, SCMissionActors *victim);
    virtual bool usesBlast(SCSimulatedObject *weapon);
    virtual bool detonate(SCSimulatedObject *weapon, SCMissionActors *touched);
    virtual std::string selectHitZone(const std::vector<std::string> &zones);
    virtual bool usesZoneDamage(SCMissionActors *victim);
    virtual bool damageByZone(SCMissionActors *victim, SCSimulatedObject *weapon, int points);
    virtual int hitPoints(SCMissionActors *victim, SCSimulatedObject *weapon);
    std::unordered_map<std::string, RSEntity *> ejection_entities;
    std::vector<SCSimulatedObject *> ejected_pilots;
    RSEntity *ejectionEntity(std::string name);
    void ejectPilot(SCMissionActors *actor);
    SCCameraDirector *camera_director{nullptr};
    RSSound &sound = RSSound::getInstance();
    bool in_combat{false};
    std::vector<RadioMessages*> radio_messages;
    bool mission_over{false};
    bool mission_won{false};
    SCMission();
    SCMission(std::string mission_name, std::unordered_map<std::string, RSEntity *> *objCache);
    virtual ~SCMission();
    virtual void loadMission();
    void cleanup();
    virtual void update();
    virtual SCProg *createProg(SCMissionActors *actor, std::vector<PROG> prog, uint8_t prog_id);
    void executeProg(std::vector<PROG> *prog);
    uint8_t getAreaID(Vector3D position);
    virtual RSEntity *createEntity();
    SCMissionScene *findSceneAt(Vector3D position);
    void startScenes();
    virtual void placeRelativeToPlayer(SCMissionActors *actor);
    virtual float groundUnder(SCMissionActors *actor);
    // origine de la position d'un objet activé par un script : premier point de sa zone, sinon la zone
    virtual Vector3D activationOrigin(SCMissionActors *actor);
    virtual void createAiPlane(SCMissionActors *actor);
    virtual SCPilot *createPilot();
    virtual SCPlane *createPlane(MISN_PART *part);
    void createPlayer(SCMissionActors *actor);
    std::string cockpitFor(RSEntity *entity, const std::string &plane);
    virtual std::string cockpitFromTable(const std::string &plane);
    virtual void finishScenes();
    RSEntity * LoadEntity(std::string name);
    void setExitCode(uint8_t code, const char *reason);
    // avion du joueur arrêté au sol, appelée à chaque mise à jour tant que la mission n'a pas de code de sortie
    virtual void onPlayerLanded();
    void takeTeamWeaponsFromStock(bool take_from_stock);
    virtual MissionReport buildReport(const std::string &report_name);
    uint32_t tps{0};
    float scene_wait_timer{0.0f};
};


