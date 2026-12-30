#include "RSHud.h"

void RSHud::parseREAL(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["CHUD"] = std::bind(&RSHud::parseREAL_CHUD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["LARG"] = std::bind(&RSHud::parseREAL_CHUD_LARG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMAL"] = std::bind(&RSHud::parseREAL_CHUD_SMAL, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud = new CHUD();
    this->tmp_hud->type = 0;
    handlers["HINF"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HINF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ASPD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ASPD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ALTI"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ALTI, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LADD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HEAD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HEAD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["COLL"] = std::bind(&RSHud::parseREAL_CHUD_LARG_COLL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["STAL"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STAL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FUEL"] = std::bind(&RSHud::parseREAL_CHUD_LARG_FUEL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LCOS"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LCOS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TARG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TARG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MISD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_MISD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CIRC"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CIRC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CROS"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CROS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CCIP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCIP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CCRP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCRP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["STRF"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STRF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TTAG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->large_hud = this->tmp_hud;
}
void RSHud::parseREAL_CHUD_SMAL(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;

    this->tmp_hud = new CHUD();
    this->tmp_hud->type = 1;

    handlers["HINF"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HINF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ASPD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ASPD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ALTI"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ALTI, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LADD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HEAD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HEAD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["COLL"] = std::bind(&RSHud::parseREAL_CHUD_LARG_COLL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["STAL"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STAL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FUEL"] = std::bind(&RSHud::parseREAL_CHUD_LARG_FUEL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LCOS"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LCOS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TARG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TARG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MISD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_MISD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CIRC"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CIRC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CROS"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CROS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CCIP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCIP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CCRP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCRP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["STRF"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STRF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TTAG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->small_hud = this->tmp_hud;
}
void RSHud::parseREAL_CHUD_LARG_HINF(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->HINF = new SHINF();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HINF_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_HINF_INFO(uint8_t* data, size_t size){
    ByteStream stream;
    stream.Set(data, size);
    this->tmp_hud->HINF->color = stream.ReadShort();
    this->tmp_hud->HINF->center_x = stream.ReadShort();
    this->tmp_hud->HINF->center_y = stream.ReadShort();
    this->tmp_hud->HINF->left = stream.ReadShort();
    this->tmp_hud->HINF->top = stream.ReadShort();
    this->tmp_hud->HINF->right = stream.ReadShort();
    this->tmp_hud->HINF->bottom = stream.ReadShort();
    this->tmp_hud->HINF->font = stream.ReadString(8);
}
void RSHud::parseREAL_CHUD_LARG_ASPD(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->ASPD = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ASPD_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ASPD_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_ASPD_INFO(uint8_t* data, size_t size){
    ByteStream stream;
    stream.Set(data, size);
    tmp_hud->ASPD->x = stream.ReadShort();
    tmp_hud->ASPD->y = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->ASPD->step = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->ASPD->width = stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->ASPD->height = stream.ReadShort();
    for (int i=0; i<size; i++){
        this->tmp_hud->ASPD->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_ASPD_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->ASPD->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_ALTI(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->ALTI = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ALTI_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ALTI_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHP2"] = std::bind(&RSHud::parseREAL_CHUD_LARG_ALTI_SHP2, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_ALTI_INFO(uint8_t* data, size_t size){
    ByteStream stream;
    stream.Set(data, size);
    tmp_hud->ALTI->x = stream.ReadShort();
    tmp_hud->ALTI->y = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->ALTI->step = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->ALTI->width = stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->ALTI->height = stream.ReadShort();
    for (int i=0; i<size; i++){
        this->tmp_hud->ALTI->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_ALTI_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->ALTI->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_ALTI_SHP2(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->ALTI->SHP2 = shape;
}
void RSHud::parseREAL_CHUD_LARG_LADD(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->LADD = new SLADD();
    handlers["VECT"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD_VECT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LADD"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD_LADD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_LADD_VECT(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->LADD->VECT = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD_VECT_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD_VECT_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_LADD_VECT_INFO(uint8_t* data, size_t size){
    for (int i=0; i<size; i++){
        this->tmp_hud->LADD->VECT->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_LADD_VECT_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->LADD->VECT->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_LADD_LADD(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LADD_LADD_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_LADD_LADD_INFO(uint8_t* data, size_t size){
    ByteStream stream;
    stream.Set(data, size);
    this->tmp_hud->LADD->ladd_height = stream.ReadShort();
    this->tmp_hud->LADD->ladd_text_spacer = stream.ReadShort();
    this->tmp_hud->LADD->ladd_half_width = stream.ReadShort();
    this->tmp_hud->LADD->ladd_tick_height = stream.ReadShort();
    this->tmp_hud->LADD->ladd_space_in_line = stream.ReadShort();
    for (int i=0; i<size; i++){
        this->tmp_hud->LADD->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_HEAD(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->HEAD = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HEAD_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HEAD_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHP2"] = std::bind(&RSHud::parseREAL_CHUD_LARG_HEAD_SHP2, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_HEAD_INFO(uint8_t* data, size_t size){
    ByteStream stream;
    stream.Set(data, size);
    this->tmp_hud->HEAD->x = stream.ReadShort();
    this->tmp_hud->HEAD->y = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->HEAD->step = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();

    this->tmp_hud->HEAD->height = stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    stream.ReadShort();
    this->tmp_hud->HEAD->width = stream.ReadShort();
    
    for(int i=0; i<size; i++){
        this->tmp_hud->HEAD->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_HEAD_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->HEAD->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_HEAD_SHP2(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->HEAD->SHP2 = shape;
}
void RSHud::parseREAL_CHUD_LARG_COLL(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->COLL = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_COLL_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_COLL_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_COLL_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->COLL->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_COLL_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->COLL->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_STAL(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->STAL = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STAL_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STAL_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_STAL_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->STAL->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_STAL_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->STAL->SHAP = shape;

}
void RSHud::parseREAL_CHUD_LARG_FUEL(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->FUEL = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_FUEL_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_FUEL_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_FUEL_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->FUEL->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_FUEL_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->FUEL->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_LCOS(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->LCOS = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LCOS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_LCOS_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_LCOS_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->LCOS->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_LCOS_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    RSImageSet *img_set = this->newImageSet();
    PakArchive &pak = *this->newArchive();
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    if (data2[0]=='L' && data2[1]=='Z'){
        pak.InitFromRAM("SHAPE", data2, size);
        img_set->InitFromSubPakEntry(&pak);
    } else {
        pak.InitFromRAM("SHAPE", data2, size);
        img_set->InitFromSubPakEntry(&pak);    
    }
    this->tmp_hud->LCOS->SHAPSET = img_set;

}
void RSHud::parseREAL_CHUD_LARG_TARG(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->TARG = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TARG_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TARG_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_TARG_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->TARG->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_TARG_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    RSImageSet *img_set = this->newImageSet();
    PakArchive &pak = *this->newArchive();
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    if (data2[0]=='L' && data2[1]=='Z'){
        pak.InitFromRAM("SHAPE", data2, size);
        img_set->InitFromSubPakEntry(&pak);
    } else {
        pak.InitFromRAM("SHAPE", data2, size);
        img_set->InitFromSubPakEntry(&pak);    
    }
    this->tmp_hud->TARG->SHAPSET = img_set;
}
void RSHud::parseREAL_CHUD_LARG_MISD(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->MISD = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_MISD_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_MISD_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_MISD_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->MISD->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_MISD_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->MISD->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_CIRC(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CIRC_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_CIRC_INFO(uint8_t* data, size_t size){
    MISD_CIRC *info = new MISD_CIRC();
    ByteStream stream;
    stream.Set(data, size);
    info->radius = stream.ReadShort();
    info->x = stream.ReadShort();
    this->tmp_hud->CIRC = info;

}
void RSHud::parseREAL_CHUD_LARG_CROS(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->CROS = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CROS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CROS_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_CROS_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->CROS->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_CROS_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->CROS->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_CCIP(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->CCIP = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCIP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCIP_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_CCIP_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->CCIP->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_CCIP_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->CCIP->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_CCRP(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->CCRP = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCRP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_CCRP_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_CCRP_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->CCRP->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_CCRP_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->CCRP->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_STRF(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->STRF = new CHUD_SHAPE();
    handlers["INFO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STRF_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_STRF_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_STRF_INFO(uint8_t* data, size_t size){
    for(int i=0; i<size; i++){
        this->tmp_hud->STRF->INFO.push_back(data[i]);
    }
}
void RSHud::parseREAL_CHUD_LARG_STRF_SHAP(uint8_t* data, size_t size){
    uint8_t *tmpdata = data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        lzbuffer.init(data+6, size-6);
        size_t csize = 0;
        tmpdata = lzbuffer.DecodeLZW(data+6, size-6, csize);
        data = tmpdata;
        size = csize;
    }
    uint8_t* tmp = this->newBuffer(size);
    memcpy(tmp, data+8, size-8);
    RLEShape* shape = this->newShape();
    shape->init(tmp, size-8);
    this->tmp_hud->STRF->SHAP = shape;
}
void RSHud::parseREAL_CHUD_LARG_TTAG(uint8_t* data, size_t size){
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->tmp_hud->TTAG = new STTAG();
    handlers["CLSR"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_CLSR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TARG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_TARG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["NUMW"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_NUMW, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HUDM"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_HUDM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["IRNG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_IRNG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GFRC"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_GFRC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MAXG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_MAXG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MACH"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_MACH, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WAYP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_WAYP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["RALT"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_RALT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LNDG"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_LNDG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FLAP"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_FLAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SPDB"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_SPDB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["THRO"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_THRO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CALA"] = std::bind(&RSHud::parseREAL_CHUD_LARG_TTAG_CALA, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSHud::parseREAL_CHUD_LARG_TTAG_CLSR(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->CLSR.z = bs.ReadShort();
    this->tmp_hud->TTAG->CLSR.x = bs.ReadShort();
    this->tmp_hud->TTAG->CLSR.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_TARG(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->TARG.z = bs.ReadShort();
    this->tmp_hud->TTAG->TARG.x = bs.ReadShort();
    this->tmp_hud->TTAG->TARG.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_NUMW(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->NUMW.z = bs.ReadShort();
    this->tmp_hud->TTAG->NUMW.x = bs.ReadShort();
    this->tmp_hud->TTAG->NUMW.y = bs.ReadShort();

}
void RSHud::parseREAL_CHUD_LARG_TTAG_HUDM(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->HUDM.z = bs.ReadShort();
    this->tmp_hud->TTAG->HUDM.x = bs.ReadShort();
    this->tmp_hud->TTAG->HUDM.y = bs.ReadShort();

}
void RSHud::parseREAL_CHUD_LARG_TTAG_IRNG(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->IRNG.z = bs.ReadShort();
    this->tmp_hud->TTAG->IRNG.x = bs.ReadShort();
    this->tmp_hud->TTAG->IRNG.y = bs.ReadShort();

}
void RSHud::parseREAL_CHUD_LARG_TTAG_GFRC(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->GFRC.z = bs.ReadShort();
    this->tmp_hud->TTAG->GFRC.x = bs.ReadShort();
    this->tmp_hud->TTAG->GFRC.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_MAXG(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->MAXG.z = bs.ReadShort();
    this->tmp_hud->TTAG->MAXG.x = bs.ReadShort();
    this->tmp_hud->TTAG->MAXG.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_MACH(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->MACH.z = bs.ReadShort();
    this->tmp_hud->TTAG->MACH.x = bs.ReadShort();
    this->tmp_hud->TTAG->MACH.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_WAYP(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->WAYP.z = bs.ReadShort();
    this->tmp_hud->TTAG->WAYP.x = bs.ReadShort();
    this->tmp_hud->TTAG->WAYP.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_RALT(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->RALT.z = bs.ReadShort();
    this->tmp_hud->TTAG->RALT.x = bs.ReadShort();
    this->tmp_hud->TTAG->RALT.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_LNDG(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->LNDG.z = bs.ReadShort();
    this->tmp_hud->TTAG->LNDG.x = bs.ReadShort();
    this->tmp_hud->TTAG->LNDG.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_FLAP(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->FLAP.z = bs.ReadShort();
    this->tmp_hud->TTAG->FLAP.x = bs.ReadShort();
    this->tmp_hud->TTAG->FLAP.y = bs.ReadShort();

}
void RSHud::parseREAL_CHUD_LARG_TTAG_SPDB(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->SPDB.z = bs.ReadShort();
    this->tmp_hud->TTAG->SPDB.x = bs.ReadShort();
    this->tmp_hud->TTAG->SPDB.y = bs.ReadShort();

}
void RSHud::parseREAL_CHUD_LARG_TTAG_THRO(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->THRO.z = bs.ReadShort();
    this->tmp_hud->TTAG->THRO.x = bs.ReadShort();
    this->tmp_hud->TTAG->THRO.y = bs.ReadShort();
}
void RSHud::parseREAL_CHUD_LARG_TTAG_CALA(uint8_t* data, size_t size){
    ByteStream bs;
    bs.Set(data, size);
    this->tmp_hud->TTAG->CALA.z = bs.ReadShort();
    this->tmp_hud->TTAG->CALA.x = bs.ReadShort();
    this->tmp_hud->TTAG->CALA.y = bs.ReadShort();
}
RSHud::RSHud() {

}
RSHud::~RSHud() {
    this->releaseHud(this->small_hud);
    this->releaseHud(this->large_hud);
    for (auto shape : this->shapes) {
        delete shape;
    }
    for (auto set : this->image_sets) {
        set->releaseShapes();
        delete set;
    }
    for (auto archive : this->archives) {
        archive->release();
        delete archive;
    }
    for (auto buffer : this->buffers) {
        free(buffer);
    }
}

void RSHud::releaseHud(CHUD *hud) {
    if (hud == nullptr) {
        return;
    }
    if (hud->LADD != nullptr) {
        delete hud->LADD->VECT;
    }
    delete hud->HINF;
    delete hud->ASPD;
    delete hud->ALTI;
    delete hud->LADD;
    delete hud->HEAD;
    delete hud->COLL;
    delete hud->STAL;
    delete hud->FUEL;
    delete hud->LCOS;
    delete hud->TARG;
    delete hud->MISD;
    delete hud->CIRC;
    delete hud->CROS;
    delete hud->CCIP;
    delete hud->CCRP;
    delete hud->STRF;
    delete hud->TTAG;
    delete hud;
}

uint8_t *RSHud::newBuffer(size_t size) {
    uint8_t *buffer = (uint8_t *)malloc(size);
    this->buffers.push_back(buffer);
    return buffer;
}

PakArchive *RSHud::newArchive() {
    PakArchive *archive = new PakArchive();
    this->archives.push_back(archive);
    return archive;
}

RLEShape *RSHud::newShape() {
    RLEShape *shape = new RLEShape();
    this->shapes.push_back(shape);
    return shape;
}

RSImageSet *RSHud::newImageSet() {
    RSImageSet *set = new RSImageSet();
    this->image_sets.push_back(set);
    return set;
}
void RSHud::InitFromRam(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["REAL"] = std::bind(&RSHud::parseREAL, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}