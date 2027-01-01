//
//  RSMap.h
//  libRealSpace
//
//  Created by Fabien Sanglard on 12/30/2013.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//

#pragma once
#include "precomp.h"
#include "block_def.h"
#include "AreaTileSet.h"
#include "../commons/IFFSaxLexer.h"
#include <functional>

typedef struct MapObject{
    
    char name[9];
    char destroyedName[9];
    
    Vector3D position{0,0,0};
    
    RSEntity* entity{nullptr};
    float orientation[3][3];
    std::vector<uint8_t> unknowns;
    
} MapObject;

enum TerrainTextureId {
    TERRAIN_TEXTURE_TRANSITION_FIRST = 0,
    TERRAIN_TEXTURE_INTEREST_FIRST = 216,
    TERRAIN_TEXTURE_CITIES_FIRST = 223,
    TERRAIN_TEXTURE_FIELDS_FIRST = 232,
    TERRAIN_TEXTURE_RIVERS_FIRST = 236,
    TERRAIN_TEXTURE_OTHERS_FIRST = 248,
    TERRAIN_TEXTURE_NONE = 255
};

enum RunwayTextureId {
    RUNWAY_TEXTURE_DETAIL_FIRST = 14,
    RUNWAY_TEXTURE_DETAIL_LAST = 17,
    RUNWAY_TEXTURE_NONE = 255
};

enum TerrainTextureGroup {
    TERRAIN_GROUP_TRANSITION,
    TERRAIN_GROUP_INTEREST,
    TERRAIN_GROUP_RIVERS,
    TERRAIN_GROUP_FIELDS,
    TERRAIN_GROUP_CITIES,
    TERRAIN_GROUP_OTHERS,
    TERRAIN_GROUP_TOTAL
};

struct CloudPuff {
    float ox, oy, oz;   // offset relatif au centre du nuage
    float rx, ry, rz;   // demi-axes de l'ellipsoïde
};

struct Cloud {
    Vector3D position;           // centre monde (altitude fixe)
    std::vector<CloudPuff> puffs;
    float alpha;
};


typedef struct AreaBlock{
    
    size_t width;
    size_t height;
    
    int sideSize;
    
    //To be delete later when we can parse it properly
    MapVertex vertice[400];
    
    inline MapVertex* GetVertice(int x, int y){
        return &vertice[x + y * this->sideSize];
    }
    
} AreaBlock;
struct AoVPoints {
    float x;
    float z;
    float y;
    uint8_t pad;
};

struct AreaOverlayTriangles {
    uint8_t  flag0;            // +0x00  (toujours 0 dans les données SC)
    uint16_t verticesIdx[3];   // +0x01 / +0x03 / +0x05
    uint8_t  type;             // +0x07  (hypothèse : 6 = texturé)
    uint16_t color;            // +0x08  (index couleur / texture)
    UV       uv[3];            // +0x0A  (3 × {u8 u; u8 v;})
};
struct AreaOverlay {
    AoVPoints* vertices;
    std::vector<AoVPoints> verticesVec;
    AreaOverlayTriangles trianles[400];
    int lx, ly, hx, hy;
    int nbTriangles;
    uint16_t              param2 = 0, param3 = 0;
    std::vector<uint16_t> param3Table;   // section 3, brute
    std::vector<uint16_t> grid;          // section 4, brute
    std::vector<uint16_t> drawList;      // polygones à dessiner (résolu depuis la grille)
};
#define BLOCK_LOD_MAX 0
#define BLOCK_LOD_MED 1
#define BLOCK_LOD_MIN 2

#define NUM_LODS 3



class RSMapTextureSet;
class RSImage;
class PakArchive;
struct SkirtVertex {
    float x, y, z;
    float r, g, b;
};
struct SkirtTriangle {
    SkirtVertex v[3];
};
struct PrecomputedSkirts {
    std::vector<SkirtTriangle> tris;
};
class RSArea{
public:
    
    RSArea();
    virtual ~RSArea();
    virtual AreaTileSet tileSet() const {
        return AreaTileSet::STRIKE_COMMANDER;
    }
    
    void InitFromPAKFileName(const char* pakFilename);
    void InitFromZipFileName(std::string zipFilename);
    void InitFromRam(const char *pakFilename, uint8_t *data, size_t size);
    inline AreaBlock* GetAreaBlockByID(int lod,int blockID){
        if (blockID < 0 || blockID >= BLOCKS_PER_MAP || lod < 0 || lod >= NUM_LODS) {
            return nullptr;
        }
        return &this->blocks[lod][blockID];
    }
    
    inline AreaBlock* GetAreaBlockByCoo(int lod, int x, int y){
        return &this->blocks[lod][x + y * BLOCK_PER_MAP_SIDE];
    }
    
    // le côté d'un bloc du LVL0, en sommets
    static constexpr int BLOCK_SIDE_LVL0 = 20;
    // un sommet de la grille LVL0 de toute la carte, nul en dehors
    MapVertex *mapVertex(int x, int y);
    RSImage* GetImageByID(size_t ID);
    // sommet le plus haut d'un triangle : son type donne la gamme de couleurs du triangle
    static const MapVertex *highestVertex(const MapVertex *tri0, const MapVertex *tri1, const MapVertex *tri2);
   
