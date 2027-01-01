//
//  RSMap.cpp
//  libRealSpace
//
//  Created by Fabien Sanglard on 12/30/2013.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//

#include "RSArea.h"
#include "../engine/Config.hpp"
#include "../engine/SCRenderer.h"
#include <cmath>
#include <random>
std::mt19937 rng(42);

int randInt (int max) {
    return std::uniform_int_distribution<int>(0, max - 1)(rng);
}
float randFloat(float min, float max) {
    return std::uniform_real_distribution<float>(min, max)(rng);
}

RSArea::RSArea() {

}
RSArea::~RSArea() {
    if (this->archive != nullptr) {
        this->archive->release();
        delete this->archive;
        this->archive = nullptr;
    }
    delete[] this->archive_data;
    this->archive_data = nullptr;
    for (auto overlay : objectOverlay) {
        delete[] overlay.vertices;
        overlay.vertices = nullptr;
        overlay.nbTriangles = 0;
    }
    while (!textures.empty()) {
        RSMapTextureSet *set = textures.back();
        textures.pop_back();
        delete set;
    }
}

#define OBJ_ENTRY_SIZE 0x46
#define OBJ_ENTRY_NUM_OBJECTS_FIELD 0x2
void RSArea::ParseObjects() {
    /*
        The OBJ file seems to have a pattern:
            It is a PAK archive
            For each entry in the PAK
            short: num records
                X records of length 0x46
            Record format :
                7 bytes for name
                1 bytes unknown (sometimes 0x00 sometimes 0xC3
                4 bytes unknown
                12 bytes for coordinates ?
    */
    PakEntry *objectsFilesLocation = archive->GetEntry(5);
    objectsFilesLocation = archive->GetEntry(5);

    PakArchive objectFiles;
    objectFiles.InitFromRAM("PAK Objects from RAM", objectsFilesLocation->data, objectsFilesLocation->size);

    for (size_t i = 0; i < objectFiles.GetNumEntries(); i++) {
        PakEntry *entry = objectFiles.GetEntry(i);
        if (entry->size == 0)
            continue;
        entry = objectFiles.GetEntry(i);
        ByteStream sizeGetter(entry->data, entry->size);
        uint16_t numObjs = sizeGetter.ReadUShort();

        for (int j = 0; j < numObjs; j++) {

            ByteStream reader(entry->data + OBJ_ENTRY_NUM_OBJECTS_FIELD + OBJ_ENTRY_SIZE * j, entry->size-OBJ_ENTRY_NUM_OBJECTS_FIELD - OBJ_ENTRY_SIZE * j);
            MapObject mapObject;

            for (int k = 0; k < 8; k++)
                mapObject.name[k] = reader.ReadByte();
            mapObject.name[8] = 0;

            mapObject.unknowns.push_back(reader.ReadByte());
            mapObject.unknowns.push_back(reader.ReadByte());
            mapObject.unknowns.push_back(reader.ReadByte());
            mapObject.unknowns.push_back(reader.ReadByte());
            mapObject.unknowns.push_back(reader.ReadByte());

            for (int k = 0; k < 8; k++)
                mapObject.destroyedName[k] = reader.ReadByte();
            mapObject.destroyedName[8] = 0;

            //mapObject.unknowns.push_back(reader.ReadByte());
            mapObject.unknowns.push_back(reader.ReadByte());
            mapObject.position.x = reader.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            mapObject.position.z = -reader.ReadFixedFloatLE() * BLOCK_COORD_SCALE;
            mapObject.position.y = reader.ReadFixedFloatLE() * HEIGH_MAP_SCALE;
            for (int row = 0; row < 3; row++) {
                for (int column = 0; column < 3; column++) {
                    mapObject.orientation[row][column] = reader.ReadFixedFloatLE();
                }
            }
            mapObject.entity = nullptr;
            objects.push_back(mapObject);
        }
    }
    objectFiles.release();
}

void RSArea::ParseTriFile(PakEntry *entry) {
    if (entry->size <= 0)
        return;

    AreaOverlay overTheMapIsTheRunway;
    size_t      read = 0;
    ByteStream  stream(entry->data, entry->size);

    // --- en-tête : 4 × u16 LE ---
    int numvertice = stream.ReadUShort(); read += 2;
    int nbpoly     = stream.ReadUShort(); read += 2;
    int param2     = stream.ReadUShort(); read += 2;
    int param3     = stream.ReadUShort(); read += 2;
    overTheMapIsTheRunway.param2 = (uint16_t)param2;
    overTheMapIsTheRunway.param3 = (uint16_t)param3;

    // --- 1. sommets : numvertice × 13 octets (i32 X, i32 Z, i32 Y, u8 pad) ---
    AoVPoints *vertices = new AoVPoints[numvertice];
    overTheMapIsTheRunway.lx = overTheMapIsTheRunway.ly = 0;
    overTheMapIsTheRunway.hx = overTheMapIsTheRunway.hy = 0;

    for (int i = 0; i < numvertice; i++) {
        AoVPoints *v = &vertices[i];
        v->x   = stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE; read += 4;
        v->z   = -stream.ReadFixedFloatLE() * BLOCK_COORD_SCALE; read += 4;
        v->y   = stream.ReadFixedFloatLE() * HEIGH_MAP_SCALE;   read += 4;
        v->pad = stream.ReadByte();                             read += 1;

        if (i == 0) {
            overTheMapIsTheRunway.lx = overTheMapIsTheRunway.hx = v->x;
            overTheMapIsTheRunway.ly = overTheMapIsTheRunway.hy = v->z;
        }
        overTheMapIsTheRunway.lx = v->x < overTheMapIsTheRunway.lx ? v->x : overTheMapIsTheRunway.lx;
        overTheMapIsTheRunway.ly = v->z < overTheMapIsTheRunway.ly ? v->z : overTheMapIsTheRunway.ly;
        overTheMapIsTheRunway.hx = v->x > overTheMapIsTheRunway.hx ? v->x : overTheMapIsTheRunway.hx;
        overTheMapIsTheRunway.hy = v->z > overTheMapIsTheRunway.hy ? v->z : overTheMapIsTheRunway.hy;
        overTheMapIsTheRunway.verticesVec.push_back(*v);
    }
    overTheMapIsTheRunway.vertices = vertices;

    // --- 2. polygones : nbpoly × 16 octets ---
    overTheMapIsTheRunway.nbTriangles = 0;
    for (int i = 0; i < nbpoly; i++) {
        AreaOverlayTriangles aot;
        aot.flag0          = stream.ReadByte();   read += 1;
        aot.verticesIdx[0] = stream.ReadUShort(); read += 2;
        aot.verticesIdx[1] = stream.ReadUShort(); read += 2;
        aot.verticesIdx[2] = stream.ReadUShort(); read += 2;
        aot.type           = stream.ReadByte();   read += 1;
        aot.color          = stream.ReadUShort(); read += 2;
        for (int k = 0; k < 3; k++) {
            aot.uv[k].u = stream.ReadByte();
            aot.uv[k].v = stream.ReadByte();
        }
        read += 6;

        for (int k = 0; k < 3; k++) {
            if (aot.verticesIdx[k] >= numvertice) {
                printf("Warning: TRI vertex index out of bounds: %u >= %d\n",
                       aot.verticesIdx[k], numvertice);
                aot.verticesIdx[k] = 0;
            }
        }
        overTheMapIsTheRunway.trianles[overTheMapIsTheRunway.nbTriangles++] = aot;
    }

    // --- 3. table param3 : param3 × u16 (runs [count, polyIdx...], 0xFFFF = liste vide) ---
    overTheMapIsTheRunway.param3Table.reserve(param3);
    for (int i = 0; i < param3; i++) {
        overTheMapIsTheRunway.param3Table.push_back(stream.ReadUShort());
        read += 2;
    }

    // --- 4. grille : param2*param2 × u16 (chaque case = index dans param3Table) ---
    int ncell = param2 * param2;
    overTheMapIsTheRunway.grid.reserve(ncell);
    for (int i = 0; i < ncell; i++) {
        overTheMapIsTheRunway.grid.push_back(stream.ReadUShort());
        read += 2;
    }

    // --- drawList : union ordonnée des polygones référencés ; repli sur 0..nbpoly-1 ---
    std::vector<char> seen(nbpoly, 0);
    for (int c = 0; c < ncell; c++) {
        uint16_t g = overTheMapIsTheRunway.grid[c];
        if (g >= overTheMapIsTheRunway.param3Table.size())          continue;
        if (overTheMapIsTheRunway.param3Table[g] == 0xFFFF)         continue;   // case vide
        uint16_t count = overTheMapIsTheRunway.param3Table[g];
        for (uint16_t k = 0; k < count && (g + 1 + k) < overTheMapIsTheRunway.param3Table.size(); k++) {
            uint16_t idx = overTheMapIsTheRunway.param3Table[g + 1 + k];
            if (idx < nbpoly && !seen[idx]) {
                seen[idx] = 1;
                overTheMapIsTheRunway.drawList.push_back(idx);
            }
        }
    }
    if (overTheMapIsTheRunway.drawList.empty())
        for (int i = 0; i < nbpoly; i++)
            overTheMapIsTheRunway.drawList.push_back((uint16_t)i);

    if (read != entry->size)
        printf("Warning: TRI file read mismatch: %zu != %zu\n", read, entry->size);

    objectOverlay.push_back(overTheMapIsTheRunway);
}

