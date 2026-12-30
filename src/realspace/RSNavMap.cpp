#include "RSNavMap.h"

void RSNavMap::parseNMAP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSNavMap::parseNMAP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MAPS"] = std::bind(&RSNavMap::parseNMAP_MAPS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FONT"] = std::bind(&RSNavMap::parseNMAP_FONT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TEXT"] = std::bind(&RSNavMap::parseNMAP_TEXT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSNavMap::parseNMAP_SHAP, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
// 4 mots : gauche, haut, largeur, hauteur de la fenêtre (pixels) ; un int32 24.8 : demi-taille du monde.
void RSNavMap::parseNMAP_INFO(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->map_left = stream.ReadShort();
    this->map_top = stream.ReadShort();
    this->map_width = stream.ReadShort();
    this->map_height = stream.ReadShort();
    this->world_half_size = stream.ReadInt32LE() / 256.0f * BLOCK_COORD_SCALE;
}
void RSNavMap::parseNMAP_MAPS(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    std::string name;
    size_t read = 0;
    while (read < size) {
        name = stream.ReadString(8);
        read += 8;
        uint32_t shape_size = stream.ReadUInt32LE();
        if (shape_size > size) {
            break;
        }
        read += 4;
        uint8_t *shape_data;
        uint8_t *shape_data2 = stream.GetPosition();
        if (shape_data2[0] == 'L' && shape_data2[1] == 'Z') {
            LZBuffer lzbuffer;
            size_t csize = 0;
            shape_data = lzbuffer.DecodeLZW(shape_data2 +6, shape_size - 6, csize);
            maps[name] = new RLEShape();
            maps[name]->init(shape_data+8, csize -8);
            read += shape_size;
            stream.MoveForward(shape_size);      
        } else {
            shape_data = (uint8_t *)malloc(shape_size);
            memcpy(shape_data, stream.GetPosition() + 4, shape_size);
            maps[name] = new RLEShape();
            maps[name]->init(shape_data, shape_size);
            stream.MoveForward(shape_size - 4);
            read += (shape_size - 4);
        }
        
    }
}
void RSNavMap::parseNMAP_FONT(uint8_t *data, size_t size) {
    PakArchive fontArchive;
    uint8_t *archive_data = (uint8_t *)malloc(size);
    memcpy(archive_data, data, size);
    fontArchive.InitFromRAM("nav_font", archive_data, size);
    font = new RSFont();
    font->InitFromPAK(&fontArchive);
}
// un mot : nombre de blocs ; puis 4 mots par bloc, x et y du bloc, les deux suivants ne sont pas gardés par le jeu
void RSNavMap::parseNMAP_TEXT(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    int count = stream.ReadUShort();
    this->text_positions.clear();
    for (int i = 0; i < count && 2 + (i + 1) * 8 <= (int) size; i++) {
        Point2D position;
        position.x = stream.ReadUShort();
        position.y = stream.ReadUShort();
        stream.ReadUShort();
        stream.ReadUShort();
        this->text_positions.push_back(position);
    }
}
void RSNavMap::parseNMAP_SHAP(uint8_t *data, size_t size) {
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lzbuffer;
        size_t csize = 0;
        uint8_t *uncompressed_data = lzbuffer.DecodeLZW(data + 6, size - 6, csize);
        data = uncompressed_data;
        size = csize;
        this->background = new RLEShape();
        this->background->init(data+8,size -8);
    } else if (data[0] == 'w' && data[1] == 'i' && data[2] == 'l' && data[3] == 'd') {
        this->background = new RLEShape();
        uint8_t *shape_data;
        shape_data = (uint8_t *)malloc(size);
        memcpy(shape_data, data + 16, size - 16);
        this->background->init(shape_data, size -16);
    } else {
        this->background = new RLEShape();
        uint8_t *shape_data;
        shape_data = (uint8_t *)malloc(size);
        memcpy(shape_data, data + 8, size - 8);
        this->background->init(shape_data, size -8);
    }
}

RSNavMap::RSNavMap() {}
RSNavMap::~RSNavMap() {}
void RSNavMap::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["NMAP"] = std::bind(&RSNavMap::parseNMAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}