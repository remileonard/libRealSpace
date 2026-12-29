#include "precomp.h"
#include "RSCockpit.h"

RSCockpit::RSCockpit() {
    this->asset_manager = &AssetManager::getInstance();
}
RSCockpit::~RSCockpit(){
    if (this->REAL.OBJS != nullptr) {
        SCRenderer::getInstance().forgetObject(this->REAL.OBJS);
    }
    delete this->REAL.OBJS;
    this->REAL.OBJS = nullptr;
    this->EJEC.releaseShapes();
    this->GUNF.releaseShapes();
    this->GHUD.releaseShapes();
    this->ARTP.releaseShapes();
    this->MONI.MFDS.COMM.ARTS.releaseShapes();
    this->MONI.MFDS.AARD.ARTS.releaseShapes();
    this->MONI.MFDS.AGRD.ARTS.releaseShapes();
    this->MONI.MFDS.GCAM.ARTS.releaseShapes();
    this->MONI.MFDS.WEAP.ARTS.releaseShapes();
    this->MONI.MFDS.DAMG.ARTS.releaseShapes();
    this->MONI.INST.RAWS.SYMB.releaseShapes();
    this->MONI.INST.ALTI.ARTS.releaseShapes();
    this->MONI.INST.AIRS.ARTS.releaseShapes();
    this->MONI.INST.MWRN.ARTS.releaseShapes();
    for (auto archive : this->archives) {
        archive->release();
        delete archive;
    }
    for (auto buffer : this->buffers) {
        free(buffer);
    }
}

uint8_t *RSCockpit::newBuffer(size_t size) {
    uint8_t *buffer = (uint8_t *)malloc(size);
    this->buffers.push_back(buffer);
    return buffer;
}

PakArchive *RSCockpit::newArchive() {
    PakArchive *archive = new PakArchive();
    this->archives.push_back(archive);
    return archive;
}

/**
 * \brief Initialize the cockpit object from a block of memory
 *
 * Given a block of memory, parse it into an RSCockpit object. The
 * format of the data is assumed to be an IFF CKPT chunk.
 *
 * \param data Pointer to the memory block to parse
 * \param size The size of the block of memory to parse
 */
void RSCockpit::InitFromRam(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["CKPT"] = std::bind(&RSCockpit::parseCKPT, this, std::placeholders::_1, std::placeholders::_2);
	
	lexer.InitFromRAM(data, size, handlers);
    TreEntry *plaqu_entry = this->asset_manager->GetEntryByName("..\\..\\DATA\\COCKPITS\\PLAQUES.IFF");
    if (plaqu_entry) {
        PLAQ.InitFromRAM(plaqu_entry->data, plaqu_entry->size);
    }
}

/**
 * \brief Parse an IFF CKPT chunk
 *
 * Parse an IFF CKPT chunk, which contains all the cockpit data
 *
 * \param data Pointer to the memory block to parse
 * \param size The size of the block of memory to parse
 */