void RSArea::ParseTrigo() {

    PakEntry *entry;
    entry = archive->GetEntry(4);

    PakArchive triFiles;
    triFiles.InitFromRAM(".TRI", entry->data, entry->size);

    for (size_t i = 0; i < triFiles.GetNumEntries(); i++) {

        PakEntry *entry = triFiles.GetEntry(i);
        ParseTriFile(entry);
    }
    triFiles.release();
}

#define LAND_TYPE_SEA 0
#define LAND_TYPE_DESERT 1
#define LAND_TYPE_GROUND 2
#define LAND_TYPE_SAVANNAH 3
#define LAND_TYPE_TAIGA 4
#define LAND_TYPE_TUNDRA 5
#define LAND_TYPE_SNOW 6

#define BYTETOBINARYPATTERN "%d%d%d%d%d%d%d%d"
#define BYTETOBINARY(byte)                                                                                             \
    (byte & 0x80 ? 1 : 0), (byte & 0x40 ? 1 : 0), (byte & 0x20 ? 1 : 0), (byte & 0x10 ? 1 : 0), (byte & 0x08 ? 1 : 0), \
        (byte & 0x04 ? 1 : 0), (byte & 0x02 ? 1 : 0), (byte & 0x01 ? 1 : 0)

#define TEX_ZERO (0 / 64.0f)
#define TEX_ONE (64 / 64.0f)

// What is this offset ? It is used to get rid of the red delimitations
// in the 64x64 textures.
#define OFFSET (2.0f / 64.0f)
static const float textTrianCoo64[2][3][2] = {

    {{TEX_ZERO, TEX_ZERO + OFFSET},
     {TEX_ONE - 2 * OFFSET, TEX_ONE - OFFSET},
     {TEX_ZERO, TEX_ONE - OFFSET}}, // LOWER_TRIANGE

    {{TEX_ZERO + 2 * OFFSET, TEX_ZERO + OFFSET},
     {TEX_ONE, TEX_ZERO + OFFSET},
     {TEX_ONE, TEX_ONE - OFFSET}} // UPPER_TRIANGE
};

static const float textTrianCoo[2][3][2] = {

    {{TEX_ZERO, TEX_ZERO}, {TEX_ONE, TEX_ONE}, {TEX_ZERO, TEX_ONE}}, // LOWER_TRIANGE

    {{TEX_ZERO, TEX_ZERO}, {TEX_ONE, TEX_ZERO}, {TEX_ONE, TEX_ONE}} // UPPER_TRIANGE
};

// u, v d'une texture du sol : l'image entière sur la case (table selon la largeur de l'image)
void RSArea::cellUV(uint16_t imageID, int triangle, float uv[3][2]) {
    const float (*coords)[3][2] = textTrianCoo;
    RSImage *image = imageID != 0xFF ? this->GetImageByID(imageID) : nullptr;
    if (image != nullptr && image->width < 128) {
        coords = textTrianCoo64;
    }
    for (int corner = 0; corner < 3; corner++) {
        uv[corner][0] = coords[triangle][corner][0];
        uv[corner][1] = coords[triangle][corner][1];
    }
}

// A lod features
// A block features either 25, 100 or 400 vertex
void RSArea::ParseBlocks(size_t lod, PakEntry *entry, size_t blockDim) {

    PakArchive blocksPAL;
    blocksPAL.InitFromRAM("BLOCKS", entry->data, entry->size);
    for (size_t i = 0; i < blocksPAL.GetNumEntries(); i++) { // Iterate over the BLOCKS_PER_MAP block entries.

        // SRC Asset Block
        PakEntry *blockEntry = blocksPAL.GetEntry(i);

        // DST custom block
        AreaBlock *block = &blocks[lod][i];

        block->sideSize = static_cast<int32_t>(blockDim);

        ByteStream vertStream(blockEntry->data, blockEntry->size);
        for (size_t vertexID = 0; vertexID < blockDim * blockDim; vertexID++) {

            MapVertex *vertex = &block->vertice[vertexID];

            int16_t height;
            height = vertStream.ReadShort();
            
            vertex->flag = vertStream.ReadByte();
            vertex->type = vertStream.ReadByte();

            vertex->upperImageID = vertStream.ReadByte();
            vertex->lowerImageID = vertStream.ReadByte();
            this->cellUV(vertex->lowerImageID, 0, vertex->lowerUV);
            this->cellUV(vertex->upperImageID, 1, vertex->upperUV);
            vertex->height = height;
            this->terrainColor(vertex->type, vertex->flag, vertex->color);

            vertex->v.y = height * HEIGH_MAP_SCALE;

            vertex->v.x = i % BLOCK_PER_MAP_SIDE * BLOCK_WIDTH + (vertexID % blockDim) / (float)(blockDim)*BLOCK_WIDTH;
            vertex->v.z = i / BLOCK_PER_MAP_SIDE * BLOCK_WIDTH + (vertexID / blockDim) / (float)(blockDim)*BLOCK_WIDTH;
            vertex->v.x += -BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
            vertex->v.z += -BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;

        }
    }
    blocksPAL.release();
}
void RSArea::terrainColor(uint8_t base, uint8_t light, float *color) {
    this->toneColor(this->terrainTone(base, light), color);
}

