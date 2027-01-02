//
//  WOGShot.h
//  libRealSpace
//
//  Petites cinématiques de Wings of Glory (MIDGAM08, 09, 11, 12 et 13), lues dans les archives du jeu : suites d'images,
//  image tenue, fondus, morceau. strike_commander_re/analysis/wings/WOG_CINEMATIQUES.md.
//

#pragma once
#include "../strike_commander/precomp.h"

class WOGShot : public SCShot, public Creatable<WOGShot> {
public:
    using Creatable<WOGShot>::create;
    using Creatable<WOGShot>::registerType;

    WOGShot();
    ~WOGShot() override;
    void init() override;
    void loadArchive(const std::string &name);
    void loadPalette(size_t entry);
    void addImages(size_t entry);
    void setHeldImage(size_t entry, uint32_t ticks);
    void setTicksPerImage(uint32_t ticks);
    // durée de la dernière image des suites, quand il n'y a pas d'image tenue
    void setLastImageTicks(uint32_t ticks);
    void setTune(uint8_t tune);
    void setFadeIn(bool fade);
    void setFadeOut(bool fade);
    void setSweepsPerLevel(uint32_t sweeps);
    // appelée à la fin, sauf si le joueur a quitté avec Échap
    void setNext(std::function<void()> action);
    static constexpr uint8_t NO_TUNE = 255;
    void runFrame(void) override;

protected:
    enum class Step {
        IMAGES,
        FADE_IN,
        HOLD,
        FADE_OUT,
        TUNE_END
    };
    // Fondus d'origine : des balayages d'écran par niveau de couleur (64 niveaux), à 70 balayages par seconde
    static constexpr uint32_t SWEEPS_PER_SECOND = 70;

    FrameBuffer *screen{ nullptr };
    PakArchive archive;
    RSImageSet *held_image{ nullptr };
    VGAPalette black;
    Step step{ Step::IMAGES };
    size_t current_layer{ 0 };
    uint32_t ticks_per_image{ 6 };
    uint32_t hold_ticks{ 0 };
    uint32_t last_tick{ 0 };
    uint32_t fade_start{ 0 };
    uint32_t fade_duration{ 0 };
    uint8_t tune{ 0 };
    int images_shown{ 0 };
    bool started{ false };
    bool fade_in{ false };
    bool fade_out{ false };
    bool escaped{ false };
    uint32_t sweeps_per_level{ 2 };
    std::function<void()> next_action;

    void checkKeyboard(void) override;
    virtual void onImageShown(size_t layer, size_t image);
    virtual void finish(void);
    void startTune(void);
    void nextImage(uint32_t tick);
    void beginFade(Step fade);
    float fadeProgress(void);
    void update(void);
    void present(void);
};

// Animation du titre (MIDGAM02) avant le générique : cinq suites, la dernière image reste affichée. Échap quitte tout.
class WOGTitleShot : public WOGShot {
public:
    void init() override;
    FrameBuffer *getScreen(void);

protected:
    static constexpr uint8_t TITLE_TUNE = 12;
    static constexpr size_t TITLE_SUITES = 5;
    static constexpr uint32_t TITLE_TICKS_PER_IMAGE = 4;
    static constexpr uint32_t TITLE_HOLD_TICKS = 200;

    void checkKeyboard(void) override;
};

// Départ de l'avion (MIDGAM11) : les suites de la variante, deux bruits de moteur, puis la plaque de l'avion.
class WOGDepartureShot : public WOGShot, public Creatable<WOGDepartureShot> {
public:
    using Creatable<WOGDepartureShot>::create;
    using Creatable<WOGDepartureShot>::registerType;

    ~WOGDepartureShot() override;
    void setVariant(int variant);

protected:
    static constexpr int SOUND_CHANNEL = 6;
    static constexpr size_t SOUND_BANK = 10;
    static constexpr size_t START_LAYER = 1;
    static constexpr size_t START_IMAGE = 7;
    static constexpr int PLAQUE_X = 82;
    static constexpr int PLAQUE_Y = 171;

    MemSound *start_sound{ nullptr };
    MemSound *loop_sound{ nullptr };
    RSImageSet *plaques{ nullptr };
    size_t plaque{ 0 };
    bool loop_started{ false };

    void onImageShown(size_t layer, size_t image) override;
    void finish(void) override;
    void addSuites(size_t first, size_t count, size_t plaque_number);
    void loadSounds(void);
    void loadPlaques(void);
    static void release(MemSound *sound);
};
