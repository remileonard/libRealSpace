//
//  WOGTreeSet.cpp
//  libRealSpace
//
#include "WOGTreeSet.h"

void WOGTreeSet::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["TREE"] = std::bind(&WOGTreeSet::parseTREE, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    for (size_t i = 0; i < this->types.size(); i++) {
        TreeType *type = this->types[i];
        int width = 0;
        int height = 0;
        if (type->SHAP.GetNumImages() > 0) {
            width = type->SHAP.GetShape(0)->GetWidth();
            height = type->SHAP.GetShape(0)->GetHeight();
        }
        printf("WOGTreeSet: type %zu, hauteur %.2f m, image %d x %d\n", i, type->height, width, height);
    }
}

void WOGTreeSet::parseTREE(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["TYPE"] = std::bind(&WOGTreeSet::parseTYPE, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGTreeSet::parseTYPE(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["TREE"] = std::bind(&WOGTreeSet::parseTYPE_TREE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&WOGTreeSet::parseTYPE_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGTreeSet::parseTYPE_TREE(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&WOGTreeSet::parseTYPE_TREE_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGTreeSet::parseTYPE_TREE_INFO(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    bs.ReadByte();
    TreeType *type = this->typeAt(this->info_count);
    type->height = (float)bs.ReadInt32LE() / 256.0f;
    this->info_count++;
}

void WOGTreeSet::parseTYPE_SHAP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["SHAP"] = std::bind(&WOGTreeSet::parseTYPE_SHAP_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// le jeu d'images s'arrête à la taille annoncée par son premier mot (7 780 octets sur 8 568 pour le premier arbre) ; la suite
// du chunk n'est pas lue (rôle non établi). Comme RSCockpit::parseARTP.
void WOGTreeSet::parseTYPE_SHAP_SHAP(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    size_t advertised = bs.ReadUInt32LE();
    if (advertised > size) {
        advertised = size;
    }
    if (advertised != size) {
        printf("WOGTreeSet: image %zu, %zu octets annonces sur %zu\n", this->shape_count, advertised, size);
    }
    uint8_t *copy = (uint8_t *)malloc(advertised);
    memcpy(copy, data, advertised);
    PakArchive *pak = new PakArchive();
    pak->InitFromRAM("SHAP", copy, advertised);
    TreeType *type = this->typeAt(this->shape_count);
    type->SHAP.InitFromSubPakEntry(pak);
    this->shape_count++;
}

WOGTreeSet::TreeType *WOGTreeSet::typeAt(size_t index) {
    while (this->types.size() <= index) {
        this->types.push_back(new TreeType());
    }
    return this->types[index];
}