int RSArea::terrainTone(uint8_t base, uint8_t light) {
    PaletteRange *range = &this->palette.ranges[0];
    if (base < this->palette.ranges.size()) {
        range = &this->palette.ranges[base];
    }
    int tone = range->first + ((light * range->shades + 128) >> 8);
    if (tone > 255) {
        tone = 255;
    }
    return tone;
}

const MapVertex *RSArea::highestVertex(const MapVertex *tri0, const MapVertex *tri1, const MapVertex *tri2) {
    const MapVertex *highest = tri0;
    if ((uint16_t)tri1->height >= (uint16_t)highest->height) {
        highest = tri1;
    }
    if ((uint16_t)tri2->height >= (uint16_t)highest->height) {
        highest = tri2;
    }
    return highest;
}
void RSArea::triangleColors(MapVertex *tri0, MapVertex *tri1, MapVertex *tri2, float colors[3][4]) {
    uint8_t base = this->highestVertex(tri0, tri1, tri2)->type;
    int tones[3];
    tones[0] = this->terrainTone(base, tri0->flag);
    tones[1] = this->terrainTone(base, tri1->flag);
    tones[2] = this->terrainTone(base, tri2->flag);
    if (this->terrain_flat) {
        int average = (tones[0] + tones[1] + tones[2]) / 3;
        tones[0] = average;
        tones[1] = average;
        tones[2] = average;
    }
    for (int i = 0; i < 3; i++) {
        this->toneColor(tones[i], colors[i]);
    }
}

void RSArea::toneColor(int tone, float *color) {
    Texel *texel = this->palette.GetColorPalette()->GetRGBColor((uint8_t)tone);
    color[0] = texel->r / 255.0f;
    color[1] = texel->g / 255.0f;
    color[2] = texel->b / 255.0f;
    float luminance = 0.299f * color[0] + 0.587f * color[1] + 0.114f * color[2];
    if (luminance > 0.0f && luminance < this->terrain_shadow_range) {
        float depth = 1.0f - luminance / this->terrain_shadow_range;
        float factor = (luminance + this->terrain_shadow_lift * depth * depth) / luminance;
        for (int i = 0; i < 3; i++) {
            color[i] = color[i] * factor;
            if (color[i] > 1.0f) {
                color[i] = 1.0f;
            }
        }
    }
    color[3] = 1.0f;
}

void RSArea::ParseElevations(void) {

    PakEntry *entry;

    entry = archive->GetEntry(6);

    ByteStream stream(entry->data, entry->size);

    for (size_t i = 0; i < BLOCKS_PER_MAP; i++) {
        elevation[i] = stream.ReadUShort();
    }
}

void RSArea::ParseHeightMap(void) {

    PakEntry *entry;

    entry = archive->GetEntry(1);
    PakArchive fullPak;
    fullPak.InitFromRAM("FULLSIZE", entry->data, entry->size);
    ParseBlocks(BLOCK_LOD_MAX, entry, 20);
    fullPak.release();

    entry = archive->GetEntry(2);
    PakArchive medPak;
    medPak.InitFromRAM("MED SIZE", entry->data, entry->size);
    ParseBlocks(BLOCK_LOD_MED, entry, 10);
    medPak.release();

    entry = archive->GetEntry(3);
    PakArchive smallPak;
    smallPak.InitFromRAM("SMALSIZE", entry->data, entry->size);
    ParseBlocks(BLOCK_LOD_MIN, entry, 5);
    smallPak.release();
    ComputeTriangleColors();
    ComputeWaterShare();
    BuildSkirts();
    generateClouds(randInt(500), 15000, 15.0f);
    
}

RSImage *RSArea::GetImageByID(size_t ID) {
    if (ID >= textures[0]->GetNumImages())
        return textures[1]->GetImageById(ID-textures[0]->GetNumImages());
    return textures[0]->GetImageById(ID); 
}

