//
//  WOGCredit.h
//  libRealSpace
//
//  Générique de Wings of Glory (creditsScreen de CREDITS.CPP) : les pages de MYCREDIT.IFF avec le morceau 4, après
//  l'animation du titre (WOGTitleShot). Échap le quitte.

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGCreditsParser.h"

class WOGCredit : public SCCredit {
public:
    WOGCredit();
    ~WOGCredit();
    void init(void) override;
    void runFrame(void) override;
    // dernière image du titre : la première ligne du générique s'écrit dessus
    void setTitleImage(FrameBuffer *image, const VGAPalette &colors);

protected:
    enum class PageStep {
        ACTIONS,
        BLACK,
        LAST_PAGE
    };
    static constexpr uint8_t CREDITS_TUNE = 4;
    static constexpr uint32_t BLACK_TICKS = 10;
    static constexpr uint32_t PAGE_SWEEPS = 1;
    static constexpr uint32_t END_SWEEPS = 2;
    static constexpr uint32_t SWEEPS_PER_SECOND = 70;
    static constexpr int ARCHIVE_COUNT = 2;
    static constexpr int LETTER_GAP = 1;
    static constexpr int SPACE_WIDTH = 6;

    WOGCreditsParser pages;
    std::vector<RSFont *> fonts;
    PakArchive shapes[ARCHIVE_COUNT];
    PakArchive palettes[ARCHIVE_COUNT];
    FrameBuffer *canvas{ nullptr };
    FrameBuffer *page{ nullptr };
    FrameBuffer *picture{ nullptr };
    VGAPalette page_palette;
    PageStep page_step{ PageStep::ACTIONS };
    size_t next_action_index{ 0 };
    uint64_t wait_start{ 0 };
    uint32_t wait_ticks{ 0 };
    uint32_t sweeps_per_level{ PAGE_SWEEPS };
    std::vector<uint8_t> fade_origin;
    uint64_t fade_ticks{ 0 };

    void begin(void) override;
    bool checkSkip(void) override;
    void startFade(const std::vector<uint8_t> &target, Phase next) override;
    bool stepFade(void) override;
    void scrollStep(void) override;
    void drawScroll(FrameBuffer *fb) override;

    static std::vector<uint8_t> gameColors(const VGAPalette &colors);
    void loadPak(PakArchive &archive, const std::string &name);
    void setWait(uint32_t ticks);
    bool waitExpired(void);
    void runActions(void);
    void showPage(void);
    void drawPicture(const WOGCreditsAction &action);
    void print(FrameBuffer *target, const WOGCreditsAction &action);
};
