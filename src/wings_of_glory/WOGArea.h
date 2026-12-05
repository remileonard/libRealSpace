//
//  WOGArea.h
//  libRealSpace
//
//  Terrain de Wings of Glory (strike_commander_re/analysis/wings/README.md § 7.6 et 7.7, IMPL_WOG_VOL.md).
//
#pragma once
#include "../strike_commander/precomp.h"

// TERRAIN\MAP.PAK : PAK de 7 entrées, comme un terrain de Strike Commander, mais l'entrée 1 est une grille unique de
// 360 × 360 sommets de 2 octets, sans altitude, espacés de 1 000 m, et les entrées 2 et 3 sont vides. Le chargement
// est celui de RSArea (InitFromRam) ; les blocs et les couleurs sont lus autrement. L'entrée 4, non décodée, est lue
// par RSArea comme un PAK de fichiers .TRI : son premier mot est nul, PakArchive n'y trouve aucune entrée.
class WOGArea : public RSArea {
public:
    // sommets par côté de la grille (Terrain_LoadElevationGrid_88DF0 de GLORY.EXE : mov eax, 168h)
    static const int GRID_SIDE = 360;
    // case de la grille, en mètres (mov dword ptr [ebx+0Ch], 3E8h)
    static constexpr float GRID_STEP = 1000.0f;
    // texture qui remplace l'absence de texture (octet 1 = 255), par classe de sol
    static const uint16_t NO_TEXTURE = 255;

    // le terrain nommé par le chunk TERA du monde : ..\..\DATA\TERRAIN\<nom>.PAK
    void InitFromWOGFileName(const std::string &pakFilename);
    // octet 0 et octet 1 du sommet (ligne, colonne) de la grille ; ligne 0 au nord ; hors de la grille : faux
    bool gridCell(int row, int column, uint8_t &ground, uint8_t &texture);

protected:
    void ParseBlocks(size_t lod, PakEntry *entry, size_t verticePerBlock) override;
    void ComputeTriangleColors() override;

private:
    // texture d'une case (octet 1, ou celle de la classe)
    uint16_t cellTexture(uint8_t ground, uint8_t texture);
    // couleur lointaine d'une classe : couleur de base de la palette
    void classColor(uint8_t groundClass, float *color);
    // sommet (ligne, colonne) de la grille d'un niveau de détail, bornée au bord
    MapVertex *gridVertex(int lod, int row, int column);
    // u, v des deux triangles de la case du sommet : la texture entière, coins (1, 1) à (l − 2, h − 2)
    void textureUV(uint16_t imageID, MapVertex *vertex);

    std::vector<uint8_t> grid;
    RSPalette wog_palette;
};