void RSArea::InitFromPAKFileName(const char *pakFilename) {

    strcpy(name, pakFilename);

    // Check the PAK has 5 entries
    FileData *fileData = assetsManager.GetFileData(pakFilename);
    if (fileData == nullptr) {
        printf("Error: Cannot find area file %s\n", pakFilename);
        return;
    }
    this->InitFromRam(pakFilename, fileData->data, fileData->size);
}
void RSArea::InitFromZipFileName(std::string zipFilename) {
    TreEntry *treEntry = assetsManager.GetEntryByName(zipFilename);
    PKWareDecompressor decompressor;
    if (treEntry == nullptr) {
        printf("Error: Cannot find area file %s in TRE\n", zipFilename.c_str());
        return;
    }
    size_t uncompSize = 0;
    this->archive_data = decompressor.DecompressPKWare(treEntry->data, treEntry->size, uncompSize);
    this->InitFromRam(zipFilename.c_str(), this->archive_data, uncompSize);
}
void RSArea::InitFromRam(const char *pakFilename, uint8_t *data, size_t size) {
    AssetManager &assets = AssetManager::instance();
    Config &config = Config::instance();
    TreEntry *entries = (TreEntry *)assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (entries) {
        palette.initFromFileRam(entries->data, entries->size);    
    }
    this->terrain_shadow_lift = config.getInt("Game", "terrain_shadow_lift", 8) / 100.0f;
    this->terrain_shadow_range = config.getInt("Game", "terrain_shadow_range", 35) / 100.0f;
    this->terrain_flat = config.getBool("Game", "terrain_flat", false);
    for (int group = 0; group < TERRAIN_GROUP_OTHERS; group++) {
        this->texture_group_shown[group] = config.getBool("Game", textureGroupKey((TerrainTextureGroup)group), true);
    }
    this->texture_group_shown[TERRAIN_GROUP_OTHERS] = true;
    this->runways_detailed = config.getBool("Game", "terrain_runways", true);
    
    this->archive = new PakArchive();
    this->archive->InitFromRAM(pakFilename, data, size);
    this->objects.clear();
    this->objects.shrink_to_fit();

    this->objectOverlay.clear();
    this->textures.clear();
    // Check that we have 6 entries.
    if (archive->GetNumEntries() != 7) {
        printf("***Error: An area PAK file should have 7 files:\n");
        printf("        - IFF file.\n");
        printf("        - 1 file containing records of size 2400.\n");
        printf("        - 1 file containing records of size 600 (mipmaps of the 2400 records ?)\n");
        printf("        - 1  file containing records of size 150 (mipmaps of the 600  records ?)\n");
        printf("        - 1 file containing the map 3D data (MAURITAN.TRI).\n");
        printf("        - 1 file containing the objects locations on the map (MAURITAN.OBJ).\n"); // COMPLETELY REVERSE
                                                                                                  // ENGINEERED !!!!
        printf("        - 1 file containing MAURITAN.AVG (I assume Average of something ?)\n");
        return;
    }

    // Load the textures from the PAKs (TXMPACK.PAK and ACCPACK.PAK) within TEXTURES.TRE.
    /*
            Note: This is the bruteforce approach and not very good:
                I feel like the right way would be to be able to parse the AREA info
                (the first IFF entry which seems to contain textures references.)
                And load only those from the TXM PACK. This is probably how they did
                it on a machine with only 4MB of RAM.

    */

    // Find the texture PAKS.
    TreEntry *treEntry = NULL;
    RSMapTextureSet *set;

    treEntry = assetsManager.GetEntryByName(assetsManager.txm_filename);
    PakArchive txmPakArchive;
    txmPakArchive.InitFromRAM("TXMPACK", treEntry->data, treEntry->size);
    set = new RSMapTextureSet();
    set->InitFromPAK(&txmPakArchive);
    txmPakArchive.release();
    textures.push_back(set);

    // ACCPACK.PAK seems to contain runway textures
    treEntry = assetsManager.GetEntryByName(assetsManager.acc_filename);
    PakArchive accPakArchive;
    accPakArchive.InitFromRAM("ACCPACK.PAK", treEntry->data, treEntry->size);
    set = new RSMapTextureSet();
    set->InitFromPAK(&accPakArchive);
    accPakArchive.release();
    textures.push_back(set);

    // Parse the meta datas.
    ParseElevations();
    //ParseMetadata();
    PakEntry *entry = archive->GetEntry(0);

    parseTERA(entry->data, entry->size);

    ParseObjects();
    ParseTrigo();

    ParseHeightMap();
}
float RSArea::getGroundLevel(int BLOC, float x, float y) {
    if (BLOC < 0 || BLOC >= BLOCKS_PER_MAP)
        return 0;

    const AreaBlock& block = blocks[0][BLOC];
    const int gridSize = block.sideSize; // 20 pour LOD max
    
    // Calculer les limites du bloc
    int blocIndexX = BLOC % BLOCK_PER_MAP_SIDE;
    int blocIndexY = BLOC / BLOCK_PER_MAP_SIDE;
    float blocMinX = blocIndexX * BLOCK_WIDTH - BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    float blocMinZ = blocIndexY * BLOCK_WIDTH - BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    
    // Trouver le vertex le plus proche directement en comparant les coordonnées réelles
    float bestDistance = (std::numeric_limits<float>::max)();
    int bestIndex = 0;
    
    for (int i = 0; i < gridSize * gridSize; i++) {
        const MapVertex& v = block.vertice[i];
        float dx = x - v.v.x;
        float dz = y - v.v.z;
        float distanceSquared = dx * dx + dz * dz;
        
        if (distanceSquared < bestDistance) {
            bestDistance = distanceSquared;
            bestIndex = i;
        }
    }
    
    // Récupérer les indices de grille du vertex le plus proche
    int i0 = bestIndex % gridSize;
    int j0 = bestIndex / gridSize;
    
    // Si on est sur un bord, utiliser directement la hauteur du vertex
    if (i0 >= gridSize - 1 || j0 >= gridSize - 1) {
        return block.vertice[bestIndex].v.y + 5.0f;
    }
    
    int i1 = i0 + 1;
    int j1 = j0 + 1;
    
    // Récupérer les 4 vertices du quad pour interpolation
    const MapVertex* v00 = &block.vertice[j0 * gridSize + i0];
    const MapVertex* v10 = &block.vertice[j0 * gridSize + i1];
    const MapVertex* v01 = &block.vertice[j1 * gridSize + i0];
    const MapVertex* v11 = &block.vertice[j1 * gridSize + i1];
    
    // Calculer les facteurs d'interpolation en utilisant les coordonnées réelles des vertices
    float cellWidth = v10->v.x - v00->v.x;
    float cellDepth = v01->v.z - v00->v.z;
    
    float fx = 0.0f, fz = 0.0f;
    if (cellWidth > 0.0001f) {
        fx = (x - v00->v.x) / cellWidth;
    }
    if (cellDepth > 0.0001f) {
        fz = (y - v00->v.z) / cellDepth;
    }
    
    // Clamper les facteurs entre 0 et 1
    fx = (std::max)(0.0f, (std::min)(1.0f, fx));
    fz = (std::max)(0.0f, (std::min)(1.0f, fz));
    
    // Interpolation bilinéaire
    float h0 = v00->v.y * (1.0f - fx) + v10->v.y * fx;
    float h1 = v01->v.y * (1.0f - fx) + v11->v.y * fx;
    float height = h0 * (1.0f - fz) + h1 * fz;
    
    return height + 5.0f;
}
/*float RSArea::getGroundLevel(int BLOC, float x, float y) {
    if (BLOC < 0 || BLOC >= BLOCKS_PER_MAP)
        return 0;

    bool newcode = true;
    if (newcode) {
        // x et y correspondent respectivement à x et z des vertices
        float bestDistance = (std::numeric_limits<float>::max)();
        float resultY = 0;
        int cellule_id = 0;
        for (int i = 0; i < 400; i++) {
            const auto &vertex = blocks[0][BLOC].vertice[i].v;
            float dx = x - vertex.x;
            float dz = y - vertex.z;
            float distanceSquared = dx * dx + dz * dz;

            if (distanceSquared < bestDistance) {
                bestDistance = distanceSquared;
                resultY = vertex.y;
                cellule_id = i;
            }
        }
        return resultY+5;
    }
    

    if (BLOC < 0 || BLOC >= BLOCKS_PER_MAP)
        return 0;

    int verticeIndex = 0;
    int centerX = 0;
    int centerY = 0;
    int vX = static_cast<int>((x) + centerX);
    int vY = static_cast<int>((y) + centerY);

    vX = vX / 1000;
    vY = vY / 1000;

    vX = vX * 1000;
    vY = vY * 1000;

    for (int i = 0; i < 400; i++) {
        if ((blocks[0][BLOC].vertice[i].v.x >= vX) && (blocks[0][BLOC].vertice[i].v.z >= vY)) {
            return (blocks[0][BLOC].vertice[i].v.y + 5);
        }
    }
    return (blocks[0][BLOC].vertice[0].v.y);

    
}*/

int RSArea::vertexTypeAt(float x, float z) {
    int centerX = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    int centerY = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    int blocX = (int)(x + centerX) / BLOCK_WIDTH;
    int blocY = (int)(z + centerY) / BLOCK_WIDTH;
    if (blocX < 0 || blocY < 0 || blocX >= BLOCK_PER_MAP_SIDE || blocY >= BLOCK_PER_MAP_SIDE) {
        return -1;
    }
    const AreaBlock &block = blocks[0][blocY * BLOCK_PER_MAP_SIDE + blocX];
    float best = (std::numeric_limits<float>::max)();
    int type = -1;
    for (int i = 0; i < block.sideSize * block.sideSize; i++) {
        float dx = x - block.vertice[i].v.x;
        float dz = z - block.vertice[i].v.z;
        if (dx * dx + dz * dz < best) {
            best = dx * dx + dz * dz;
            type = block.vertice[i].type;
        }
    }
    return type;
}

int RSArea::craterTexture(int type, int weapon_id) {
    int texture = 0;
    if (weapon_id == 5) {
        texture = 3;
    } else if (weapon_id == 7) {
        texture = 6;
    }
    if (type == 1 || type == 6) {
        texture += 20;
    } else if (type == 2 || type == 5) {
        texture += 21;
    } else if (type == 3 || type == 4) {
        texture += 19;
    }
    return texture;
}

