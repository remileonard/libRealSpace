#pragma once
#include "../strike_commander/precomp.h"

// Terrain de Pacific Strike : même PAK que Strike Commander, sauf les régions de pistes
// (TRI_ParseOverlayGeometry_A7710 de PACIFIC.EXE, strike_commander_re/analysis/pacific/README.md § 7). La carte connaît
// aussi les porte-avions de la mission : sous un avion, le sol est le pont quand il y en a un.
class PSArea : public RSArea {
public:
    // Porte-avions de la mission (objets de classe CARR qui ont un chunk CARD), donnés par PSMission.
    std::vector<SCMissionActors *> carriers;
    float getY(float x, float z) override;
    AreaTileSet tileSet() const override {
        return AreaTileSet::PACIFIC_STRIKE;
    }
    int craterTexture(int type, int weapon_id) override;
    void craterCorners(int type, float corner_u[3], float corner_v[3]) override;
    bool carrierDeckAt(float x, float z, float &deck);
    SCMissionActors *carrierUnder(float x, float z, float &deck);
    SCMissionActors *carrierWireAt(const Vector3D &point, int team_id);
    static constexpr float WIRE_REACH = 20.0f;
    // Render_WaterOrSkyPlane_2CDA0 : water1 revient tous les 2048 m
    static constexpr float SEA_TILE_METERS = 2048.0f;
    static const int CRATER_TEXTURE = 17;
    static constexpr float SEA_TEXTURE_CEILING = 4000.0f;
    static const int SEA_COLOR = 166;
    static const int SKY_TEXTURE = 18;
    static constexpr float SKY_TILE_METERS = 32768.0f;
    static constexpr float SKY_ALTITUDE = 8500.0f;
    static constexpr float SKY_REACH = 320000.0f;
    bool water_texture{ true };
    bool sky_texture{ false };
    // l'image des triangles de mer (0xFF sans elle) et water1, son motif, pour un rendu qui répète une texture (R4nkine)
    uint16_t seaImage();
    RSImage *seaTile();
    RSImage *skyTile();

protected:
    void ParseTriFile(PakEntry *entry) override;
    void ParseBlocks(size_t lod, PakEntry *entry, size_t verticePerBlock) override;
    MapVertex *blockVertex(size_t lod, int block, int x, int y, int side);
    bool seaTriangle(MapVertex *tri0, MapVertex *tri1, MapVertex *tri2);
    void seaUV(MapVertex *tri0, MapVertex *tri1, MapVertex *tri2, float uv[3][2]);
    uint16_t waterImage();
    uint16_t water_image_id{ 0xFF };
};
