#include "PSEntity.h"
#include <algorithm>
#include "../strike_commander/SCenums.h"

void PSEntity::parseREAL_OBJT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&PSEntity::parseREAL_OBJT_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AFTB"] = std::bind(&PSEntity::parseREAL_OBJT_AFTB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["JETP"] = std::bind(&PSEntity::parseREAL_OBJT_JETP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GRND"] = std::bind(&PSEntity::parseREAL_OBJT_GRND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ORNT"] = std::bind(&PSEntity::parseREAL_OBJT_ORNT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXTE"] = std::bind(&PSEntity::parseREAL_OBJT_EXTE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["RNWY"] = std::bind(&PSEntity::parseREAL_OBJT_RNWY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MISS"] = std::bind(&PSEntity::parseREAL_OBJT_MISS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["BOMB"] = std::bind(&PSEntity::parseREAL_OBJT_BOMB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRCR"] = std::bind(&PSEntity::parseREAL_OBJT_TRCR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SWPN"] = std::bind(&PSEntity::parseREAL_OBJT_SWPN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMKG"] = std::bind(&PSEntity::parseREAL_OBJT_SMKG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["OMOB"] = std::bind(&PSEntity::parseREAL_OBJT_OMOB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["PODR"] = std::bind(&PSEntity::parseREAL_OBJT_PODR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DECY"] = std::bind(&PSEntity::parseREAL_OBJT_DECY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["XMIT"] = std::bind(&PSEntity::parseREAL_OBJT_XMIT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LSON"] = std::bind(&PSEntity::parseREAL_OBJT_LSON, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EJEC"] = std::bind(&PSEntity::parseREAL_OBJT_EJEC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHIP"] = std::bind(&PSEntity::parseREAL_OBJT_SHIP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CARR"] = std::bind(&PSEntity::parseREAL_OBJT_CARR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TORP"] = std::bind(&PSEntity::parseREAL_OBJT_TORP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["NPLM"] = std::bind(&PSEntity::parseREAL_OBJT_NPLM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    printf("PSEntity: %s, KIND %d, type libRealSpace %d, vie %d\n", this->name.c_str(), this->kind, (int)this->entity_type, this->health);
}

// avion qui percute un navire, vu comme une bombe : points du choc, puis souffle du chunk EXPL de l'avion
void PSEntity::initImpact(RSEntity *plane, int contact_points) {
    this->name = plane->name;
    this->entity_type = EntityType::bomb;
    this->contact_damage = (uint16_t)contact_points;
    this->wdat = new WDAT();
    this->explos = new EXPL();
    if (plane->explos != nullptr) {
        this->explos->x = plane->explos->x;
        this->explos->y = plane->explos->y;
    }
}

void PSEntity::parseREAL_OBJT_KIND(uint8_t *data, size_t size) {
    if (size >= 1) {
        this->kind = (PSKind)data[0];
    }
}

void PSEntity::parseREAL_OBJT_HNME(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->display_name = bs.ReadString(size);
}

void PSEntity::parseREAL_OBJT_JETP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::jet;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CHLD"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_CHLD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GEAR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_GEAR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["JINF"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_JINF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EJEC"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EJEC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CTRL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_CTRL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TOFF"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TOFF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LAND"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_LAND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WEAP"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_WEAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CKPT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_CKPT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TCPT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TCPT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["BAKA"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_BAKA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_JETP_TCPT(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    bs.ReadString(10);
    bs.ReadString(8);
    this->gunner_turret = bs.ReadString(8);
    this->gunner_cockpit = bs.ReadString(8);
    std::transform(this->gunner_turret.begin(), this->gunner_turret.end(), this->gunner_turret.begin(), ::toupper);
    std::transform(this->gunner_cockpit.begin(), this->gunner_cockpit.end(), this->gunner_cockpit.begin(), ::toupper);
}

void PSEntity::parseREAL_OBJT_JETP_BAKA(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->carried_name = bs.ReadString(8);
    std::transform(this->carried_name.begin(), this->carried_name.end(), this->carried_name.begin(), ::toupper);
}

void PSEntity::parseREAL_OBJT_GRND(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::ground;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_ORNT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::ornt;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CHLD"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_CHLD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_SWPN(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::swpn;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_SWPN_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&PSEntity::parseREAL_OBJT_SWPN_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ALGN"] = std::bind(&PSEntity::parseREAL_OBJT_SWPN_ALGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GARC"] = std::bind(&PSEntity::parseREAL_OBJT_SWPN_GARC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["XBRL"] = std::bind(&PSEntity::parseREAL_OBJT_SWPN_XBRL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_SWPN_XBRL(uint8_t *data, size_t size) {
    const size_t record_size = 12;
    ByteStream bs(data, size);
    for (size_t i = 0; i < size / record_size; i++) {
        Vector3D barrel;
        barrel.z = bs.ReadFixedFloatLE();
        barrel.x = bs.ReadFixedFloatLE();
        barrel.y = bs.ReadFixedFloatLE();
        this->extra_barrels.push_back(barrel);
    }
}

void PSEntity::parseREAL_OBJT_SWPN_GARC(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->has_gun_arc = true;
    this->arc_elevation_max = (float)bs.ReadShort();
    this->arc_elevation_min = (float)bs.ReadShort();
    this->arc_azimuth_max = (float)bs.ReadShort();
    this->arc_azimuth_min = (float)bs.ReadShort();
}

// Même lecture que RSEntity::parseREAL_OBJT_SWPN_DATA, l'arme chargée en PSEntity pour que son WDAT de Pacific Strike
// soit lu (portée, cadence).
void PSEntity::parseREAL_OBJT_SWPN_DATA(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    SWPN_DATA *swpn_data = new SWPN_DATA();
    swpn_data->weapons_round = bs.ReadInt32LE();
    swpn_data->detection_range = bs.ReadInt32LE();
    swpn_data->effective_range = bs.ReadInt32LE();
    swpn_data->dispersion = bs.ReadUShort();
    swpn_data->fire_interval = bs.ReadFixedFloatLE();
    swpn_data->missile_launcher = bs.ReadByte();
    swpn_data->weapon_quantity = bs.ReadUShort();
    swpn_data->weapon_name = bs.ReadString(8);
    std::transform(swpn_data->weapon_name.begin(), swpn_data->weapon_name.end(), swpn_data->weapon_name.begin(), ::toupper);
    swpn_data->weapon_name = assetsManager.object_root_path + swpn_data->weapon_name + ".IFF";
    TreEntry *entry = assetsManager.GetEntryByName(swpn_data->weapon_name);
    if (entry != nullptr) {
        PSEntity *objct = new PSEntity();
        this->children.push_back(objct);
        objct->InitFromRAM(entry->data, entry->size, swpn_data->weapon_name);
        swpn_data->weapon_entity = objct;
    } else {
        swpn_data->weapon_entity = nullptr;
    }
    swpn_data->launch_offset = bs.ReadInt32LE();
    delete this->swpn_data;
    this->swpn_data = swpn_data;
}

PSEntity::~PSEntity() {
    for (auto mount : this->turret_mounts) {
        delete mount;
    }
    for (auto step : this->gear) {
        delete step;
    }
}

int PSEntity::gearSteps() const {
    return (int)this->gear.size();
}

RSEntity *PSEntity::gearModel(int step) const {
    if (step < 1 || step > this->gearSteps()) {
        return nullptr;
    }
    return this->gear[step - 1]->objct;
}

void PSEntity::parseREAL_OBJT_JETP_GEAR(uint8_t *data, size_t size) {
    size_t nb_steps = size / 32;
    ByteStream bs(data, size);
    for (size_t i = 0; i < nb_steps; i++) {
        std::string tmpname = bs.ReadString(8);
        std::transform(tmpname.begin(), tmpname.end(), tmpname.begin(), ::toupper);
        CHLD *step = new CHLD();
        step->name = assetsManager.object_root_path + tmpname + ".IFF";
        step->x = bs.ReadFixedFloatLE();
        step->z = bs.ReadFixedFloatLE();
        step->y = bs.ReadFixedFloatLE();
        step->pitch = bs.ReadFixedFloatLE();
        step->roll = bs.ReadFixedFloatLE();
        step->yaw = bs.ReadFixedFloatLE();
        PSEntity *objct = new PSEntity();
        this->children.push_back(objct);
        TreEntry *entry = assetsManager.GetEntryByName(step->name);
        if (entry != nullptr) {
            objct->InitFromRAM(entry->data, entry->size, step->name);
        }
        step->objct = objct;
        this->gear.push_back(step);
        printf("PSEntity: %s GEAR etape %zu / %zu : %s, %zu sommets\n", this->name.c_str(), i + 1, nb_steps, tmpname.c_str(), objct->NumVertice());
    }
}

// Même lecture que RSEntity::parseREAL_OBJT_JETP_CHLD, l'enfant
// chargé en PSEntity pour que ses chunks de Pacific Strike (GARC) soient lus.
void PSEntity::parseREAL_OBJT_JETP_CHLD(uint8_t *data, size_t size) {
    size_t nb_child = size / 32;
    ByteStream bs(data, size);
    for (size_t i = 0; i < nb_child; i++) {
        CHLD *chld = new CHLD();
        std::string tmpname = bs.ReadString(8);
        std::transform(tmpname.begin(), tmpname.end(), tmpname.begin(), ::toupper);
        chld->name = assetsManager.object_root_path + tmpname + ".IFF";
        chld->x = bs.ReadFixedFloatLE();
        chld->z = bs.ReadFixedFloatLE();
        chld->y = bs.ReadFixedFloatLE();
        chld->pitch = bs.ReadFixedFloatLE();
        chld->roll = bs.ReadFixedFloatLE();
        chld->yaw = bs.ReadFixedFloatLE();
        PSEntity *objct = new PSEntity();
        this->children.push_back(objct);
        TreEntry *entry = assetsManager.GetEntryByName(chld->name);
        if (entry != nullptr) {
            objct->InitFromRAM(entry->data, entry->size, chld->name);
            chld->objct = objct;
            if (objct->entity_type == EntityType::swpn) {
                this->turret_mounts.push_back(chld);
            } else {
                this->chld.push_back(chld);
            }
        }
    }
}

void PSEntity::parseREAL_OBJT_XMIT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::xmit;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_BOMB(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::bomb;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&PSEntity::parseREAL_OBJT_BOMB_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_MISS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::missiles;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_TRCR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::tracer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&PSEntity::parseREAL_OBJT_TRCR_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_EXPL(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::explosion;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_DEBR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::debris;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_OMOB(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::object_mobile;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_SMKG(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::destroyed_object;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&PSEntity::parseREAL_OBJT_SMKG_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_LSON(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::lson;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["LSOD"] = std::bind(&PSEntity::parseREAL_OBJT_LSON_LSOD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// 9 entiers en 24.8 ; un point du fichier (c0, c1, c2) se lit x = c0, y = c2, z = -c1. La direction de l'approche est écrite vers
// l'avant (c1 = 500) alors que l'avion arrive par l'arrière : z = c1.
void PSEntity::parseREAL_OBJT_LSON_LSOD(uint8_t *data, size_t size) {
    if (size < 36) {
        return;
    }
    ByteStream bs(data, size);
    this->officer_data.glide_deg = bs.ReadFixedFloatLE();
    this->officer_data.heading_deg = bs.ReadFixedFloatLE();
    this->officer_data.range = bs.ReadFixedFloatLE();
    float path0 = bs.ReadFixedFloatLE();
    float path1 = bs.ReadFixedFloatLE();
    float path2 = bs.ReadFixedFloatLE();
    this->officer_data.path = Vector3D(path0, path2, path1);
    float stand0 = bs.ReadFixedFloatLE();
    float stand1 = bs.ReadFixedFloatLE();
    float stand2 = bs.ReadFixedFloatLE();
    this->officer_data.stand = Vector3D(stand0, stand2, -stand1);
    printf("PSEntity: %s LSOD pente %.1f deg, cap %.1f deg, distance %.0f m, approche (%.0f, %.0f, %.0f), place (%.0f, %.0f, %.0f)\n", this->name.c_str(), this->officer_data.glide_deg, this->officer_data.heading_deg, this->officer_data.range, this->officer_data.path.x, this->officer_data.path.y, this->officer_data.path.z, this->officer_data.stand.x, this->officer_data.stand.y, this->officer_data.stand.z);
}

// Les images de l'officier sont dans un FORM FLAT, lu comme un FORM ANIM.
void PSEntity::parseREAL_APPR(uint8_t *data, size_t size) {
    RSEntity::parseREAL_APPR(data, size);
    if (this->entity_type != EntityType::lson) {
        return;
    }
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["FLAT"] = std::bind(&PSEntity::parseREAL_APPR_ANIM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// Seul KIND est lu.
void PSEntity::parseREAL_OBJT_EJEC(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::ejec;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void PSEntity::parseREAL_OBJT_SHIP_SHPD(uint8_t *data, size_t size) {
    if (size < 40) {
        return;
    }
    ByteStream bs(data, size);
    this->ship_data.present = true;
    this->ship_data.sink_level = (float)bs.ReadShort();
    this->ship_data.list_limit = (float)bs.ReadShort();
    this->ship_data.capsize_depth = bs.ReadFixedFloatLE();
    this->ship_data.capsize_depth_rate = bs.ReadFixedFloatLE();
    this->ship_data.capsize_list_rate = bs.ReadFixedFloatLE();
    this->ship_data.sink_depth = bs.ReadFixedFloatLE();
    this->ship_data.sink_rate = bs.ReadFixedFloatLE();
    this->ship_data.pitch_limit = bs.ReadFixedFloatLE();
    this->ship_data.pitch_step = bs.ReadFixedFloatLE();
    this->ship_data.list_step = bs.ReadFixedFloatLE();
    this->ship_data.depth_step = bs.ReadFixedFloatLE();
    printf("PSEntity: %s SHPD coule a %.0f, gite max %.0f, par flanc gite %.1f et enfoncement %.1f, profondeur %.0f m\n", this->name.c_str(), this->ship_data.sink_level, this->ship_data.list_limit, this->ship_data.list_step, this->ship_data.depth_step, this->ship_data.sink_depth);
}

void PSEntity::parseREAL_OBJT_TORP_RTRP(uint8_t *data, size_t size) {
    if (size < 6) {
        return;
    }
    ByteStream bs(data, size);
    this->torpedo_run_seconds = (float)bs.ReadShort();
    this->torpedo_speed_ms = (float)bs.ReadInt32LE();
    printf("PSEntity: %s RTRP course %.0f s a %.0f m/s\n", this->name.c_str(), this->torpedo_run_seconds, this->torpedo_speed_ms);
}

void PSEntity::parseREAL_OBJT_SHIP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::ship;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CHLD"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_CHLD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHPD"] = std::bind(&PSEntity::parseREAL_OBJT_SHIP_SHPD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// 8 entiers en 24.8 ; un point du fichier (c0, c1, c2) se lit x = c0, y = c2, z = -c1.
void PSEntity::parseREAL_OBJT_CARR_CARD(uint8_t *data, size_t size) {
    if (size < 32) {
        return;
    }
    ByteStream bs(data, size);
    this->deck_height = bs.ReadFixedFloatLE();
    this->deck_value_2 = bs.ReadFixedFloatLE();
    float a0 = bs.ReadFixedFloatLE();
    float a1 = bs.ReadFixedFloatLE();
    float a2 = bs.ReadFixedFloatLE();
    this->deck_point_a = Vector3D(a0, a2, -a1);
    float b0 = bs.ReadFixedFloatLE();
    float b1 = bs.ReadFixedFloatLE();
    float b2 = bs.ReadFixedFloatLE();
    this->deck_point_b = Vector3D(b0, b2, -b1);
    this->has_carrier_deck = true;
    printf("PSEntity: %s CARD pont a %.1f m, valeur 2 %.1f, point A (%.1f, %.1f, %.1f), point B (%.1f, %.1f, %.1f)\n", this->name.c_str(), this->deck_height, this->deck_value_2, this->deck_point_a.x, this->deck_point_a.y, this->deck_point_a.z, this->deck_point_b.x, this->deck_point_b.y, this->deck_point_b.z);
}

// Hauteur du triangle à la verticale du point (x, z) ; faux si le point est en dehors.
bool PSEntity::faceHeight(const Point3D &a, const Point3D &b, const Point3D &c, float x, float z, float &height) {
    const float flat = 0.0001f;
    const float edge = -0.0001f;
    float area = (b.z - c.z) * (a.x - c.x) + (c.x - b.x) * (a.z - c.z);
    if (fabsf(area) < flat) {
        return false;
    }
    float part_a = ((b.z - c.z) * (x - c.x) + (c.x - b.x) * (z - c.z)) / area;
    float part_b = ((c.z - a.z) * (x - c.x) + (a.x - c.x) * (z - c.z)) / area;
    float part_c = 1.0f - part_a - part_b;
    if (part_a < edge || part_b < edge || part_c < edge) {
        return false;
    }
    height = part_a * a.y + part_b * b.y + part_c * c.y;
    return true;
}

// Surface du pont au point (x, z) du modèle : la face la plus haute du niveau de détail le plus fin qui ne dépasse pas
// l'altitude du chunk CARD (l'îlot est au-dessus).
bool PSEntity::deckSurface(float x, float z, float &height) {
    if (this->lods.empty()) {
        return false;
    }
    bool found = false;
    const Lod &lod = this->lods[0];
    for (int i = 0; i < lod.numTriangles; i++) {
        auto attr = this->attrs.find(lod.triangleIDs[i]);
        if (attr == this->attrs.end()) {
            continue;
        }
        uint16_t id = attr->second->id;
        float face = 0.0f;
        bool under = false;
        if (attr->second->type == 'T') {
            const Triangle &triangle = this->triangles[id];
            under = faceHeight(this->vertices[triangle.ids[0]], this->vertices[triangle.ids[1]], this->vertices[triangle.ids[2]], x, z, face);
        } else if (attr->second->type == 'Q') {
            const Quads *quad = this->quads[id];
            under = faceHeight(this->vertices[quad->ids[0]], this->vertices[quad->ids[1]], this->vertices[quad->ids[2]], x, z, face);
            if (!under) {
                under = faceHeight(this->vertices[quad->ids[0]], this->vertices[quad->ids[2]], this->vertices[quad->ids[3]], x, z, face);
            }
        }
        if (!under || face > this->deck_height) {
            continue;
        }
        if (!found || face > height) {
            height = face;
        }
        found = true;
    }
    return found;
}

void PSEntity::parseREAL_OBJT_CARR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::carr;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["CARD"] = std::bind(&PSEntity::parseREAL_OBJT_CARR_CARD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CHLD"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_CHLD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHPD"] = std::bind(&PSEntity::parseREAL_OBJT_SHIP_SHPD, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// Les chunks SHAD, SPLS et NEXP ne sont pas lus.
void PSEntity::parseREAL_OBJT_TORP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::torp;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&PSEntity::parseREAL_OBJT_BOMB_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    handlers["RTRP"] = std::bind(&PSEntity::parseREAL_OBJT_TORP_RTRP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// Les chunks RTRP, SHAD, SPLS et NEXP ne sont pas lus.
void PSEntity::parseREAL_OBJT_NPLM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::nplm;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&PSEntity::parseREAL_OBJT_BOMB_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["KIND"] = std::bind(&PSEntity::parseREAL_OBJT_KIND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HNME"] = std::bind(&PSEntity::parseREAL_OBJT_HNME, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// Copie de RSEntity::parseREAL_OBJT_JETP_DYNM avec les lecteurs THRS et JDYN de Pacific Strike.
void PSEntity::parseREAL_OBJT_JETP_DYNM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["DYNM"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ORDY"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_ORDY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["STBL"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_STBL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ATMO"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_ATMO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GRAV"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_GRAV, this, std::placeholders::_1, std::placeholders::_2);
    handlers["THRS"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_THRS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["JDYN"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_DYNM_JDYN, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// AircraftDynamics_ReadThrustChunk_B81AC : u32 poussée maximale, u32 puissance, 3 octets comme Strike Commander
// (le 3e = plafond en centaines de mètres), puis deux u32 ; les u32 sont en 24.8.
void PSEntity::parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) {
    if (size < 19) {
        return;
    }
    ByteStream bs(data, size);
    this->thrust_in_newton = (int)bs.ReadFixedFloatLE();
    this->engine_power_hp = bs.ReadFixedFloatLE();
    this->thrust_mil_fraction = bs.ReadByte() / 256.0f;
    this->thrust_ref_alt_fraction = bs.ReadByte() / 256.0f;
    this->thrust_cutoff_alt_raw = bs.ReadByte();
    this->ceiling_m = this->thrust_cutoff_alt_raw * 100.0f;
    this->ground_nose_down_speed_ms = bs.ReadFixedFloatLE();
    this->stall_speed_ms = bs.ReadFixedFloatLE();
    printf("PSEntity: %s THRS puissance %.0f ch, plafond %.0f m, rabattement du nez au sol sous %.3f m/s, decrochage %.3f m/s\n", this->name.c_str(), this->engine_power_hp, this->ceiling_m, this->ground_nose_down_speed_ms, this->stall_speed_ms);
}

// Même lecture que Strike Commander ; les champs 23 et 26 servent à la poussée de l'hélice. Le champ 26 est un entier
// (pas en 24.8) : relu ici depuis le fichier.
void PSEntity::parseREAL_OBJT_JETP_DYNM_JDYN(uint8_t *data, size_t size) {
    RSEntity::parseREAL_OBJT_JETP_DYNM_JDYN(data, size);
    if (size < 73) {
        return;
    }
    ByteStream bs(data + 61, size - 61);
    this->reference_speed_ms = (float)bs.ReadShort();
    ByteStream altitude(data + 67, size - 67);
    this->rated_altitude_m = (float)altitude.ReadInt32LE();
    printf("PSEntity: %s JDYN vitesse de reference %.0f m/s, altitude de retablissement %.0f m\n", this->name.c_str(), this->reference_speed_ms, this->rated_altitude_m);
}

// sub_B0360 de ovr315 : WDAT de 14 octets (Strike Commander : 22). mot dégâts, mot rayon, octet catégorie de l'objet
// tiré, octet numéro d'arme (PSWeaponId), deux u32. Le jeu lit toujours 14 octets (le WDAT de HVAR n'en a que 11).
// Les deux u32 sont rangés comme les deux derniers champs de Strike Commander ; leur rôle n'est pas relu dans PACIFIC.EXE.
void PSEntity::parseREAL_OBJT_MISS_WDAT(uint8_t *data, size_t size) {
    WDAT *wdat = new WDAT();
    ByteStream bs(data, 14);
    wdat->damage = bs.ReadShort();
    wdat->radius = bs.ReadShort();
    wdat->launch_class = bs.ReadByte();
    this->ps_weapon_id = (PSWeaponId)bs.ReadByte();
    switch (this->ps_weapon_id) {
    case PS_WEAPON_GUN:
        wdat->weapon_id = ID_20MM;
        break;
    case PS_WEAPON_BOMB_100LB:
    case PS_WEAPON_BOMB_500LB:
    case PS_WEAPON_BOMB_1000LB:
    case PS_WEAPON_TORPEDO:
    case PS_WEAPON_NAPALM:
        wdat->weapon_id = ID_MK82;
        break;
    case PS_WEAPON_ROCKET:
        wdat->weapon_id = ID_AIM9J;
        break;
    default:
        wdat->weapon_id = 0;
        break;
    }
    wdat->effective_range = bs.ReadInt32LE();
    wdat->fire_interval = (float)bs.ReadInt32LE() / 256.0f;
    delete this->wdat;
    this->wdat = wdat;
    printf("PSEntity: %s WDAT degats %d, rayon %d, categorie %d, arme %d (libRealSpace %d), u32 %u, intervalle %.3f\n", this->name.c_str(), wdat->damage, wdat->radius, wdat->launch_class, (int)this->ps_weapon_id, wdat->weapon_id, wdat->effective_range, wdat->fire_interval);
}

// Copie de RSEntity::parseREAL_OBJT_JETP_WEAP avec le lecteur WPNS de Pacific Strike.
void PSEntity::parseREAL_OBJT_JETP_WEAP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_WEAP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DCOY"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_WEAP_DCOY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WPNS"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_WEAP_WPNS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HPTS"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_WEAP_HPTS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&PSEntity::parseREAL_OBJT_JETP_WEAP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

// Copie de RSEntity::parseREAL_OBJT_JETP_WEAP_WPNS : les armes sont chargées en PSEntity (WDAT de Pacific Strike).
void PSEntity::parseREAL_OBJT_JETP_WEAP_WPNS(uint8_t *data, size_t size) {
    if (size < 10) {
        return;
    }
    size_t nb_weap = size / 10;
    ByteStream bs(data, size);
    for (size_t i = 0; i < nb_weap; i++) {
        WEAPS *weapon = new WEAPS();
        weapon->nb_weap = bs.ReadShort();
        weapon->name = bs.ReadString(8);
        std::transform(weapon->name.begin(), weapon->name.end(), weapon->name.begin(), ::toupper);
        weapon->objct = nullptr;
        std::string tmpname = assetsManager.object_root_path + weapon->name + ".IFF";
        TreEntry *entry = assetsManager.GetEntryByName(tmpname);
        if (entry != nullptr) {
            PSEntity *objct = new PSEntity();
            this->children.push_back(objct);
            objct->InitFromRAM(entry->data, entry->size, tmpname);
            weapon->objct = objct;
        }
        this->addWeapon(weapon);
    }
}

// Une arme d'un avion de Pacific Strike est chargée en PSEntity (parseREAL_OBJT_JETP_WEAP_WPNS).
PSWeaponId PSEntity::weaponId(RSEntity *weapon) {
    if (weapon == nullptr) {
        return PS_WEAPON_NONE;
    }
    return static_cast<PSEntity *>(weapon)->ps_weapon_id;
}

// Emport imposé par la mission (fichier nommé dans PART) : relit les chunks de l'avion avec les lecteurs de PSEntity.
void PSEntity::loadWeaponLoad(uint8_t *data, size_t size) {
    this->parseREAL_OBJT_JETP(data, size);
}
