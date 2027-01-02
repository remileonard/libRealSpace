//
//  WOGArea.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGArea : public RSArea {
public:
    static const int GRID_SIDE = 360;
    static constexpr float GRID_STEP = 1000.0f;
    static const uint16_t NO_TEXTURE = 255;

    void InitFromWOGFileName(const std::string &pakFilename);
    AreaTileSet tileSet() const override {
        return AreaTileSet::WINGS_OF_GLORY;
    }
    // camp d'une case du terrain (2 bits hauts de son premier octet, MapGrid::surfaceAt)
    enum TerritorySide : uint8_t {
        TERRITORY_NONE = 0,
        TERRITORY_ENEMY = 1,
        TERRITORY_FRIEND = 2
    };
    uint8_t territoryAt(const Vector3D &position);
    bool gridCell(int row, int column, uint8_t &ground, uint8_t &texture);

protected:
    void ParseBlocks(size_t lod, PakEntry *entry, size_t verticePerBlock) override;
    void ComputeTriangleColors() override;

private:
    uint16_t cellTexture(uint8_t ground, uint8_t texture);
    void classColor(uint8_t groundClass, float *color);
    MapVertex *gridVertex(int lod, int row, int column);
    void textureUV(uint16_t imageID, MapVertex *vertex);

    std::vector<uint8_t> grid;
    RSPalette wog_palette;
};
