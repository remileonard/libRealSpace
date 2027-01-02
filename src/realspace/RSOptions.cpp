#include "../commons/IFFSaxLexer.h"
#include "RSOption.h"
#include <functional>
#include <unordered_map>
#include <string>

RSOption::RSOption() {
    this->mark.DATA = nullptr;
    this->tmpback = nullptr;
    this->tmpfore = nullptr;
    this->tmpscen = nullptr;
    this->tmpsprt = nullptr;
    this->tmpshot = nullptr;
}

RSOption::~RSOption() {
    for (auto &it : this->opts) {
        RSOption::deleteScene(it.second);
    }
    for (auto &it : this->estb) {
        RSOption::deleteShot(it.second);
    }
    if (this->mark.DATA != nullptr) {
        delete[] this->mark.DATA;
    }
}

void RSOption::deleteSprite(SPRT *sprite) {
    if (sprite == nullptr) {
        return;
    }
    delete sprite->label;
    delete sprite->zone;
    delete sprite->tune;
    delete sprite->quad;
    delete sprite->info;
    delete sprite->SEQU;
    delete sprite;
}

void RSOption::deleteScene(SCEN *scene) {
    if (scene == nullptr) {
        return;
    }
    delete scene->tune;
    if (scene->background != nullptr) {
        delete scene->background->palette;
        for (auto image : scene->background->images) {
            delete image;
        }
        delete scene->background;
    }
    if (scene->foreground != nullptr) {
        delete scene->foreground->palette;
        for (auto &sprite : scene->foreground->sprites) {
            RSOption::deleteSprite(sprite.second);
        }
        delete scene->foreground;
    }
    for (auto shape : scene->extr) {
        delete shape;
    }
    delete scene;
}

void RSOption::deleteShot(SHOT *shot) {
    if (shot == nullptr) {
        return;
    }
    for (auto image : shot->images) {
        delete image;
    }
    for (auto palette : shot->palettes) {
        delete palette;
    }
    delete shot;
}

