//
//  WOGArea.cpp
//  libRealSpace

#include "WOGArea.h"

static const uint16_t CLASS_TEXTURES[3] = {
    0,
    101,
    100
};

static const uint8_t CLASS_COLORS[3] = {
    183,
    110,
    74
};

void WOGArea::InitFromWOGFileName(const std::string &pakFilename) {
    AssetManager &assets = AssetManager::getInstance();
    TreEntry *entry = assets.GetEntryByName(pakFilename);
    if (entry == nullptr) {
        printf("WOGArea: terrain %s absent\n", pakFilename.c_str());
        return;
    }
    TreEntry *paletteEntry = assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (paletteEntry != nullptr) {
        this->wog_palette.initFromFileRam(paletteEntry->data, paletteEntry->size);
    }
    this->InitFromRam(pakFilename.c_str(), entry->data, entry->size);
}

bool WOGArea::gridCell(int row, int column, uint8_t &ground, uint8_t &texture) {
    if (row < 0 || column < 0 || row >= GRID_SIDE || column >= GRID_SIDE) {
        return false;
    }
    size_t offset = ((size_t)row * GRID_SIDE + (size_t)column) * 2;
    if (offset + 1 >= this->grid.size()) {
        return false;
    }
    ground = this->grid[offset];
    texture = this->grid[offset + 1];
    return true;
}

uint8_t WOGArea::territoryAt(const Vector3D &position) {
    int row = (int)floorf(position.z / GRID_STEP) + GRID_SIDE / 2;
    int column = (int)floorf(position.x / GRID_STEP) + GRID_SIDE / 2;
    uint8_t ground = 0;
    uint8_t texture = 0;
    if (!this->gridCell(row, column, ground, texture)) {
        return TERRITORY_NONE;
    }
    return ground >> 6;
}

uint16_t WOGArea::cellTexture(uint8_t ground, uint8_t texture) {
    if (texture != NO_TEXTURE) {
        return texture;
    }
    uint8_t groundClass = ground & 0x0F;
    if (groundClass < 3) {
        return CLASS_TEXTURES[groundClass];
    }
    return 0xFF;
}

void WOGArea::classColor(uint8_t groundClass, float *color) {
    uint8_t index = groundClass < 3 ? CLASS_COLORS[groundClass] : CLASS_COLORS[0];
    Texel *texel = this->wog_palette.GetColorPalette()->GetRGBColor(index);
    color[0] = texel->r / 255.0f;
    color[1] = texel->g / 255.0f;
    color[2] = texel->b / 255.0f;
    color[3] = 1.0f;
}

void WOGArea::textureUV(uint16_t imageID, MapVertex *vertex) {
    float low_u = 0.0f;
    float low_v = 0.0f;
    float high_u = 1.0f;
    float high_v = 1.0f;
    RSImage *image = imageID != 0xFF ? this->GetImageByID(imageID) : nullptr;
    if (image != nullptr && image->width > 3 && image->height > 3) {
        low_u = 1.0f / (float)image->width;
        low_v = 1.0f / (float)image->height;
        high_u = (float)(image->width - 2) / (float)image->width;
        high_v = (float)(image->height - 2) / (float)image->height;
    }
    vertex->lowerUV[0][0] = low_u;
    vertex->lowerUV[0][1] = low_v;
    vertex->lowerUV[1][0] = high_u;
    vertex->lowerUV[1][1] = high_v;
    vertex->lowerUV[2][0] = low_u;
    vertex->lowerUV[2][1] = high_v;
    vertex->upperUV[0][0] = low_u;
    vertex->upperUV[0][1] = low_v;
    vertex->upperUV[1][0] = high_u;
    vertex->upperUV[1][1] = low_v;
    vertex->upperUV[2][0] = high_u;
    vertex->upperUV[2][1] = high_v;
}

void WOGArea::ParseBlocks(size_t lod, PakEntry *entry, size_t blockDim) {
    if (lod == BLOCK_LOD_MAX) {
        this->grid.assign(entry->data, entry->data + entry->size);
        if (entry->size != (size_t)GRID_SIDE * GRID_SIDE * 2) {
            printf("WOGArea: grille de %zu octets, %d attendus\n", entry->size, GRID_SIDE * GRID_SIDE * 2);
        }
    }
    int cellsPerBlock = GRID_SIDE / BLOCK_PER_MAP_SIDE;
    int stride = cellsPerBlock / (int)blockDim;
    for (int i = 0; i < BLOCKS_PER_MAP; i++) {
        AreaBlock *block = this->GetAreaBlockByID((int)lod, i);
        block->sideSize = (int)blockDim;
        int blockX = i % BLOCK_PER_MAP_SIDE;
        int blockY = i / BLOCK_PER_MAP_SIDE;
        for (int y = 0; y < (int)blockDim; y++) {
            for (int x = 0; x < (int)blockDim; x++) {
                MapVertex *vertex = block->GetVertice(x, y);
                int row = blockY * cellsPerBlock + y * stride;
                int column = blockX * cellsPerBlock + x * stride;
                uint8_t ground = 0;
                uint8_t texture = NO_TEXTURE;
                this->gridCell(row, column, ground, texture);
                vertex->height = 0;
                vertex->flag = 255;
                vertex->type = ground & 0x0F;
                vertex->v.x = (column - GRID_SIDE / 2) * GRID_STEP;
                vertex->v.y = 0.0f;
                vertex->v.z = (row - GRID_SIDE / 2) * GRID_STEP;
                uint16_t image = 0xFF;
                if (lod == BLOCK_LOD_MAX) {
                    image = this->cellTexture(ground, texture);
                }
                vertex->lowerImageID = image;
                vertex->upperImageID = image;
                this->textureUV(image, vertex);
                this->classColor(vertex->type, vertex->color);
            }
        }
    }
}

MapVertex *WOGArea::gridVertex(int lod, int row, int column) {
    AreaBlock *first = this->GetAreaBlockByID(lod, 0);
    int side = first->sideSize;
    int rows = side * BLOCK_PER_MAP_SIDE;
    if (row >= rows) {
        row = rows - 1;
    }
    if (column >= rows) {
        column = rows - 1;
    }
    AreaBlock *block = this->GetAreaBlockByID(lod, (row / side) * BLOCK_PER_MAP_SIDE + column / side);
    return block->GetVertice(column % side, row % side);
}

void WOGArea::ComputeTriangleColors() {
    for (int lod = 0; lod < NUM_LODS; lod++) {
        int rows = this->GetAreaBlockByID(lod, 0)->sideSize * BLOCK_PER_MAP_SIDE;
        for (int row = 0; row < rows; row++) {
            for (int column = 0; column < rows; column++) {
                MapVertex *current = this->gridVertex(lod, row, column);
                MapVertex *right = this->gridVertex(lod, row, column + 1);
                MapVertex *bottomRight = this->gridVertex(lod, row + 1, column + 1);
                MapVertex *bottom = this->gridVertex(lod, row + 1, column);
                for (int k = 0; k < 4; k++) {
                    current->lowerColors[0][k] = current->color[k];
                    current->lowerColors[1][k] = bottomRight->color[k];
                    current->lowerColors[2][k] = bottom->color[k];
                    current->upperColors[0][k] = current->color[k];
                    current->upperColors[1][k] = right->color[k];
                    current->upperColors[2][k] = bottomRight->color[k];
                }
            }
        }
    }
}