void RSArea::craterCorners(int type, float corner_u[3], float corner_v[3]) {
    if (type <= 3) {
        corner_u[0] = 2.0f;
        corner_v[0] = 1.0f;
        corner_u[1] = 63.0f;
        corner_v[1] = 1.0f;
        corner_u[2] = 63.0f;
        corner_v[2] = 62.0f;
    } else {
        corner_u[0] = 0.0f;
        corner_v[0] = 1.0f;
        corner_u[1] = 0.0f;
        corner_v[1] = 62.0f;
        corner_u[2] = 61.0f;
        corner_v[2] = 62.0f;
    }
}

// Terrain_AddCraterDecal_98CF0 (analysis/known_functions.json) : triangle couché sur le terrain, autour du cercle de l'impact ;
// texture = famille de l'arme (MK-20 3, Durandal 6, autres 0) + 20, 21 ou 19 selon le type du sol, dans les textures des surimpressions
// (image texture + 255, comme les triangles des pistes).
void RSArea::addCrater(Vector3D impact, float radius, int weapon_id) {
    if (!this->craters_enabled || weapon_id < 1 || weapon_id > 11) {
        return;
    }
    int type = this->vertexTypeAt(impact.x, impact.z);
    if (type <= 0) {
        printf("CRATER: pas de cratere (type du sol %d)\n", type);
        return;
    }
    int texture = this->craterTexture(type, weapon_id);
    // repère du jeu (c0 = est, c1 = nord) : (c0 + r, c1 + 1,859 r), (c0 + r, c1 - r), (c0 - 1,859 r, c1 - r) ; le nord est vers -z
    const float far_side = radius * 476.0f / 256.0f;
    float corner_x[3];
    float corner_z[3];
    corner_x[0] = impact.x + radius;
    corner_z[0] = impact.z - far_side;
    corner_x[1] = impact.x + radius;
    corner_z[1] = impact.z + radius;
    corner_x[2] = impact.x - far_side;
    corner_z[2] = impact.z + radius;
    float corner_u[3];
    float corner_v[3];
    this->craterCorners(type, corner_u, corner_v);
    // le triangle du cratère est découpé selon les triangles du terrain (cases de la grille du niveau 0 et leur diagonale) : chaque
    // morceau est plan sur le terrain, posé 1 m au-dessus ; ses coordonnées de texture suivent le triangle du cratère
    const float lift = 1.0f;
    const float half = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE / 2.0f;
    const float cell = BLOCK_WIDTH / (float)(std::max)(1, this->blocks[0][0].sideSize);
    float min_x = (std::min)({corner_x[0], corner_x[1], corner_x[2]});
    float max_x = (std::max)({corner_x[0], corner_x[1], corner_x[2]});
    float min_z = (std::min)({corner_z[0], corner_z[1], corner_z[2]});
    float max_z = (std::max)({corner_z[0], corner_z[1], corner_z[2]});
    float area2 = (corner_x[1] - corner_x[0]) * (corner_z[2] - corner_z[0]) - (corner_x[2] - corner_x[0]) * (corner_z[1] - corner_z[0]);
    AreaOverlay crater;
    int triangles = 0;
    for (int gz = (int)std::floor((min_z + half) / cell); gz <= (int)std::floor((max_z + half) / cell); gz++) {
        for (int gx = (int)std::floor((min_x + half) / cell); gx <= (int)std::floor((max_x + half) / cell); gx++) {
            for (int part = 0; part < 2; part++) {
                // triangle du terrain dans la case : fx >= fz (vers la droite) ou fx < fz (vers le bas), comme r4bridge::groundHeight
                std::vector<float> px(corner_x, corner_x + 3);
                std::vector<float> pz(corner_z, corner_z + 3);
                float x0 = gx * cell - half;
                float z0 = gz * cell - half;
                for (int edge = 0; edge < 5 && !px.empty(); edge++) {
                    std::vector<float> qx;
                    std::vector<float> qz;
                    for (size_t k = 0; k < px.size(); k++) {
                        size_t n = (k + 1) % px.size();
                        float d0;
                        float d1;
                        float fa = (px[k] - x0) / cell;
                        float ga = (pz[k] - z0) / cell;
                        float fb = (px[n] - x0) / cell;
                        float gb = (pz[n] - z0) / cell;
                        if (edge == 0) {
                            d0 = fa;
                            d1 = fb;
                        } else if (edge == 1) {
                            d0 = 1.0f - fa;
                            d1 = 1.0f - fb;
                        } else if (edge == 2) {
                            d0 = ga;
                            d1 = gb;
                        } else if (edge == 3) {
                            d0 = 1.0f - ga;
                            d1 = 1.0f - gb;
                        } else if (part == 0) {
                            d0 = fa - ga;
                            d1 = fb - gb;
                        } else {
                            d0 = ga - fa;
                            d1 = gb - fb;
                        }
                        if (d0 >= 0.0f) {
                            qx.push_back(px[k]);
                            qz.push_back(pz[k]);
                        }
                        if ((d0 >= 0.0f) != (d1 >= 0.0f)) {
                            float t = d0 / (d0 - d1);
                            qx.push_back(px[k] + t * (px[n] - px[k]));
                            qz.push_back(pz[k] + t * (pz[n] - pz[k]));
                        }
                    }
                    px = qx;
                    pz = qz;
                }
                if (px.size() < 3) {
                    continue;
                }
                size_t first = crater.verticesVec.size();
                std::vector<UV> uvs;
                for (size_t k = 0; k < px.size(); k++) {
                    AoVPoints p;
                    p.x = (int32_t)roundf(px[k]);
                    p.z = (int32_t)roundf(pz[k]);
                    p.y = (int32_t)roundf(this->getY((float)p.x, (float)p.z) + lift);
                    p.pad = 0;
                    crater.verticesVec.push_back(p);
                    float w1 = ((px[k] - corner_x[0]) * (corner_z[2] - corner_z[0]) - (corner_x[2] - corner_x[0]) * (pz[k] - corner_z[0])) / area2;
                    float w2 = ((corner_x[1] - corner_x[0]) * (pz[k] - corner_z[0]) - (px[k] - corner_x[0]) * (corner_z[1] - corner_z[0])) / area2;
                    float w0 = 1.0f - w1 - w2;
                    UV uv;
                    uv.u = (uint8_t)std::clamp((int)roundf(w0 * corner_u[0] + w1 * corner_u[1] + w2 * corner_u[2]), 0, 63);
                    uv.v = (uint8_t)std::clamp((int)roundf(w0 * corner_v[0] + w1 * corner_v[1] + w2 * corner_v[2]), 0, 63);
                    uvs.push_back(uv);
                }
                for (size_t k = 1; k + 1 < px.size() && triangles < 400; k++) {
                    AreaOverlayTriangles &tri = crater.trianles[triangles];
                    tri.flag0 = 0;
                    tri.verticesIdx[0] = (uint16_t)first;
                    tri.verticesIdx[1] = (uint16_t)(first + k);
                    tri.verticesIdx[2] = (uint16_t)(first + k + 1);
                    tri.type = 6;
                    tri.color = (uint16_t)texture;
                    tri.uv[0] = uvs[0];
                    tri.uv[1] = uvs[k];
                    tri.uv[2] = uvs[k + 1];
                    crater.drawList.push_back((uint16_t)triangles);
                    triangles++;
                }
            }
        }
    }
    if (triangles == 0) {
        return;
    }
    crater.nbTriangles = triangles;
    if (this->craters.capacity() < 20) {
        this->craters.reserve(20);
    }
    if (this->craters.size() < 20) {
        this->craters.push_back(std::move(crater));
        this->next_crater = this->craters.size() % 20;
    } else {
        this->craters[this->next_crater] = std::move(crater);
        this->next_crater = (this->next_crater + 1) % 20;
    }
    for (AreaOverlay &ov : this->craters) {
        ov.vertices = ov.verticesVec.data();
    }
    this->craters_version++;
    printf("CRATER: (%.0f, %.0f), rayon %.0f m, arme %d, type du sol %d, texture %d (image %d), %d triangles, %zu crateres\n", impact.x, impact.z, radius, weapon_id, type, texture, texture + 255, triangles, this->craters.size());
}