void RSOption::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["OPTS"] = std::bind(&RSOption::parseOPTS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ESTB"] = std::bind(&RSOption::parseETSB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MARK"] = std::bind(&RSOption::parseMARK, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSOption::parseOPTS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    handlers["SCEN"] = std::bind(&RSOption::parseOPTS_SCEN, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}

void RSOption::parseOPTS_SCEN(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    this->tmpscen = new SCEN();

    handlers["INFO"] = std::bind(&RSOption::parseOPTS_SCEN_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["COLR"] = std::bind(&RSOption::parseOPTS_SCEN_COLR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TUNE"] = std::bind(&RSOption::parseOPTS_SCEN_TUNE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["BACK"] = std::bind(&RSOption::parseOPTS_SCEN_BACK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FORE"] = std::bind(&RSOption::parseOPTS_SCEN_FORE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXTR"] = std::bind(&RSOption::parseOPTS_SCEN_EXTR, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
    this->opts[this->tmpscen->infos.ID] = this->tmpscen;
}

void RSOption::parseOPTS_SCEN_INFO(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->tmpscen->infos.ID = stream.ReadByte();
    this->tmpscen->infos.UNKOWN = stream.ReadByte();
}

void RSOption::parseOPTS_SCEN_COLR(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->tmpscen->colr.UNKOWN_1 = stream.ReadByte();
    this->tmpscen->colr.UNKOWN_2 = stream.ReadByte();
}

void RSOption::parseOPTS_SCEN_TUNE(uint8_t *data, size_t size) {
    TUNE *tmptune = new TUNE();
    ByteStream stream(data, size);
    tmptune->ID = stream.ReadByte();
    tmptune->UNKOWN = stream.ReadByte();
    this->tmpscen->tune = tmptune;
}

void RSOption::parseOPTS_SCEN_BACK(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    this->tmpback = new BACK();
    handlers["PALT"] =
        std::bind(&RSOption::parseOPTS_SCEN_BACK_PALT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] =
        std::bind(&RSOption::parseOPTS_SCEN_BACK_SHAPE, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->tmpscen->background = this->tmpback;
}

void RSOption::parseOPTS_SCEN_BACK_PALT(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    PALT *palt = new PALT();
    palt->ID = data[0];
    palt->UNKOWN = 0;
    if (size > 1) {
        palt->UNKOWN = data[1];
    }
    this->tmpback->palette = palt;
}

void RSOption::parseOPTS_SCEN_BACK_SHAPE(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    BACK_SHAP *shps = new BACK_SHAP();
    shps->ID = data[0];
    if (size > 1) {
        shps->UNKOWN_1 = data[1];
    }
    this->tmpback->images.push_back(shps);
}

void RSOption::parseOPTS_SCEN_FORE(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmpfore = new FORE();

    handlers["PALT"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_PALT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SPRT"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->tmpscen->foreground = this->tmpfore;
}

void RSOption::parseOPTS_SCEN_FORE_PALT(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    PALT *palette = new PALT();
    palette->ID = data[0];
    palette->UNKOWN = 0;
    if (size > 1) {
        palette->UNKOWN = data[1];
    }
    this->tmpfore->palette = palette;
}

void RSOption::parseOPTS_SCEN_FORE_SPRT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    handlers["SHAP"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LABL"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_LABL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["RECT"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_RECT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TUNE"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_TUNE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SEQU"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SEQU, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INFO"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CLCK"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_CLCK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FLAG"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_FLAG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["QUAD"] =
        std::bind(&RSOption::parseOPTS_SCEN_FORE_SPRT_QUAD, this, std::placeholders::_1, std::placeholders::_2);
    this->tmpsprt = new SPRT();
    this->tmpsprt->CLCK = 0;
    lexer.InitFromRAM(data, size, handlers);
    this->tmpfore->sprites[this->tmpsprt->sprite.GID] = this->tmpsprt;
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_TUNE(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    TUNE *tune = new TUNE();
    tune->ID = data[0]; 
    if (size > 1) {
        tune->UNKOWN = data[1];
    }
    this->tmpsprt->tune = tune;
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_SHAP(uint8_t *data, size_t size) {
    if (size < 2)
        return;
    this->tmpsprt->sprite.GID = data[0];
    this->tmpsprt->sprite.SHP_ID = data[1];
    if (size > 3) {
        this->tmpsprt->sprite.UNKOWN_1 = data[2];
    }
    if (size > 4) {
        this->tmpsprt->sprite.UNKOWN_2 = data[3];
    }
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_CLCK(uint8_t *data, size_t size) { 
    this->tmpsprt->CLCK = 1;
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_FLAG(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->tmpsprt->FLAG = stream.ReadByte();
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_QUAD(uint8_t *data, size_t size) {
    if (size < 16) {
        return;
    }
    ByteStream reader(data, size);
    QUAD *quad = new QUAD();
    quad->xa1 = reader.ReadUShort();
    quad->ya1 = reader.ReadUShort();
    quad->xb2 = reader.ReadUShort();
    quad->yb2 = reader.ReadUShort();
    quad->xa2 = reader.ReadUShort();
    quad->ya2 = reader.ReadUShort();
    quad->xb1 = reader.ReadUShort();
    quad->yb1 = reader.ReadUShort();

    quad->xa1 = quad->xa1 == 0 ? 1 : quad->xa1;
    quad->ya1 = quad->ya1 == 200 ? 199 : quad->ya1;
    quad->xa2 = quad->xa2 == 0 ? 1 : quad->xa2;
    quad->ya2 = quad->ya2 == 200 ? 199 : quad->ya2;
    quad->xb1 = quad->xb1 == 0 ? 1 : quad->xb1;
    quad->yb1 = quad->yb1 == 200 ? 199 : quad->yb1;
    quad->xb2 = quad->xb2 == 0 ? 1 : quad->xb2;
    quad->yb2 = quad->yb2 == 200 ? 199 : quad->yb2;

    this->tmpsprt->quad = quad;
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_INFO(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    SPRT_INFO *info = new SPRT_INFO();
    info->ID = data[0];
    if (size > 1) {
        info->UNKOWN_1 = data[1];
    }
    if (size > 2) {
        info->UNKOWN_2 = data[2];
    }
    if (size > 3) {
        info->UNKOWN_3 = data[3];
    }
    this->tmpsprt->info = info;
}

void RSOption::parseOPTS_SCEN_FORE_SEQU(uint8_t *data, size_t size) {
    if (size > 0) {
        this->tmpsprt->SEQU = new std::vector<uint8_t>();
        for (int i = 0; i < size; i++) {
            if (data[i] != 0) {
                this->tmpsprt->SEQU->push_back(data[i]);
            }
        }
        ByteStream stream(data, size);
        for (size_t i = 0; i < size / 2; i++) {
            this->tmpsprt->full_sequence.push_back(static_cast<uint8_t>(stream.ReadUShort()));
        }
    }
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_RECT(uint8_t *data, size_t size) {
    if (size < 8) {
        return;
    }
    OPTION_RECT *zone = new OPTION_RECT();
    ByteStream reader(data, size);
    zone->X1 = reader.ReadUShort();
    zone->Y1 = reader.ReadUShort();
    zone->X2 = reader.ReadUShort();
    zone->Y2 = reader.ReadUShort();

    this->tmpsprt->zone = zone;
}

void RSOption::parseOPTS_SCEN_FORE_SPRT_LABL(uint8_t *data, size_t size) {
    if (size < 1)
        return;
    char *label = new char[size + 1];
    memcpy(label, data, size);
    label[size] = '\0';
    this->tmpsprt->label = new std::string(label);
    delete[] label;
}

void RSOption::parseETSB(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    handlers["SHOT"] = std::bind(&RSOption::parseETSB_SHOT, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSOption::parseETSB_SHOT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSOption::parseETSB_SHOT_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHPS"] = std::bind(&RSOption::parseETSB_SHOT_SHPS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["PALS"] = std::bind(&RSOption::parseETSB_SHOT_PALS, this, std::placeholders::_1, std::placeholders::_2);
    this->tmpshot = new SHOT();
    lexer.InitFromRAM(data, size, handlers);
    this->estb[tmpshot->infos.ID] = tmpshot;
}

void RSOption::parseETSB_SHOT_INFO(uint8_t *data, size_t size) {
    if (size < 1)
        return;

    this->tmpshot->infos.ID = data[0];
    if (size > 1) {
        this->tmpshot->infos.UNKOWN = data[1];
    }
}

void RSOption::parseETSB_SHOT_SHPS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["SHAP"] =
        std::bind(&RSOption::parseETSB_SHOT_SHPS_SHAPE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MOBL"] =
        std::bind(&RSOption::parseETSB_SHOT_SHPS_MOBL, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSOption::parseETSB_SHOT_SHPS_SHAPE(uint8_t *data, size_t size) {
    if (size < 6)
        return;
    SHPS *shps = new SHPS();
    shps->type = 1;
    shps->OptshapeID = *data++;
    shps->UNKOWN = *data++;
    shps->x1 = *data++;
    shps->y1 = *data++;
    shps->x2 = *data++;
    shps->y2 = *data;
    this->tmpshot->images.push_back(shps);
}

void RSOption::parseETSB_SHOT_SHPS_MOBL(uint8_t *data, size_t size) {
    if (size < 6)
        return;
    SHPS *shps = new SHPS();
    shps->type = 2;
    shps->OptshapeID = *data++;
    shps->UNKOWN = *data++;
    shps->x1 = *data++;
    shps->y1 = *data++;
    shps->x2 = *data++;
    shps->y2 = *data;
    this->tmpshot->images.push_back(shps);
}

void RSOption::parseETSB_SHOT_PALS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["PALT"] =
        std::bind(&RSOption::parseETSB_SHOT_PALS_PALT, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSOption::parseETSB_SHOT_PALS_PALT(uint8_t *data, size_t size) {
    if (size < 2)
        return;
    PALT *pal = new PALT();
    pal->ID = *data++;
    pal->UNKOWN = *data;
    this->tmpshot->palettes.push_back(pal);
}

void RSOption::parseMARK(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    // handlers["SHOT"] = std::bind(&RSOption::parseSHOT, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSOption::parseOPTS_SCEN_EXTR(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    handlers["SHAP"] = std::bind(&RSOption::parseOPTS_SCEN_EXTR_SHAP, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSOption::parseOPTS_SCEN_EXTR_SHAP(uint8_t* data, size_t size) {
    if (size < 2)
        return;
    EXTR_SHAP *shap = new EXTR_SHAP();
    shap->EXTR_ID = *data++;
    shap->SHAPE_ID = *data;
    this->tmpscen->extr.push_back(shap);
}