//
//  WOGCreditsParser.h
//  libRealSpace
//
//  Générique de Wings of Glory, MIDGAMES\MYCREDIT.IFF (creditsScreen de CREDITS.CPP) : FORM CRED, polices (FONT / FNAM) et
//  actions des pages (ACTS / INFO).

#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "../commons/ByteStream.h"
#include "../commons/IFFSaxLexer.h"

struct WOGCreditsAction {
    enum Kind : uint8_t {
        SHOW_PAGE = 0,
        DRAW_PICTURE = 1,
        PRINT_ON_PAGE = 2,
        PRINT_ON_SCREEN = 3,
        WAIT = 4
    };
    Kind kind{ SHOW_PAGE };
    // SHOW_PAGE et WAIT : durée en tops de 1/60 s
    uint32_t ticks{ 0 };
    // DRAW_PICTURE : découpe, position, archives (0 conversations, 1 écrans), entrées et image
    int clip_left{ 0 };
    int clip_top{ 0 };
    int clip_right{ 0 };
    int clip_bottom{ 0 };
    int x{ 0 };
    int y{ 0 };
    int archive{ 0 };
    int shape{ 0 };
    int palette{ -1 };
    int image{ 0 };
    // PRINT_ON_PAGE et PRINT_ON_SCREEN : x et y sont ceux de la ligne de base
    uint8_t font{ 0 };
    bool centered{ false };
    std::string text;
};

class WOGCreditsParser {
public:
    static constexpr int NO_PALETTE = -1;
    std::vector<std::string> fonts;
    std::vector<WOGCreditsAction> actions;
    void InitFromRam(uint8_t *data, size_t size);

private:
    void parseCRED(uint8_t *data, size_t size);
    void parseCRED_FONT(uint8_t *data, size_t size);
    void parseCRED_FONT_FNAM(uint8_t *data, size_t size);
    void parseCRED_ACTS(uint8_t *data, size_t size);
    void parseCRED_ACTS_INFO(uint8_t *data, size_t size);
    void readPicture(ByteStream &stream, WOGCreditsAction &action);
    void readText(ByteStream &stream, WOGCreditsAction &action);
};