float RSArea::getY(float x, float z) {
    float height = 0.0f;
    if (this->ground && this->ground(x, z, height)) {
        return height;
    }

    int centerX = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    int centerY = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    int blocX = (int)(x + centerX) / BLOCK_WIDTH;
    int blocY = (int)(z + centerY) / BLOCK_WIDTH;

    return (this->getGroundLevel(blocY * BLOCK_PER_MAP_SIDE + blocX, x, z));
}

void RSArea::parseTERA(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["VERS"] = std::bind(&RSArea::parseTERA_VERS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INFO"] = std::bind(&RSArea::parseTERA_INFO, this, std::placeholders::_1, std::placeholders::_2);
    
    lexer.InitFromRAM(data, size, handlers);
}

void RSArea::parseTERA_VERS(uint8_t *data, size_t size) {}

void RSArea::parseTERA_INFO(uint8_t *data, size_t size) {}

void RSArea::parseTERA_BLOX(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["ELEV"] = std::bind(&RSArea::parseTERA_BLOX_ELEV, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ATRI"] = std::bind(&RSArea::parseTERA_BLOX_ATRI, this, std::placeholders::_1, std::placeholders::_2);
    handlers["OBJS"] = std::bind(&RSArea::parseTERA_BLOX_OBJS, this, std::placeholders::_1, std::placeholders::_2);
    
    lexer.InitFromRAM(data, size, handlers);
}

void RSArea::parseTERA_BLOX_ELEV(uint8_t *data, size_t size) {
    printf("Content of elevation chunk:\n");
    size_t numEleRecords = size / 46;
    ByteStream elevStream(data, size);
    for (size_t e = 0; e < numEleRecords; e++) {

        uint8_t unknownsElev[20];
        for (int i = 0; i < 20; i++)
            unknownsElev[i] = elevStream.ReadByte();

        char elevName[14];
        for (int i = 0; i < 13; i++)
            elevName[i] = elevStream.ReadByte();
        elevName[13] = 0;

        char elevOtherName[14];
        for (int i = 0; i < 13; i++)
            elevOtherName[i] = elevStream.ReadByte();
        elevOtherName[13] = 0;
    }

}

void RSArea::parseTERA_BLOX_ATRI(uint8_t *data, size_t size) {
    ByteStream triStream(data, size);

    char triFileName[13];
    for (int i = 0; i < 13; i++)
        triFileName[i] = triStream.ReadByte();
}

void RSArea::parseTERA_BLOX_OBJS(uint8_t *data, size_t size) {}

void RSArea::parseTERA_TXML(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSArea::parseTERA_TXML_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MAPS"] = std::bind(&RSArea::parseTERA_TXMS_MAPS, this, std::placeholders::_1, std::placeholders::_2);
    
    lexer.InitFromRAM(data, size, handlers);
}

void RSArea::parseTERA_TXML_INFO(uint8_t *data, size_t size) {}

void RSArea::parseTERA_TXMS_MAPS(uint8_t *data, size_t size) {
    ByteStream textureRefStrean(data, size);
    size_t numTexturesSets = size / 12;
    for (size_t i = 0; i < numTexturesSets; i++) {
        uint16_t fastID = textureRefStrean.ReadUShort();
        char setName[9];
        for (int n = 0; n < 8; n++) {
            setName[n] = textureRefStrean.ReadByte();
        }
        uint8_t unknown = textureRefStrean.ReadByte();
        uint8_t numImages = textureRefStrean.ReadByte();

        printf("Texture Set Ref [%3zu] 0x0x%X[%-8s] %02X (%2u files).\n", i, fastID, setName, unknown, numImages);
    }
}
void RSArea::generateClouds(int count, float altitude, float spread) {
    clouds.clear();

    int m_width = BLOCK_PER_MAP_SIDE * BLOCK_WIDTH;
    int halfWidth = m_width / 2;
    for (int i = 0; i < count; ++i) {
        Cloud c;
        c.position.x = randInt(m_width) - halfWidth;
        c.position.y = altitude + randInt(10000) - 10000;
        c.position.z = randInt(m_width) - halfWidth;
        c.alpha = randFloat(0.70f, 0.95f);

        float cloudRadius = randFloat(1200.0f, 7200.0f);

        int puffCount = 7 + randInt(5);
        for (int p = 0; p < puffCount; ++p) {
            CloudPuff puff;
            float angle = randFloat(0.0f, 6.284f);
            float dist  = randFloat(0.0f, 1.0f);
            dist = dist * dist;

            puff.ox = cosf(angle) * dist * cloudRadius;
            puff.oz = sinf(angle) * dist * cloudRadius;

            float centerFactor = 1.0f - dist;
            puff.oy = centerFactor * centerFactor * cloudRadius * 0.55f;

            float puffR = cloudRadius * (0.38f + centerFactor * 0.42f);
            puffR *= randFloat(0.75f, 1.25f);

            float stretch = randFloat(0.75f, 1.25f);
            puff.rx = puffR * stretch;
            puff.rz = puffR / stretch;
            puff.ry = puffR * randFloat(0.28f, 0.43f);

            c.puffs.push_back(puff);
        }
        clouds.push_back(c);
    }
}

MapVertex *RSArea::mapVertex(int x, int y) {
    const int map_side = BLOCK_PER_MAP_SIDE * BLOCK_SIDE_LVL0;
    if (x < 0 || y < 0 || x >= map_side || y >= map_side) {
        return nullptr;
    }
    AreaBlock *block = this->GetAreaBlockByCoo(BLOCK_LOD_MAX, x / BLOCK_SIDE_LVL0, y / BLOCK_SIDE_LVL0);
    if (block->sideSize != BLOCK_SIDE_LVL0) {
        return nullptr;
    }
    return block->GetVertice(x % BLOCK_SIDE_LVL0, y % BLOCK_SIDE_LVL0);
}

// un sommet du bord de la carte et le point du bord du monde qui lui fait face
struct SkirtBorderVertex {
    float ix, iy, iz;   // inner = sommet EXACT du terrain (aucun décalage)
    float ox, oy, oz;   // outer = point du bord du monde, à l'altitude 0
    float r, g, b;      // couleur EXACTE du sommet du terrain
};

static SkirtBorderVertex borderVertex(const MapVertex *vertex, float outer_x, float outer_z) {
    SkirtBorderVertex border;
    border.ix = vertex->v.x;
    border.iy = vertex->v.y;
    border.iz = vertex->v.z;
    border.ox = outer_x;
    border.oy = 0.0f;
    border.oz = outer_z;
    border.r = vertex->color[0];
    border.g = vertex->color[1];
    border.b = vertex->color[2];
    return border;
}

void RSArea::BuildSkirts() {
    skirts_.tris.clear();
    if (BLOCKS_PER_MAP == 0) return;

    const int lod = BLOCK_LOD_MAX;          // doit correspondre au LOD utilisé pour rendre les blocs de bord
    const int N   = BLOCK_PER_MAP_SIDE;
    const int s0  = blocks[lod][0].sideSize;

    // Bord du monde (doit rester cohérent avec renderWorldSkyAndGround)
    const float worldHalf = (BLOCK_WIDTH * BLOCK_PER_MAP_SIDE) * 2.0f;
    const float worldMinX = -worldHalf, worldMaxX = worldHalf;
    const float worldMinZ = -worldHalf, worldMaxZ = worldHalf;

    std::vector<SkirtBorderVertex> ring;
    ring.reserve(N * s0 * 4);

    // --- Parcours horaire du bord : chaque sommet UNE seule fois. ---
    // Les 4 coins sont insérés explicitement et donc exclus des boucles de bord.

    // TOP : blocs (row 0), x = 0..s-1  (hors coins TL et TR)
    for (int bx = 0; bx < N; ++bx) {
        AreaBlock* blk = &blocks[lod][bx];
        const int s = blk->sideSize;
        for (int x = 0; x < s; ++x) {
            if (bx == 0     && x == 0)     continue;   // coin TL (inséré en dernier)
            if (bx == N - 1 && x == s - 1) break;      // coin TR (inséré juste après)
            MapVertex *vertex = blk->GetVertice(x, 0);
            ring.push_back(borderVertex(vertex, vertex->v.x, worldMinZ));
        }
    }
    // Coin TR
    {
        AreaBlock* blk = &blocks[lod][N - 1];
        ring.push_back(borderVertex(blk->GetVertice(blk->sideSize - 1, 0), worldMaxX, worldMinZ));
    }
    // RIGHT : blocs (col N-1), y = 0..s-1  (hors coins TR et BR)
    for (int by = 0; by < N; ++by) {
        AreaBlock* blk = &blocks[lod][by * N + (N - 1)];
        const int s = blk->sideSize;
        for (int y = 0; y < s; ++y) {
            if (by == 0     && y == 0)     continue;   // = coin TR
            if (by == N - 1 && y == s - 1) break;      // coin BR (inséré juste après)
            MapVertex *vertex = blk->GetVertice(s - 1, y);
            ring.push_back(borderVertex(vertex, worldMaxX, vertex->v.z));
        }
    }
    // Coin BR
    {
        AreaBlock* blk = &blocks[lod][(N - 1) * N + (N - 1)];
        const int s = blk->sideSize;
        ring.push_back(borderVertex(blk->GetVertice(s - 1, s - 1), worldMaxX, worldMaxZ));
    }
    // BOTTOM : blocs (row N-1), x = s-1..0  (hors coins BR et BL)
    for (int bx = N - 1; bx >= 0; --bx) {
        AreaBlock* blk = &blocks[lod][(N - 1) * N + bx];
        const int s = blk->sideSize;
        for (int x = s - 1; x >= 0; --x) {
            if (bx == N - 1 && x == s - 1) continue;   // = coin BR
            if (bx == 0     && x == 0)     break;      // coin BL (inséré juste après)
            MapVertex *vertex = blk->GetVertice(x, s - 1);
            ring.push_back(borderVertex(vertex, vertex->v.x, worldMaxZ));
        }
    }
    // Coin BL
    {
        AreaBlock* blk = &blocks[lod][(N - 1) * N + 0];
        ring.push_back(borderVertex(blk->GetVertice(0, blk->sideSize - 1), worldMinX, worldMaxZ));
    }
    // LEFT : blocs (col 0), y = s-1..0  (hors coins BL et TL)
    for (int by = N - 1; by >= 0; --by) {
        AreaBlock* blk = &blocks[lod][by * N + 0];
        const int s = blk->sideSize;
        for (int y = s - 1; y >= 0; --y) {
            if (by == N - 1 && y == s - 1) continue;   // = coin BL
            if (by == 0     && y == 0)     break;      // coin TL (inséré juste après)
            MapVertex *vertex = blk->GetVertice(0, y);
            ring.push_back(borderVertex(vertex, worldMinX, vertex->v.z));
        }
    }
    // Coin TL (ferme l'anneau)
    {
        AreaBlock* blk = &blocks[lod][0];
        ring.push_back(borderVertex(blk->GetVertice(0, 0), worldMinX, worldMinZ));
    }

    const size_t M = ring.size();
    if (M < 4) return;
    float avgR = 0, avgG = 0, avgB = 0;
    for (const auto& v : ring) { 
        avgR += v.r;
        avgG += v.g;
        avgB += v.b;
    }
    avgR /= M;
    avgG /= M; 
    avgB /= M;

    const int W = 8; // demi-largeur du filtre, à ajuster
    std::vector<float> sr(M), sg(M), sb(M);
    for (size_t i = 0; i < M; ++i) {
        float sumR = 0;
        float sumG = 0;
        float sumB = 0;
        for (int k = -W; k <= W; ++k) {
            const SkirtBorderVertex& nb = ring[(i + k + M) % M];
            sumR += nb.r;
            sumG += nb.g;
            sumB += nb.b;
        }
        float n = (float)(2 * W + 1);
        sr[i] = sumR / n;
        sg[i] = sumG / n;
        sb[i] = sumB / n;
    }

    // --- Triangulation de la bande (quad strip fermé) ---
    // Inner = sommets EXACTS du terrain => arête interne confondue avec le bord => étanche.
    skirts_.tris.reserve(M * 2);
    for (size_t i = 0; i < M; ++i) {
        const SkirtBorderVertex& A = ring[i];
        const SkirtBorderVertex& B = ring[(i + 1) % M];
        const size_t j = (i + 1) % M;
        skirts_.tris.push_back({{
            {A.ix, A.iy, A.iz, sr[i], sg[i], sb[i]},
            {B.ix, B.iy, B.iz, sr[j], sg[j], sb[j]},
            {B.ox, B.oy, B.oz, avgR,  avgG,  avgB}
        }});
        skirts_.tris.push_back({{
            {A.ix, A.iy, A.iz, sr[i], sg[i], sb[i]},
            {B.ox, B.oy, B.oz, avgR,  avgG,  avgB},
            {A.ox, A.oy, A.oz, avgR,  avgG,  avgB}
        }});
    }
}


void RSArea::computeQuadColors(MapVertex *cur, MapVertex *right, MapVertex *bottomRight, MapVertex *bottom) {
    float colors[3][4];
    this->triangleColors(cur, bottomRight, bottom, cur->lowerColors);
    this->triangleColors(cur, right, bottomRight, cur->upperColors);
}

TerrainTextureGroup RSArea::textureGroup(uint16_t image) {
    if (image >= TERRAIN_TEXTURE_OTHERS_FIRST) {
        return TERRAIN_GROUP_OTHERS;
    }
    if (image >= TERRAIN_TEXTURE_RIVERS_FIRST) {
        return TERRAIN_GROUP_RIVERS;
    }
    if (image >= TERRAIN_TEXTURE_FIELDS_FIRST) {
        return TERRAIN_GROUP_FIELDS;
    }
    if (image >= TERRAIN_TEXTURE_CITIES_FIRST) {
        return TERRAIN_GROUP_CITIES;
    }
    if (image >= TERRAIN_TEXTURE_INTEREST_FIRST) {
        return TERRAIN_GROUP_INTEREST;
    }
    return TERRAIN_GROUP_TRANSITION;
}

const char *RSArea::textureGroupKey(TerrainTextureGroup group) {
    switch (group) {
    case TERRAIN_GROUP_TRANSITION:
        return "terrain_transition";
    case TERRAIN_GROUP_INTEREST:
        return "terrain_interest";
    case TERRAIN_GROUP_RIVERS:
        return "terrain_rivers";
    case TERRAIN_GROUP_FIELDS:
        return "terrain_fields";
    case TERRAIN_GROUP_CITIES:
        return "terrain_cities";
    default:
        return "terrain_others";
    }
}

bool RSArea::isTextureGroupShown(TerrainTextureGroup group) const {
    return this->texture_group_shown[group];
}

void RSArea::setTextureGroupShown(TerrainTextureGroup group, bool shown) {
    if (this->texture_group_shown[group] == shown) {
        return;
    }
    this->texture_group_shown[group] = shown;
    this->terrain_version++;
}

bool RSArea::areRunwaysDetailed() const {
    return this->runways_detailed || this->tileSet() != AreaTileSet::STRIKE_COMMANDER;
}

void RSArea::setRunwaysDetailed(bool detailed) {
    if (this->runways_detailed == detailed) {
        return;
    }
    this->runways_detailed = detailed;
    this->terrain_version++;
}

bool RSArea::isRunwayDetail(uint16_t texture) {
    return texture == RUNWAY_TEXTURE_NONE || (texture >= RUNWAY_TEXTURE_DETAIL_FIRST && texture <= RUNWAY_TEXTURE_DETAIL_LAST);
}

void RSArea::plainRunwayColor(uint8_t type, uint8_t light, float *color) {
    int tone = 0;
    if (type < this->palette.ranges.size()) {
        tone = this->terrainTone(type, light);
    }
    this->toneColor(tone, color);
}

bool RSArea::isTextureShown(uint16_t image) const {
    if (this->tileSet() != AreaTileSet::STRIKE_COMMANDER) {
        return true;
    }
    return this->texture_group_shown[textureGroup(image)];
}

bool RSArea::isTerrainFlat() const {
    return this->terrain_flat;
}

void RSArea::setTerrainFlat(bool flat) {
    std::vector<float> before;
    for (int i = 0; i < BLOCKS_PER_MAP; i++) {
        AreaBlock *block = &blocks[BLOCK_LOD_MAX][i];
        for (int v = 0; v < block->sideSize * block->sideSize; v++) {
            before.push_back(block->vertice[v].lowerColors[0][0]);
            before.push_back(block->vertice[v].lowerColors[1][0]);
        }
    }
    this->terrain_flat = flat;
    this->terrain_version++;
    this->ComputeTriangleColors();
    int changed = 0;
    size_t k = 0;
    for (int i = 0; i < BLOCKS_PER_MAP; i++) {
        AreaBlock *block = &blocks[BLOCK_LOD_MAX][i];
        for (int v = 0; v < block->sideSize * block->sideSize; v++) {
            if (before[k] != block->vertice[v].lowerColors[0][0] ||
                before[k + 1] != block->vertice[v].lowerColors[1][0]) {
                changed++;
            }
            k += 2;
        }
    }
    printf("RSArea %p: terrain_flat=%d, triangles recolorés (LOD max) = %d sur %zu\n", (void *)this, flat, changed,
           before.size() / 2);
}

void RSArea::ComputeTriangleColors() {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        for (int i = 0; i < BLOCKS_PER_MAP; i++) {
            AreaBlock *block = &blocks[lod][i];
            int s = block->sideSize;
            bool hasRight  = i % BLOCK_PER_MAP_SIDE != BLOCK_PER_MAP_SIDE - 1;
            bool hasBottom = i / BLOCK_PER_MAP_SIDE != BLOCK_PER_MAP_SIDE - 1;
            AreaBlock *rightBlk  = hasRight  ? &blocks[lod][i + 1] : nullptr;
            AreaBlock *bottomBlk = hasBottom ? &blocks[lod][i + BLOCK_PER_MAP_SIDE] : nullptr;
            AreaBlock *brBlk     = (hasRight && hasBottom) ? &blocks[lod][i + 1 + BLOCK_PER_MAP_SIDE] : nullptr;

            for (int y = 0; y < s - 1; y++)
                for (int x = 0; x < s - 1; x++)
                    computeQuadColors(block->GetVertice(x, y), block->GetVertice(x + 1, y),
                                      block->GetVertice(x + 1, y + 1), block->GetVertice(x, y + 1));
            if (rightBlk)
                for (int y = 0; y < s - 1; y++)
                    computeQuadColors(block->GetVertice(s - 1, y), rightBlk->GetVertice(0, y),
                                      rightBlk->GetVertice(0, y + 1), block->GetVertice(s - 1, y + 1));
            if (bottomBlk)
                for (int x = 0; x < s - 1; x++)
                    computeQuadColors(block->GetVertice(x, s - 1), block->GetVertice(x + 1, s - 1),
                                      bottomBlk->GetVertice(x + 1, 0), bottomBlk->GetVertice(x, 0));
            if (brBlk)
                computeQuadColors(block->GetVertice(s - 1, s - 1), rightBlk->GetVertice(0, s - 1),
                                  brBlk->GetVertice(0, 0), bottomBlk->GetVertice(s - 1, 0));
        }
    }
}
// Share of water vertices (land type 0) among the neighbours of every vertex, used to fade effects out towards
// the shore. Neighbours in other blocks are not looked at.
void RSArea::ComputeWaterShare() {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        for (int i = 0; i < BLOCKS_PER_MAP; i++) {
            AreaBlock *block = &blocks[lod][i];
            const int s = block->sideSize;
            for (int y = 0; y < s; y++) {
                for (int x = 0; x < s; x++) {
                    MapVertex *vertex = block->GetVertice(x, y);
                    if (vertex->type != 0) {
                        vertex->waterShare = 0.0f;
                        continue;
                    }
                    int total = 0;
                    int water = 0;
                    for (int dy = -1; dy <= 1; dy++) {
                        for (int dx = -1; dx <= 1; dx++) {
                            const int nx = x + dx;
                            const int ny = y + dy;
                            if ((dx == 0 && dy == 0) || nx < 0 || ny < 0 || nx >= s || ny >= s) {
                                continue;
                            }
                            total++;
                            water += block->GetVertice(nx, ny)->type == 0 ? 1 : 0;
                        }
                    }
                    vertex->waterShare = total > 0 ? (float)water / (float)total : 1.0f;
                }
            }
        }
    }
}
