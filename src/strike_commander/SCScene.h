#pragma once
#include "precomp.h"
/**
 * background is a structure used to store information about a background.
 *
 * - img: a pointer to a RSImageSet, which is a collection of images that can be used for animation.
 * - frameCounter: a variable that keeps track of the current frame of the animation.
 */
struct background {
    RSImageSet *img{nullptr};
    uint8_t frameCounter{0};
};

class SCScene {
protected:
    std::vector<EFCT *> *efect;
    std::vector<SCZone *> zones;
    std::vector<SCZone *> retired_zones;
    void retireZones(std::vector<SCZone *> &list);
    void releaseRetiredZones();
    static void deleteZone(SCZone *zone);
    static void releaseImages(RSImageSet *images);
    GAMEFLOW_SCEN *gameflow_scene;
    RSImageSet *chk{nullptr};
    std::vector<background *> layers;
    uint8_t *rawPalette;
    uint8_t *forPalette;
    VGAPalette palette;
    PakArchive *optShps;
    PakArchive *optPals;
    RSImageSet *getShape(uint8_t shpid);
    SCZone *createZone(SPRT *sprts, uint8_t sprtId);
    int fps{12};
    bool music{true};
    int scene_id{0};
    int frame_counter{1000};
    int frame_animation{0};
    RSMixer &Mixer = RSMixer::getInstance();
    RSVGA &VGA = RSVGA::getInstance();
    SCState &GameState = SCState::getInstance();
    RSFontManager &FontManager = RSFontManager::getInstance();
    AssetManager &Assets = AssetManager::getInstance();
public:
    SCEN *sceneOpts;
    SCScene(PakArchive *optShps, PakArchive *optPals);
    virtual ~SCScene();
    void clearZones();
    void toggleMusic() { music = !music; };
    void stopMusic() { music = false; };
    virtual std::vector<SCZone *> *init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick);
    virtual void Render();
};

class WeaponLoadoutScene : public SCScene {
protected:
    // Sprite du départ en vol ; l'autre sortie (sprite du numéro de la scène) revient au déroulement.
    static const uint8_t FLY_SPRITE = 12;
    std::vector<SCZone *> extra_zones;
    std::function<void(bool fly)> onexit;
    void exitClicked(std::vector<EFCT *> *script, uint8_t id);
    SCZone *addExtraZone(uint8_t id);
    SCZone *addNoGfXZone(uint8_t id, std::string label, uint8_t weapon_type_shp_id);
    void addWeapon(std::vector<EFCT *> *script, uint8_t id);
    // Pose une paire de l'arme id sur les points d'emport (weapon_load_out[1] à [4]) ; propre à chaque avion.
    virtual void placeWeapon(uint8_t id);
    // Chargement par défaut : points d'emport first_hp à last_hp (0 à 3) et nombre maximum par côté de l'arme weapon
    // (numéro OPTEST) ; propre à chaque avion.
    virtual void loadoutRange(uint8_t weapon, int &first_hp, int &last_hp, int &max_per_side);
    void removeWeapon(std::vector<EFCT *> *script, uint8_t id);
    virtual void addSpriteZone(uint8_t sprite, std::function<void(std::vector<EFCT *> *, uint8_t)> action);
    void addWeaponZones(uint8_t weapon, const std::string &label, uint8_t extra_id, const std::vector<uint8_t> &pylon_ids);
    virtual void updateWeaponDisplay();

