//
//  WOGCockpitDef.cpp
//  libRealSpace
//
#include "WOGCockpitDef.h"
#include "WOGEntity.h"

WOGCockpitDef::~WOGCockpitDef() {
    for (auto set : this->view_images) {
        set->releaseShapes();
        delete set;
    }
    this->LGNF.releaseShapes();
    this->LDR1.releaseShapes();
    this->LDR2.releaseShapes();
    for (auto instrument : this->instruments) {
        instrument->SHAP.releaseShapes();
        instrument->XSHP.releaseShapes();
        delete instrument;
    }
}

void WOGCockpitDef::parseCKPT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&WOGCockpitDef::parseWOGINFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ARTP"] = std::bind(&WOGCockpitDef::parseWOGARTP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GUNF"] = std::bind(&WOGCockpitDef::parseGUNF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LGNF"] = std::bind(&WOGCockpitDef::parseLGNF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LDR1"] = std::bind(&WOGCockpitDef::parseLDR1, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LDR2"] = std::bind(&WOGCockpitDef::parseLDR2, this, std::placeholders::_1, std::placeholders::_2);
    handlers["REAL"] = std::bind(&WOGCockpitDef::parseWOGREAL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INST"] = std::bind(&WOGCockpitDef::parseWOGINST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FADE"] = std::bind(&WOGCockpitDef::parseWOGFADE, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->readRealInfo();
    if (this->REAL.OBJS != nullptr) {
        RSEntity *model = this->REAL.OBJS;
        printf("WOGCockpitDef: modele 3D %s, %zu sommets, %zu niveaux de detail, %zu triangles, %zu quadrilateres, %zu textures\n", model->name.c_str(), model->vertices.size(), model->lods.size(), model->triangles.size(), model->quads.size(), model->images.size());
    }
    printf("WOGCockpitDef: %zu vues, %zu jeux ARTP, %d images GUNF, %d LGNF, %d LDR1, %d LDR2, %zu instruments, modele %s\n", this->views.size(), this->view_images.size(), (int)this->GUNF.GetNumImages(), (int)this->LGNF.GetNumImages(), (int)this->LDR1.GetNumImages(), (int)this->LDR2.GetNumImages(), this->instruments.size(), this->REAL.OBJS != nullptr ? "charge" : "absent");
}

// INFO : nombre de vues, un octet, puis un enregistrement de 29 octets par vue (Cockpit_Load_4EF9F, 4F109h).
void WOGCockpitDef::parseWOGINFO(uint8_t *data, size_t size) {
    // meme fiche que Strike Commander : vues et oeil de RSCockpit, pour la camera du cockpit (SCCockpit::eyePosition)
    RSCockpit::parseINFO(data, size);
    ByteStream bs(data, size);
    uint8_t count = bs.ReadByte();
    bs.ReadByte();
    for (uint8_t i = 0; i < count; i++) {
        WOGCockpitView view;
        view.key = bs.ReadByte();
        view.camera_angle = bs.ReadShort();
        view.camera_distance = bs.ReadInt32LE();
        view.screen_center_x = bs.ReadShort();
        view.screen_center_y = bs.ReadShort();
        for (int k = 0; k < 3; k++) {
            view.head_angle[k] = bs.ReadShort();
        }
        float c0 = (float)bs.ReadInt32LE() / 256.0f;
        float c1 = (float)bs.ReadInt32LE() / 256.0f;
        float c2 = (float)bs.ReadInt32LE() / 256.0f;
        view.eye = Vector3D(c0, c2, -c1);
        this->views.push_back(view);
        printf("WOGCockpitDef: vue %d, touche %d, angles (%d, %d, %d), centre (%d, %d), oeil (%.3f, %.3f, %.3f) m\n", (int)i, (int)view.key, (int)view.head_angle[0], (int)view.head_angle[1], (int)view.head_angle[2], (int)view.screen_center_x, (int)view.screen_center_y, view.eye.x, view.eye.y, view.eye.z);
    }
}

// ARTP : PAK, une entrée par vue, chaque entrée est un jeu d'images plein écran (Cockpit_Load_4EF9F, fonction 4F984h).
void WOGCockpitDef::parseWOGARTP(uint8_t *data, size_t size) {
    uint8_t *copy = this->newBuffer(size);
    memcpy(copy, data, size);
    PakArchive *pak = this->newArchive();
    pak->InitFromRAM("ARTP", copy, size);
    for (int i = 0; i < pak->GetNumEntries(); i++) {
        RSImageSet *set = new RSImageSet();
        set->InitFromPakEntry(pak->GetEntry(i));
        this->view_images.push_back(set);
        printf("WOGCockpitDef: ARTP vue %d, %d images\n", i, (int)set->GetNumImages() - 1);
    }
}

void WOGCockpitDef::readImageSet(RSImageSet *set, const char *name, uint8_t *data, size_t size) {
    uint8_t *copy = this->newBuffer(size);
    memcpy(copy, data, size);
    PakArchive *pak = this->newArchive();
    pak->InitFromRAM(name, copy, size);
    set->InitFromSubPakEntry(pak);
}

void WOGCockpitDef::parseLGNF(uint8_t *data, size_t size) {
    this->readImageSet(&this->LGNF, "LGNF", data, size);
}

void WOGCockpitDef::parseLDR1(uint8_t *data, size_t size) {
    this->readImageSet(&this->LDR1, "LDR1", data, size);
}

void WOGCockpitDef::parseLDR2(uint8_t *data, size_t size) {
    this->readImageSet(&this->LDR2, "LDR2", data, size);
}

void WOGCockpitDef::parseWOGINST(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["ALTI"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_ALTI, std::placeholders::_1, std::placeholders::_2);
    handlers["AIRS"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_AIRS, std::placeholders::_1, std::placeholders::_2);
    handlers["COMP"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_COMP, std::placeholders::_1, std::placeholders::_2);
    handlers["TACH"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_TACH, std::placeholders::_1, std::placeholders::_2);
    handlers["VASI"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_VASI, std::placeholders::_1, std::placeholders::_2);
    handlers["FUEL"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_FUEL, std::placeholders::_1, std::placeholders::_2);
    handlers["BANK"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_BANK, std::placeholders::_1, std::placeholders::_2);
    handlers["PROP"] = std::bind(&WOGCockpitDef::parseInstrument, this, WOG_INST_PROP, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGCockpitDef::parseInstrument(WOGInstrumentType type, uint8_t *data, size_t size) {
    WOGCockpitInstrument *instrument = new WOGCockpitInstrument();
    instrument->type = type;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&WOGCockpitDef::parseInstrumentINFO, this, instrument, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&WOGCockpitDef::parseInstrumentSHAP, this, instrument, std::placeholders::_1, std::placeholders::_2);
    handlers["XSHP"] = std::bind(&WOGCockpitDef::parseInstrumentXSHP, this, instrument, std::placeholders::_1, std::placeholders::_2);
    handlers["BALL"] = std::bind(&WOGCockpitDef::parseInstrumentXSHP, this, instrument, std::placeholders::_1, std::placeholders::_2);
    handlers["3SPC"] = std::bind(&WOGCockpitDef::parseInstrument3SPC, this, instrument, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    this->instruments.push_back(instrument);
    printf("WOGCockpitDef: instrument %d, rectangle (%d, %d)-(%d, %d), centre (%d, %d), %d images, image du dessus %s, 3SPC %s (%d, %d, %d, %d, %d)\n", (int)type, instrument->left, instrument->top, instrument->right, instrument->bottom, instrument->center_x, instrument->center_y, (int)instrument->SHAP.GetNumImages(), instrument->has_overlay ? "oui" : "non", instrument->has_space ? "oui" : "non", instrument->space[0], instrument->space[1], instrument->space[2], instrument->space[3], instrument->space[4]);
}

void WOGCockpitDef::parseInstrumentINFO(WOGCockpitInstrument *instrument, uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    instrument->left = bs.ReadShort();
    instrument->top = bs.ReadShort();
    instrument->right = bs.ReadShort();
    instrument->bottom = bs.ReadShort();
    instrument->center_x = bs.ReadShort();
    instrument->center_y = bs.ReadShort();
}

void WOGCockpitDef::parseInstrumentSHAP(WOGCockpitInstrument *instrument, uint8_t *data, size_t size) {
    this->readImageSet(&instrument->SHAP, "SHAP", data, size);
}

void WOGCockpitDef::parseInstrumentXSHP(WOGCockpitInstrument *instrument, uint8_t *data, size_t size) {
    this->readImageSet(&instrument->XSHP, "XSHP", data, size);
    instrument->has_overlay = true;
}

void WOGCockpitDef::parseInstrument3SPC(WOGCockpitInstrument *instrument, uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    for (int k = 0; k < 5; k++) {
        instrument->space[k] = bs.ReadInt32LE();
    }
    instrument->has_space = true;
}

void WOGCockpitDef::parseWOGREAL(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&WOGCockpitDef::parseREAL_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["OBJS"] = std::bind(&WOGCockpitDef::parseWOGREAL_OBJS, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// REAL / OBJS : nom du modèle 3D du cockpit, chargé comme les objets des missions (WOGEntity)
void WOGCockpitDef::parseWOGREAL_OBJS(uint8_t *data, size_t size) {
    ByteStream reader(data, size);
    std::string name = reader.ReadString(size);
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    std::string path = this->asset_manager->object_root_path + name + ".IFF";
    TreEntry *entry = this->asset_manager->GetEntryByName(path);
    if (entry == nullptr && name == "SE5ACPGN") {
        printf("WOGCockpitDef: modele 3D %s introuvable, SE5APIT a la place\n", path.c_str());
        name = "SE5APIT";
        path = this->asset_manager->object_root_path + name + ".IFF";
        entry = this->asset_manager->GetEntryByName(path);
    }
    if (entry == nullptr) {
        printf("WOGCockpitDef: modele 3D %s introuvable\n", path.c_str());
        return;
    }
    this->model_name = name;
    printf("WOGCockpitDef: modele 3D %s, entree de %zu octets, mode %d, debut %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x %02x\n", path.c_str(), entry->size, (int)entry->unknownFlag, entry->data[0], entry->data[1], entry->data[2], entry->data[3], entry->data[4], entry->data[5], entry->data[6], entry->data[7], entry->data[8], entry->data[9], entry->data[10], entry->data[11]);
    this->REAL.OBJS = new WOGEntity();
    this->REAL.OBJS->InitFromRAM(entry->data, entry->size, path);
}

void WOGCockpitDef::parseWOGFADE(uint8_t *data, size_t size) {
    this->fade_data = std::vector<uint8_t>(data, data + size);
}

// REAL / INFO : 3 valeurs de 32 bits (octets 420, 424, 428 du cockpit), ajoutées à la position de l'avion pour poser le
// modèle 3D (Cockpit_Update_50728, 51118h).
void WOGCockpitDef::readRealInfo() {
    if (this->REAL.INFO.size() < 12) {
        return;
    }
    ByteStream bs(this->REAL.INFO.data(), this->REAL.INFO.size());
    float c0 = (float)bs.ReadInt32LE() / 256.0f;
    float c1 = (float)bs.ReadInt32LE() / 256.0f;
    float c2 = (float)bs.ReadInt32LE() / 256.0f;
    this->model_offset = Vector3D(c0, c2, -c1);
    printf("WOGCockpitDef: modele 3D a (%.3f, %.3f, %.3f) m de l'avion\n", this->model_offset.x, this->model_offset.y, this->model_offset.z);
}

WOGCockpitInstrument *WOGCockpitDef::instrument(WOGInstrumentType type) {
    for (auto candidate : this->instruments) {
        if (candidate->type == type) {
            return candidate;
        }
    }
    return nullptr;
}

RLEShape *WOGCockpitDef::viewImage(size_t view, size_t image) {
    if (view >= this->view_images.size()) {
        return nullptr;
    }
    RSImageSet *set = this->view_images[view];
    if (image + 1 >= set->GetNumImages()) {
        return nullptr;
    }
    return set->GetShape(image + 1);
}