void RSCockpit::parseCKPT(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;

	std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
	handlers["INFO"] = std::bind(&RSCockpit::parseINFO, this, std::placeholders::_1, std::placeholders::_2);
	handlers["ARTP"] = std::bind(&RSCockpit::parseARTP, this, std::placeholders::_1, std::placeholders::_2);
	handlers["VTMP"] = std::bind(&RSCockpit::parseVTMP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EJEC"] = std::bind(&RSCockpit::parseEJEC, this, std::placeholders::_1, std::placeholders::_2);
	handlers["GUNF"] = std::bind(&RSCockpit::parseGUNF, this, std::placeholders::_1, std::placeholders::_2);
	handlers["GHUD"] = std::bind(&RSCockpit::parseGHUD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["REAL"] = std::bind(&RSCockpit::parseREAL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CHUD"] = std::bind(&RSCockpit::parseCHUD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MONI"] = std::bind(&RSCockpit::parseMONI, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INST"] = std::bind(&RSCockpit::parseMONI_INST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FADE"] = std::bind(&RSCockpit::parseFADE, this, std::placeholders::_1, std::placeholders::_2);

	lexer.InitFromRAM(data, size, handlers);
}

void RSCockpit::parseINFO(uint8_t* data, size_t size) {
    this->INFO = std::vector<uint8_t>(data, data + size);
    // en-tete : nombre de fiches, un octet ; puis les fiches de 29 octets
    if (size < 2) {
        return;
    }
    ByteStream bs(data, size);
    int count = bs.ReadByte();
    bs.ReadByte();
    this->views.clear();
    for (int i = 0; i < count && 2 + (i + 1) * 29 <= (int) size; i++) {
        CockpitView view;
        view.key = bs.ReadByte();
        view.fov = bs.ReadShort();
        bs.ReadInt32LE();
        bs.ReadUShort();
        bs.ReadUShort();
        view.angle_x = bs.ReadShort();
        view.angle_y = bs.ReadShort();
        view.angle_z = bs.ReadShort();
        // oeil en 24.8, Z en haut dans le fichier : libRS x = c0, y = c2, z = -c1
        float c0 = bs.ReadFixedFloatLE();
        float c1 = bs.ReadFixedFloatLE();
        float c2 = bs.ReadFixedFloatLE();
        view.eye = Vector3D(c0, c2, -c1);
        this->views.push_back(view);
        printf("CKPT/INFO vue %d : touche %d, champ %d, angles (%d, %d, %d), oeil (%.3f, %.3f, %.3f)\n", i, view.key, view.fov, view.angle_x, view.angle_y, view.angle_z, view.eye.x, view.eye.y, view.eye.z);
    }
}
void RSCockpit::parseARTP(uint8_t* data, size_t size) {
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    
    uint32_t tsize = data2[0] + (data2[1] << 8) + (data2[2] << 16) + (data2[3] << 24);
    pak->InitFromRAM("ARTP", data2, tsize);
    this->ARTP.InitFromPakArchive(pak);
}
void RSCockpit::parseVTMP(uint8_t* data, size_t size) {
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    this->VTMP.init(data2, size);
}
void RSCockpit::parseEJEC(uint8_t* data, size_t size) {
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("EJEC", data2, size);
    this->EJEC.InitFromPakArchive(pak);
}
void RSCockpit::parseGUNF(uint8_t* data, size_t size) {
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("GUNF", data2, size);
    this->GUNF.InitFromSubPakEntry(pak);
}
void RSCockpit::parseGHUD(uint8_t* data, size_t size) {
    uint8_t* data2 = this->newBuffer(size);
    memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("GHUD", data2, size);
    this->GHUD.InitFromSubPakEntry(pak);
}
void RSCockpit::parseREAL(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;

    handlers["INFO"] = std::bind(&RSCockpit::parseREAL_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["OBJS"] = std::bind(&RSCockpit::parseREAL_OBJS, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseREAL_INFO(uint8_t* data, size_t size) {
    REAL.INFO = std::vector<uint8_t>(data, data + size);
}
/**
 * Parse a REAL.OBJS block.
 *
 * This function parses a REAL.OBJS block. This block contains the name of a
 * model file that is to be loaded. The model file is loaded from the
 * OBJECTS.TRE archive and is stored in the REAL.OBJS structure.
 *
 * @param data The data to parse.
 * @param size The size of the data to parse.
 */
void RSCockpit::parseREAL_OBJS(uint8_t* data, size_t size) {
    ByteStream reader(data, size);
    std::string name = reader.ReadString(size);
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    TreEntry* entry = this->asset_manager->GetEntryByName(this->asset_manager->object_root_path + name + ".IFF");
    REAL.OBJS = new RSEntity();
    REAL.OBJS->InitFromRAM(entry->data, entry->size, this->asset_manager->object_root_path + name + ".IFF");
}
void RSCockpit::parseCHUD(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["FILE"] = std::bind(&RSCockpit::parseCHUD_FILE, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseCHUD_FILE(uint8_t* data, size_t size) {
    ByteStream reader(data, size);
    CHUD.FILE = reader.ReadString(size);
}
void RSCockpit::parseMONI(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;

    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SPOT"] = std::bind(&RSCockpit::parseMONI_SPOT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSCockpit::parseMONI_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MFDS"] = std::bind(&RSCockpit::parseMONI_MFDS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INST"] = std::bind(&RSCockpit::parseMONI_INST, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_INFO(uint8_t* data, size_t size) {
    this->MONI.INFO = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_SPOT(uint8_t* data, size_t size) {
    this->MONI.SPOT = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_SHAP(uint8_t* data, size_t size) {
    int offset = 20;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lz;
        size_t csize=0;
        uint8_t *uncompressed_data = lz.DecodeLZW(data+6, size-6, csize);
        data = uncompressed_data;
        size = csize;
        offset = 8;
    }
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    // shape 20 byte offset, don't know why
    this->MONI.SHAP.init(shape_data+offset, size - offset);
}
void RSCockpit::parseMONI_DAMG(uint8_t* data, size_t size) {
	uint8_t *data2;
	data2 = this->newBuffer(size);
	memcpy(data2, data, size);
    this->MONI.DAMG.init(data2, size);
}
/**
 * @brief Parse an IFF MONI_MFDS chunk
 *
 * Parse an IFF MONI_MFDS chunk, which contains the MFDs of the cockpit
 *
 * @param data Pointer to the memory block to parse
 * @param size The size of the block of memory to parse
 */
void RSCockpit::parseMONI_MFDS(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;

    handlers["COMM"] = std::bind(&RSCockpit::parseMONI_MFDS_COMM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AARD"] = std::bind(&RSCockpit::parseMONI_MFDS_AARD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AGRD"] = std::bind(&RSCockpit::parseMONI_MFDS_AGRD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GCAM"] = std::bind(&RSCockpit::parseMONI_MFDS_GCAM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WEAP"] = std::bind(&RSCockpit::parseMONI_MFDS_WEAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSCockpit::parseMONI_MFDS_DAMG, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_COMM(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_MFDS_COMM_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_COMM_INFO(uint8_t* data, size_t size) {
    this->MONI.MFDS.COMM.INFO = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_MFDS_AARD(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_MFDS_AARD_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_MFDS_AARD_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_AARD_INFO(uint8_t* data, size_t size) {
    this->MONI.MFDS.AARD.INFO = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_MFDS_AARD_SHAP(uint8_t* data, size_t size) {
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("AARD",shape_data, size);
    this->MONI.MFDS.AARD.ARTS.InitFromSubPakEntry(pak);
}
void RSCockpit::parseMONI_MFDS_AGRD(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_MFDS_AGRD_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_MFDS_AGRD_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_AGRD_INFO(uint8_t* data, size_t size) {
    this->MONI.MFDS.AGRD.INFO = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_MFDS_AGRD_SHAP(uint8_t* data, size_t size) {
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("AGRD",shape_data, size);
    this->MONI.MFDS.AGRD.ARTS.InitFromSubPakEntry(pak);
}
void RSCockpit::parseMONI_MFDS_GCAM(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_MFDS_GCAM_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_MFDS_GCAM_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_GCAM_INFO(uint8_t* data, size_t size) {
    this->MONI.MFDS.GCAM.INFO = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_MFDS_GCAM_SHAP(uint8_t* data, size_t size) {
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("GCAM",shape_data, size);
    this->MONI.MFDS.GCAM.ARTS.InitFromSubPakEntry(pak);
}
void RSCockpit::parseMONI_MFDS_WEAP(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_MFDS_WEAP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_MFDS_WEAP_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_WEAP_INFO(uint8_t* data, size_t size) {
    this->MONI.MFDS.WEAP.INFO = std::vector<uint8_t>(data, data + size);
    MfdWeaponInfo &info = this->MONI.MFDS.WEAP_INFO;
    ByteStream stream(data, size);
    uint8_t field_6 = stream.ReadByte();
    uint8_t field_7 = stream.ReadByte();
    uint8_t field_3 = stream.ReadByte();
    int16_t field_13 = stream.ReadShort();
    uint8_t field_8 = stream.ReadByte();
    uint8_t field_27 = stream.ReadByte();
    info.arts.x = stream.ReadShort();
    info.arts.y = stream.ReadShort();
    uint8_t nb_hardpoints = stream.ReadByte();
    info.hardpoint_shapes.clear();
    info.hardpoint_counts.clear();
    for (int i = 0; i < nb_hardpoints; i++) {
        Point2D position;
        position.x = stream.ReadShort();
        position.y = stream.ReadShort();
        info.hardpoint_shapes.push_back(position);
    }
    for (int i = 0; i < nb_hardpoints; i++) {
        Point2D position;
        position.x = stream.ReadShort();
        position.y = stream.ReadShort();
        info.hardpoint_counts.push_back(position);
    }
    info.selected_count.x = stream.ReadShort();
    info.selected_count.y = stream.ReadShort();
    int16_t field_56 = stream.ReadShort();
    info.chaff.x = stream.ReadShort();
    info.chaff.y = stream.ReadShort();
    info.flare.x = stream.ReadShort();
    info.flare.y = stream.ReadShort();
    printf("COCKPIT: WEAP INFO %zu octets, champs %d %d %d %d %d %d %d, image (%d, %d), %d points d'emport, arme choisie (%d, %d), paillettes (%d, %d), fusees (%d, %d)\n", size, field_6, field_7, field_3, field_13, field_8, field_27, field_56, info.arts.x, info.arts.y, nb_hardpoints, info.selected_count.x, info.selected_count.y, info.chaff.x, info.chaff.y, info.flare.x, info.flare.y);
}
void RSCockpit::parseMONI_MFDS_WEAP_SHAP(uint8_t* data, size_t size) {
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("WEAP",shape_data, size);
    this->MONI.MFDS.WEAP.ARTS.InitFromSubPakEntry(pak);
}

void RSCockpit::parseMONI_MFDS_DAMG(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_MFDS_DAMG_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_MFDS_DAMG_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_MFDS_DAMG_INFO(uint8_t* data, size_t size) {
    this->MONI.MFDS.DAMG.INFO = std::vector<uint8_t>(data, data + size);
}
void RSCockpit::parseMONI_MFDS_DAMG_SHAP(uint8_t* data, size_t size) {
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("DAMG",shape_data, size);
    this->MONI.MFDS.DAMG.ARTS.InitFromSubPakEntry(pak);
}
/**
 * @brief Parse an IFF MONI_INST chunk
 *
 * Parse an IFF MONI_INST chunk, which contains the instruments of the cockpit
 *
 * @param data Pointer to the memory block to parse
 * @param size The size of the block of memory to parse
 */
void RSCockpit::parseMONI_INST(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;

    handlers["RAWS"] = std::bind(&RSCockpit::parseMONI_INST_RAWS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ALTI"] = std::bind(&RSCockpit::parseMONI_INST_ALTI, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AIRS"] = std::bind(&RSCockpit::parseMONI_INST_AIRS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MWRN"] = std::bind(&RSCockpit::parseMONI_INST_MWRN, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_INST_RAWS(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_INST_RAWS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_INST_RAWS_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_INST_RAWS_INFO(uint8_t* data, size_t size) {
    this->MONI.INST.RAWS.INFO = std::vector<uint8_t>(data, data + size);
    ByteStream reader(data, size);
    this->MONI.INST.RAWS.width = reader.ReadUShort();
    this->MONI.INST.RAWS.height = reader.ReadUShort();
    this->MONI.INST.RAWS.zoom_x = reader.ReadUShort(); // skip
    this->MONI.INST.RAWS.zoom_y = reader.ReadUShort(); // skip
    reader.ReadUShort(); // skip
    reader.ReadUShort(); // skip
    reader.ReadUShort(); // skip
    reader.ReadUShort(); // skip
    reader.ReadShort();
    reader.ReadShort();
    
    this->MONI.INST.RAWS.x = reader.ReadShort();
    this->MONI.INST.RAWS.y = reader.ReadShort();
    
    
}
void RSCockpit::parseMONI_INST_RAWS_SHAP(uint8_t* data, size_t size) {

    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["SYMB"] = std::bind(&RSCockpit::parseMONI_INST_RAWS_SHAP_SYMB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ZOOM"] = std::bind(&RSCockpit::parseMONI_INST_RAWS_SHAP_ZOOM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["NORM"] = std::bind(&RSCockpit::parseMONI_INST_RAWS_SHAP_NORM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);

	
}
void RSCockpit::parseMONI_INST_RAWS_SHAP_SYMB(uint8_t* data, size_t size) {
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("SYMB",shape_data, size);
    this->MONI.INST.RAWS.SYMB.InitFromSubPakEntry(pak);
}
void RSCockpit::parseMONI_INST_RAWS_SHAP_ZOOM(uint8_t* data, size_t size) {
    int offset = 0;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lz;
        size_t csize=0;
        uint8_t *uncompressed_data = lz.DecodeLZW(data+6, size-6, csize);
        data = uncompressed_data;
        size = csize;
        offset = 8;
    }
	uint8_t *shape_data;
	shape_data = this->newBuffer(size);
	memcpy(shape_data, data, size);
    this->MONI.INST.RAWS.ZOOM.init(shape_data+offset, size - offset);
}
void RSCockpit::parseMONI_INST_RAWS_SHAP_NORM(uint8_t* data, size_t size) {
    int offset = 0;
    uint8_t *shape_data;
    if (data[0] == 'L' && data[1] == 'Z') {
        LZBuffer lz;
        size_t csize=0;
        uint8_t *uncompressed_data = lz.DecodeLZW(data+6, size-6, csize);
        data = uncompressed_data;
        size = csize;
        offset = 8;
        shape_data = this->newBuffer(size);
        memcpy(shape_data, data, size);
        // shape 20 byte offset, don't know why
        this->MONI.INST.RAWS.NORM.init(shape_data+offset, size - offset);
    } else {
        shape_data = this->newBuffer(size);
        memcpy(shape_data, data, size);
        PakArchive* pak = this->newArchive();
        pak->InitFromRAM("ARTP", shape_data, size);
        RSImageSet *imgset = new RSImageSet();
        imgset->InitFromSubPakEntry(pak);
        this->MONI.INST.RAWS.NORM = *imgset->GetShape(0);
        imgset->releaseShapes();
        delete imgset;
    }
}
void RSCockpit::parseMONI_INST_ALTI(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_INST_ALTI_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_INST_ALTI_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_INST_ALTI_INFO(uint8_t* data, size_t size) {
    this->MONI.INST.ALTI.INFO = std::vector<uint8_t>(data, data + size);
    ByteStream reader(data, size);
    this->MONI.INST.ALTI.x = reader.ReadUShort();
    this->MONI.INST.ALTI.y = reader.ReadUShort();
}
void RSCockpit::parseMONI_INST_ALTI_SHAP(uint8_t* data, size_t size) {
	uint8_t *data2;
	data2 = this->newBuffer(size);
	memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("ARTP", data2, size);
    this->MONI.INST.ALTI.ARTS.InitFromSubPakEntry(pak);
}
void RSCockpit::parseMONI_INST_AIRS(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_INST_AIRS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_INST_AIRS_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSCockpit::parseMONI_INST_AIRS_INFO(uint8_t* data, size_t size) {
    this->MONI.INST.AIRS.INFO = std::vector<uint8_t>(data, data + size);
    ByteStream reader(data, size);
    this->MONI.INST.AIRS.x = reader.ReadUShort();
    this->MONI.INST.AIRS.y = reader.ReadUShort();
}
void RSCockpit::parseMONI_INST_AIRS_SHAP(uint8_t* data, size_t size) {
	uint8_t *data2;
	data2 = this->newBuffer(size);
	memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("ARTP", data2, size);
    this->MONI.INST.AIRS.ARTS.InitFromSubPakEntry(pak);
}
void RSCockpit::parseMONI_INST_MWRN(uint8_t* data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t* data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSCockpit::parseMONI_INST_MWRN_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSCockpit::parseMONI_INST_MWRN_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSCockpit::parseMONI_INST_MWRN_INFO(uint8_t* data, size_t size) {
    this->MONI.INST.MWRN.INFO = std::vector<uint8_t>(data, data + size);
    ByteStream reader(data, size);
    reader.ReadUShort();
    reader.ReadUShort();
    this->MONI.INST.MWRN.zoom_x = reader.ReadUShort();
    this->MONI.INST.MWRN.zoom_y = reader.ReadUShort();
    this->MONI.INST.MWRN.x = reader.ReadUShort();
    this->MONI.INST.MWRN.y = reader.ReadUShort();
    

}
void RSCockpit::parseMONI_INST_MWRN_SHAP(uint8_t* data, size_t size) {
    uint8_t *data2;
	data2 = this->newBuffer(size);
	memcpy(data2, data, size);
    PakArchive* pak = this->newArchive();
    pak->InitFromRAM("ARTP", data2, size);
    this->MONI.INST.MWRN.ARTS.InitFromSubPakEntry(pak);
}
void RSCockpit::parseFADE(uint8_t* data, size_t size) {
    this->FADE = std::vector<uint8_t>(data, data + size);
    ByteStream stream(data, size);
    FadeSettings &fade = this->fade_settings;
    fade.positive_g = stream.ReadFixedFloatLE();
    float positive_reference = stream.ReadFixedFloatLE();
    fade.negative_g = stream.ReadFixedFloatLE();
    float negative_reference = stream.ReadFixedFloatLE();
    float reference_rate = stream.ReadFixedFloatLE();
    fade.recovery_rate = stream.ReadFixedFloatLE();
    fade.reserve = stream.ReadFixedFloatLE();
    fade.grey_end = stream.ReadFixedFloatLE();
    fade.negative_color.x = stream.ReadByte() / 63.0f;
    fade.negative_color.y = stream.ReadByte() / 63.0f;
    fade.negative_color.z = stream.ReadByte() / 63.0f;
    fade.glare_level = stream.ReadFixedFloatLE();
    fade.glare_angle = stream.ReadFixedFloatLE();
    fade.glare_color.x = stream.ReadByte() / 63.0f;
    fade.glare_color.y = stream.ReadByte() / 63.0f;
    fade.glare_color.z = stream.ReadByte() / 63.0f;
    fade.positive_rate = reference_rate / (positive_reference - fade.positive_g);
    fade.negative_rate = reference_rate / (negative_reference - fade.negative_g);
    this->has_fade = true;
}