    std::vector<std::unordered_map<weapon_type_shp_id, std::vector<std::vector<uint8_t>>>> weapon_pylones = {
        std::unordered_map<weapon_type_shp_id, std::vector<std::vector<uint8_t>>>{
                                                                        {AIM9J, std::vector<std::vector<uint8_t>>{{4}, {117, 118}}},
                                                                        {AIM9M, std::vector<std::vector<uint8_t>>{{6}, {117, 118}}},
                                                                        },
        std::unordered_map<weapon_type_shp_id, std::vector<std::vector<uint8_t>>>{
                                                                        {AIM9J, std::vector<std::vector<uint8_t>>{{5}, {119, 120}}},
                                                                        {AIM9M, std::vector<std::vector<uint8_t>>{{7}, {119, 120}}},
                                                                        {AIM120, std::vector<std::vector<uint8_t>>{{1}, {119, 120}}},
                                                                        },
        std::unordered_map<weapon_type_shp_id, std::vector<std::vector<uint8_t>>>{
                                                                        {AIM9J, std::vector<std::vector<uint8_t>>{{40}, {121, 122}}},
                                                                        {AIM9M, std::vector<std::vector<uint8_t>>{{41}, {121, 122}}},
                                                                        {AIM120, std::vector<std::vector<uint8_t>>{{2, 3}, {121, 122}}},
                                                                        {DURANDAL, std::vector<std::vector<uint8_t>>{{14, 15, 16}, {121, 122}}},
                                                                        {MK20, std::vector<std::vector<uint8_t>>{{20, 21, 22}, {121, 122}}},
                                                                        {AGM65D, std::vector<std::vector<uint8_t>>{{8, 9, 10}, {121, 122}}},
                                                                        {MK82, std::vector<std::vector<uint8_t>>{{26, 27, 28}, {121, 122}}},
                                                                        {GBU15, std::vector<std::vector<uint8_t>>{{32}, {121, 122}}},
                                                                        {LAU3, std::vector<std::vector<uint8_t>>{{34, 35, 36}, {121, 122}}},
                                                                        },
        std::unordered_map<weapon_type_shp_id, std::vector<std::vector<uint8_t>>>{
                                                                        {DURANDAL, std::vector<std::vector<uint8_t>>{{17, 18, 19}, {123, 124}}},
                                                                        {MK20, std::vector<std::vector<uint8_t>>{{23, 24, 25}, {123, 124}}},
                                                                        {AGM65D, std::vector<std::vector<uint8_t>>{{11, 12, 13}, {123, 124}}},
                                                                        {MK82, std::vector<std::vector<uint8_t>>{{29, 30, 31}, {123, 124}}},
                                                                        {GBU15, std::vector<std::vector<uint8_t>>{{33}, {123, 124}}},
                                                                        {LAU3, std::vector<std::vector<uint8_t>>{{37, 38, 39}, {123, 124}}},
                                                                        }
    };

public:
    // Vrai pour l'écran d'armement de l'entraînement : la musique de la scène n'est pas lancée.
    bool keep_music{false};
    void Render() override;
    WeaponLoadoutScene(PakArchive *optShps, PakArchive *optPals) : SCScene(optShps, optPals) {};
    ~WeaponLoadoutScene() override;
    // onexit(true) : départ en vol ; onexit(false) : retour au déroulement.
    std::vector<SCZone *> *init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(bool fly)> onexit);
    void applyDefaultLoadout(const std::vector<LOAD *> &loads, uint8_t load_id);
};

class LedgerScene : public SCScene {
    RSFont *font;
    int page{0};
    bool turn_page_animation_playing{false};
    int turn_page_animation_frame{0};
    RSImageSet *turn_page_animation{nullptr};
    std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick;

public:
    LedgerScene(PakArchive *optShps, PakArchive *optPals) : SCScene(optShps, optPals) {};
    ~LedgerScene() override;
    std::vector<SCZone *> * init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) override;
    void CreateZones();
    void Render() override;
    void TurnPage(std::vector<EFCT *> *script, uint8_t sprite_id);
};
struct CatalogueShoppingCartItem {
    uint8_t id;
    uint8_t quantity;
    int price;
    Point2D position;
    int font_shape_id;
    std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick;
}; 

class CatalogueScene : public SCScene {
    std::unordered_map<uint8_t, std::vector<std::pair<uint8_t, std::function<void(std::vector<EFCT *> *script, uint8_t id)>>>> pages;
    std::unordered_map<uint8_t, CatalogueShoppingCartItem> shopping_cart;
    int current_page{0};
    RSFont *calcfont;
    RSImageSet *order_font{nullptr};
    void turnPageForward(std::vector<EFCT *> *script, uint8_t sprite_id);
    void turnPageBackward(std::vector<EFCT *> *script, uint8_t sprite_id);
    void orderItem(std::vector<EFCT *> *script, uint8_t sprite_id);
    void cancelItem(std::vector<EFCT *> *script, uint8_t sprite_id);
    void placeOrder(std::vector<EFCT *> *script, uint8_t sprite_id);
    std::vector<SCZone *> * UpdateZones();
    std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick;
    bool is_turning_page{false};
    int turning_page_sens{0};
    int turn_page_animation_frame{0};
    RSImageSet *turn_page_animation{nullptr};
public:
    CatalogueScene(PakArchive *optShps, PakArchive *optPals) : SCScene(optShps, optPals) {};
    ~CatalogueScene() override;
    std::vector<SCZone *> * init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick) override;
    void Render() override;
};

class KillBoardScene : public SCScene {
protected:
    RSFont *font;
    // tri du tableau : total des victoires, air et sol, décroissant
    static bool moreKills(const std::pair<uint8_t, std::unordered_map<uint8_t, int16_t>> &a, const std::pair<uint8_t, std::unordered_map<uint8_t, int16_t>> &b);
public:
    KillBoardScene(PakArchive *optShps, PakArchive *optPals) : SCScene(optShps, optPals) {};
    virtual std::vector<SCZone *> * init(GAMEFLOW_SCEN *gf, SCEN *sc_opts, std::function<void(std::vector<EFCT *> *script, uint8_t id)> onclick);
    void Render();
};
