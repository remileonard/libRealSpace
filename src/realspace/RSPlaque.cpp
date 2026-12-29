#include "RSPlaque.h"

RSPlaque::~RSPlaque() {
    for (PLaqueFont &plaque_font : this->fonts) {
        if (plaque_font.font != nullptr) {
            plaque_font.font->releaseLetters();
            delete plaque_font.font;
        }
    }
    this->shapes.releaseShapes();
    for (auto archive : this->archives) {
        archive->release();
        delete archive;
    }
    for (auto buffer : this->buffers) {
        free(buffer);
    }
}

uint8_t *RSPlaque::newBuffer(size_t size) {
    uint8_t *buffer = (uint8_t *)malloc(size);
    this->buffers.push_back(buffer);
    return buffer;
}

PakArchive *RSPlaque::newArchive() {
    PakArchive *archive = new PakArchive();
    this->archives.push_back(archive);
    return archive;
}

void RSPlaque::parsePLAQ(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["FONT"] = std::bind(&RSPlaque::parsePLAQ_FONT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSPlaque::parsePLAQ_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INFO"] = std::bind(&RSPlaque::parsePLAQ_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSPlaque::parsePLAQ_FONT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->tmp_font = new PLaqueFont();
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["WIDE"] = std::bind(&RSPlaque::parsePLAQ_FONT_WIDE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TINY"] = std::bind(&RSPlaque::parsePLAQ_FONT_TINY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSPlaque::parsePLAQ_FONT_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->fonts.push_back(*this->tmp_font);
    delete this->tmp_font;
    this->tmp_font = nullptr;
}

void RSPlaque::parsePLAQ_FONT_WIDE(uint8_t *data, size_t size) {
    this->tmp_font->size = PlaqueFontSize::wide;
}

void RSPlaque::parsePLAQ_FONT_TINY(uint8_t *data, size_t size) {
    this->tmp_font->size = PlaqueFontSize::tiny;
}

void RSPlaque::parsePLAQ_FONT_SHAP(uint8_t *data, size_t size) {
    if (this->tmp_font) {
        uint8_t *archive_data = this->newBuffer(size);
        memcpy(archive_data, data, size);
        this->tmp_font->font = new RSFont();
        PakArchive *fontArchive = this->newArchive();
        fontArchive->InitFromRAM("PLAQUE_FONT", archive_data, size);
        if (fontArchive->GetNumEntries() == 0) {
            fontArchive = this->newArchive();
            size = size -1;
            fontArchive->InitFromRAM("PLAQUE_FONT", archive_data, size);
        }
        this->tmp_font->font->InitFromPAK(fontArchive);
    }
}

void RSPlaque::parsePLAQ_SHAP(uint8_t *data, size_t size) {
    uint8_t *archive_data = this->newBuffer(size);
    memcpy(archive_data, data, size);
    PakArchive *shapesArchive = this->newArchive();
    shapesArchive->InitFromRAM("PLAQUE_SHAPES", archive_data, size);
    for (int i = 0; i < shapesArchive->GetNumEntries(); i++) {
        PakEntry *entry = shapesArchive->GetEntry(i);
        RLEShape *shape = new RLEShape();
        shape->init(entry->data, entry->size);
        this->shapes.Add(shape);
    }
}

void RSPlaque::parsePLAQ_INFO(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->top = stream.ReadShort();
    this->margin_x = stream.ReadShort();
    this->margin_y = stream.ReadShort();
    printf("PLAQUES: haut %d, marges %d et %d\n", this->top, this->margin_x, this->margin_y);
}

RSFont *RSPlaque::fontOfSize(PlaqueFontSize size) {
    for (PLaqueFont &plaque_font : this->fonts) {
        if (plaque_font.size == size) {
            return plaque_font.font;
        }
    }
    return nullptr;
}

void RSPlaque::InitFromRAM(uint8_t *data, size_t size) {
    
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["PLAQ"] = std::bind(&RSPlaque::parsePLAQ, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
