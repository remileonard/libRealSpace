//
//  WOGCredit.h
//  libRealSpace
//
//  Générique de Wings of Glory (creditsScreen de CREDITS.CPP) : animation du titre (MIDGAM02.PAK), puis les pages de
//  MYCREDIT.IFF avec le morceau 4. Échap le quitte.

#pragma once
#include "WOGCreditsParser.h"
#include "WOGShot.h"

class WOGCredit : public WOGShot {
public:
    WOGCredit();
    ~WOGCredit() override;
    void init() override;
    void runFrame(void) override;

protected:
    void checkKeyboard(void) override;
    void finish(void) override;

private:
    enum class Phase {
        TITLE,
        TITLE_HOLD,
        ACTIONS,
        PAGE_FADE_OUT,
        PAGE_BLACK,
        PAGE_FADE_IN,
        LAST_PAGE,
        LAST_FADE
    };
    static constexpr uint8_t TITLE_TUNE = 12;
    static constexpr uint8_t CREDITS_TUNE = 4;
    static constexpr size_t TITLE_SUITES = 5;
    static constexpr uint32_t TITLE_TICKS_PER_IMAGE = 4;
    static constexpr uint32_t TITLE_HOLD_TICKS = 200;
    static constexpr uint32_t BLACK_TICKS = 10;
    static constexpr uint32_t PAGE_SWEEPS = 1;
    static constexpr uint32_t END_SWEEPS = 2;
    static constexpr int ARCHIVE_COUNT = 2;
    static constexpr int LETTER_GAP = 1;
    static constexpr int SPACE_WIDTH = 6;

    WOGCreditsParser credits;
    std::vector<RSFont *> fonts;
    PakArchive shapes[ARCHIVE_COUNT];
    PakArchive palettes[ARCHIVE_COUNT];
    FrameBuffer *page{ nullptr };
    FrameBuffer *picture{ nullptr };
    VGAPalette page_palette;
    Phase phase{ Phase::TITLE };
    size_t next_action_index{ 0 };
    uint32_t wait_start{ 0 };
    uint32_t wait_ticks{ 0 };

    static uint32_t now(void);
    void loadPak(PakArchive &archive, const std::string &name);
    void setWait(uint32_t ticks);
    bool waitExpired(void);
    void startPages(void);
    void runActions(void);
    void updatePages(void);
    void showPage(void);
    void drawPicture(const WOGCreditsAction &action);
    void print(FrameBuffer *target, const WOGCreditsAction &action);
};
