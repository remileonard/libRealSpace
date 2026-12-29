#pragma once

#include "../commons/IFFSaxLexer.h"
#include "RSFont.h"
#include "RSImageSet.h"

enum PlaqueFontSize {
    tiny,
    wide
};

typedef struct PLaqueFont {
    PlaqueFontSize size;
    RSFont *font;
} PLaqueFont;

class RSPlaque {
private:
    PLaqueFont *tmp_font{nullptr};
    std::vector<uint8_t *> buffers;
    std::vector<PakArchive *> archives;
    uint8_t *newBuffer(size_t size);
    PakArchive *newArchive();
    
    void parsePLAQ(uint8_t *data, size_t size);
    void parsePLAQ_FONT(uint8_t *data, size_t size);
    void parsePLAQ_FONT_WIDE(uint8_t *data, size_t size);
    void parsePLAQ_FONT_TINY(uint8_t *data, size_t size);
    void parsePLAQ_FONT_SHAP(uint8_t *data, size_t size);
    void parsePLAQ_SHAP(uint8_t *data, size_t size);
    void parsePLAQ_INFO(uint8_t *data, size_t size);
    
public:
    ~RSPlaque();
    std::vector<PLaqueFont> fonts;
    RSImageSet shapes;
    int16_t top{186};
    int16_t margin_x{2};
    int16_t margin_y{2};
    RSFont *fontOfSize(PlaqueFontSize size);
    void InitFromRAM(uint8_t *data, size_t size);
};