    //Per block objects list
    std::vector<MapObject> objects;
    std::vector<AreaOverlay> objectOverlay;
    // Cratères posés en vol (Terrain_AddCraterDecal_98CF0) : un triangle texturé chacun, 20 au plus, le plus ancien remplacé.
    // craters_version change à chaque cratère : un rendu qui a construit sa géométrie la refait.
    std::vector<AreaOverlay> craters;
    size_t next_crater{0};
    int craters_version{0};
    // [Game] craters, lu par SCMission au chargement (option de détail byte_7234B de l'original)
    bool craters_enabled{true};
    // weapon_id : identifiant de l'arme (1 à 12), 6 (MK-82) pour le crash d'un avion ; radius en mètres.
    void addCrater(Vector3D impact, float radius, int weapon_id);
    virtual int craterTexture(int type, int weapon_id);
    virtual void craterCorners(int type, float corner_u[3], float corner_v[3]);
    // Type du sol (octet 4 du sommet de terrain) au sommet le plus proche ; -1 hors de la carte.
    int vertexTypeAt(float x, float z);
    std::vector<Cloud> clouds;
    float elevation[BLOCKS_PER_MAP];
	TreArchive *tre;
    float getGroundLevel(int BLOC, float x, float y);
    // Altitude du sol sous un point ; un autre jeu y ajoute ses surfaces (PSArea : pont d'un porte-avions).
    virtual float getY(float x, float z);
    // Quand il est posé et qu'il répond, remplace l'altitude des blocs dans getY (R4nkine : les triangles LVL0 qu'il dessine).
    std::function<bool(float x, float z, float &height)> ground;
    void BuildSkirts();                  // pré-calcul des jupes (une fois après ParseHeightMap)
    void generateClouds(int count, float altitude, float spread);
    const PrecomputedSkirts& GetSkirts() const { return skirts_; }
    bool isTerrainFlat() const;
    void setTerrainFlat(bool flat);
    static TerrainTextureGroup textureGroup(uint16_t image);
    static const char *textureGroupKey(TerrainTextureGroup group);
    bool isTextureGroupShown(TerrainTextureGroup group) const;
    void setTextureGroupShown(TerrainTextureGroup group, bool shown);
    bool isTextureShown(uint16_t image) const;
    bool areRunwaysDetailed() const;
    void setRunwaysDetailed(bool detailed);
    static bool isRunwayDetail(uint16_t texture);
    void plainRunwayColor(uint8_t type, uint8_t light, float *color);
    uint32_t terrainVersion() const { return this->terrain_version; }

protected:
    // Lecture d'une région de pistes ; Pacific Strike a son propre format (PSArea).
    virtual void ParseTriFile(PakEntry* entry);
    // Lecture des sommets d'un niveau de détail ; Pacific Strike y pose l'image de la mer (PSArea).
    virtual void ParseBlocks(size_t lod, PakEntry *entry, size_t verticePerBlock);
    void cellUV(uint16_t imageID, int triangle, float uv[3][2]);
    std::vector<RSMapTextureSet*> textures;

private:
    AssetManager &assetsManager = AssetManager::getInstance();
    SCRenderer &Renderer = SCRenderer::getInstance();
    void ParseObjects(void );
    
    void ParseTrigo(void );
    
    //Temporary name: I don't know yet what is in there.
    void ParseHeightMap(void);
    
    void ParseElevations(void);
    
    RSMapTextureSet overlay_textures;
    PakArchive* archive{nullptr};
    uint8_t *archive_data{nullptr};
    
    // An area is made of 18*18 (324) blocks each block has 3 levels of details
    // Level 0 blocks are 20*20;
    // Level 1 blocks are 10*10;
    // Level 0 blocks are  5* 5;
    AreaBlock blocks[NUM_LODS][BLOCKS_PER_MAP];
    
    void parseTERA(uint8_t *data, size_t size);
    void parseTERA_VERS(uint8_t *data, size_t size);
    void parseTERA_INFO(uint8_t *data, size_t size);
    void parseTERA_BLOX(uint8_t *data, size_t size);
    void parseTERA_BLOX_ELEV(uint8_t *data, size_t size);
    void parseTERA_BLOX_ATRI(uint8_t *data, size_t size);
    void parseTERA_BLOX_OBJS(uint8_t *data, size_t size);
    void parseTERA_TXML(uint8_t *data, size_t size);
    void parseTERA_TXML_INFO(uint8_t *data, size_t size);
    void parseTERA_TXMS_MAPS(uint8_t *data, size_t size);
    void terrainColor(uint8_t base, uint8_t light, float *color);
    int terrainTone(uint8_t base, uint8_t light);
    void triangleColors(MapVertex *tri0, MapVertex *tri1, MapVertex *tri2, float colors[3][4]);
    void toneColor(int tone, float *color);
    void computeQuadColors(MapVertex *cur, MapVertex *right, MapVertex *bottomRight, MapVertex *bottom);
    // virtuelle : WOGArea (Wings of Glory) prend ses couleurs ailleurs que dans les gammes RANG
    virtual void ComputeTriangleColors();
    void ComputeWaterShare();
    char name[16];
    PrecomputedSkirts skirts_;
    float terrain_shadow_lift{0.08f};
    float terrain_shadow_range{0.35f};
    bool terrain_flat{false};
    uint32_t terrain_version{0};
    bool runways_detailed{true};
    bool texture_group_shown[TERRAIN_GROUP_TOTAL]{
        true,
        true,
        true,
        true,
        true,
        true,
    };
    RSPalette palette;
};
