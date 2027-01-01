//
//  R4World.cpp
//  libRealSpace
//
//  The terrain, forests, buildings and object places of a world.
//
#include "R4Data.h"
#include "R4World.h"

#include "../realspace/RSArea.h"
#include "../realspace/RSEntity.h"
#include "../realspace/RSImage.h"
#include "../realspace/RSMission.h"
#include "../engine/Texture.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace r4bridge {

namespace {

uint32_t texelColor(const VGAPalette &palette, uint8_t index) {
    const Texel &t = palette.colors[index];
    return (uint32_t)t.r | (uint32_t)t.g << 8 | (uint32_t)t.b << 16 | (uint32_t)t.a << 24;
}

// the palette indices of an image in red and its alpha, upscaled as textureQuality() then brought back to the indices it uses
r4::assets::Image makeIndexTexture(const RSImage &src, const VGAPalette &palette) {
    r4::assets::Image img;
    img.name = std::string(src.name);
    img.width = (int)src.width;
    img.height = (int)src.height;
    img.clampS = true;
    img.clampT = true;
    img.mipmaps = false;
    std::vector<uint8_t> indices((size_t)img.width * img.height);
    for (int y = 0; y < img.height; y++) {
        for (int x = 0; x < img.width; x++) {
            indices[(size_t)(img.height - 1 - y) * img.width + x] = src.data[(size_t)y * img.width + x];
        }
    }
    const r4::assets::Upscale upscale = textureQuality().upscale;
    if (upscale != r4::assets::Upscale::NONE) {
        r4::assets::Image rgba = img;
        rgba.channels = 4;
        rgba.pixels.resize(indices.size() * 4);
        std::map<uint32_t, uint8_t> exact;
        for (size_t i = 0; i < indices.size(); i++) {
            uint32_t c = texelColor(palette, indices[i]);
            std::memcpy(&rgba.pixels[i * 4], &c, 4);
            exact.emplace(c, indices[i]);
        }
        std::vector<uint8_t> used;
        for (const auto &[color, index] : exact) {
            used.push_back(index);
        }
        rgba = r4::assets::upscale(rgba, upscale);
        img.width = rgba.width;
        img.height = rgba.height;
        indices.resize((size_t)img.width * img.height);
        // the colors that the upscale mixed, each looked for once
        std::unordered_map<uint32_t, uint8_t> nearest;
        for (size_t i = 0; i < indices.size(); i++) {
            uint32_t c = 0;
            std::memcpy(&c, &rgba.pixels[i * 4], 4);
            auto it = exact.find(c);
            if (it != exact.end()) {
                indices[i] = it->second;
                continue;
            }
            auto known = nearest.find(c);
            if (known == nearest.end()) {
                known = nearest.emplace(c, palette.nearestColor(used, c)).first;
            }
            indices[i] = known->second;
        }
    }
    img.channels = 2;
    img.pixels.resize(indices.size() * 2);
    for (size_t i = 0; i < indices.size(); i++) {
        img.pixels[i * 2] = indices[i];
        img.pixels[i * 2 + 1] = palette.colors[indices[i]].a;
    }
    return img;
}

// makeIndexTexture once in the game for an upscale: the same textures come back with each map and each mission
r4::assets::Image indexTexture(const RSImage &src, const VGAPalette &palette) {
    const r4::assets::Upscale upscale = textureQuality().upscale;
    if (upscale == r4::assets::Upscale::NONE) {
        return makeIndexTexture(src, palette);
    }
    const uint64_t paletteKey = imageKey(palette.colors, sizeof palette.colors, 0);
    const uint64_t salt = paletteKey ^ (uint64_t)src.width << 40 ^ (uint64_t)src.height << 20 ^ (uint64_t)upscale ^ 0x1du << 4;
    r4::assets::Image img = cachedImage(imageKey(src.data, src.width * src.height, salt), std::bind(makeIndexTexture, std::cref(src), std::cref(palette)));
    img.name = std::string(src.name);
    return img;
}

// the land outside the map: a collar of one block around it, joined to the border of each level, then two rings of tiles to the edge of the world
constexpr float kMapHalf = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE / 2.0f;
constexpr float kCollarEdge = kMapHalf + BLOCK_WIDTH;
constexpr float kInnerRingEdge = kMapHalf * 2.0f;
constexpr float kWorldEdge = kMapHalf * 4.0f;
constexpr float kFade = kMapHalf * 5.0f / 6.0f;

constexpr int kMapSide = BLOCK_PER_MAP_SIDE * BLOCK_SIDE_LVL0;
constexpr float kCell = BLOCK_WIDTH / (float)BLOCK_SIDE_LVL0;

// a vertex of the LVL0 grid of the map, null out of it
const MapVertex *mapVertex(RSArea *area, int x, int y) {
    if (x < 0 || y < 0 || x >= kMapSide || y >= kMapSide) {
        return nullptr;
    }
    AreaBlock *b = area->GetAreaBlockByCoo(0, x / BLOCK_SIDE_LVL0, y / BLOCK_SIDE_LVL0);
    if (!b || b->sideSize != BLOCK_SIDE_LVL0) {
        return nullptr;
    }
    return b->GetVertice(x % BLOCK_SIDE_LVL0, y % BLOCK_SIDE_LVL0);
}

// the LVL0 border of the map, its heights and colors smoothed along it as RSArea::BuildSkirts does
struct Border {
    std::vector<r4::Vec2> position;
    std::vector<float> height;
    std::vector<r4::Vec3> color;
    std::vector<uint8_t> type;
    r4::Vec3 meanColor{0.0f, 0.0f, 0.0f};
    uint8_t mainType = 0;
    r4::Vec2 min{0.0f, 0.0f};
    r4::Vec2 max{0.0f, 0.0f};
};

struct Outside {
    float height = 0.0f;
    r4::Vec3 color{0.0f, 0.0f, 0.0f};
    uint8_t type = 0;
};

Border mapBorder(RSArea *area) {
    Border border;
    std::vector<const MapVertex *> ring;
    for (int gx = 0; gx < kMapSide; gx++) {
        ring.push_back(mapVertex(area, gx, 0));
    }
    for (int gz = 1; gz < kMapSide; gz++) {
        ring.push_back(mapVertex(area, kMapSide - 1, gz));
    }
    for (int gx = kMapSide - 2; gx >= 0; gx--) {
        ring.push_back(mapVertex(area, gx, kMapSide - 1));
    }
    for (int gz = kMapSide - 2; gz > 0; gz--) {
        ring.push_back(mapVertex(area, 0, gz));
    }
    for (const MapVertex *v : ring) {
        if (!v) {
            return Border{};
        }
    }
    const size_t m = ring.size();
    const int halfWidth = 8;
    std::map<uint8_t, int> typeCount;
    for (size_t i = 0; i < m; i++) {
        float height = 0.0f;
        r4::Vec3 color{0.0f, 0.0f, 0.0f};
        for (int k = -halfWidth; k <= halfWidth; k++) {
            const MapVertex *v = ring[(i + m + k) % m];
            height += v->v.y;
            color += r4::Vec3{v->color[0], v->color[1], v->color[2]};
        }
        border.position.push_back({ring[i]->v.x, ring[i]->v.z});
        border.height.push_back(height / (2 * halfWidth + 1));
        border.color.push_back(color / (float)(2 * halfWidth + 1));
        border.type.push_back(ring[i]->type);
        border.meanColor += border.color.back();
        typeCount[ring[i]->type]++;
    }
    border.meanColor /= (float)m;
    int best = -1;
    for (const auto &[type, count] : typeCount) {
        if (count > best) {
            best = count;
            border.mainType = type;
        }
    }
    border.min = {ring[0]->v.x, ring[0]->v.z};
    border.max = {mapVertex(area, kMapSide - 1, kMapSide - 1)->v.x, mapVertex(area, kMapSide - 1, kMapSide - 1)->v.z};
    return border;
}

// the border carried outwards, fading to its mean color at height 0 over kFade
Outside outside(const Border &border, float x, float z) {
    Outside out;
    if (border.position.empty()) {
        return out;
    }
    r4::Vec2 p{std::clamp(x, border.min.x, border.max.x), std::clamp(z, border.min.y, border.max.y)};
    size_t nearest = 0;
    float best = -1.0f;
    for (size_t i = 0; i < border.position.size(); i++) {
        r4::Vec2 d = border.position[i] - p;
        float d2 = d.x * d.x + d.y * d.y;
        if (best < 0 || d2 < best) {
            best = d2;
            nearest = i;
        }
    }
    float distance = std::max(std::max(border.min.x - x, x - border.max.x), std::max(border.min.y - z, z - border.max.y));
    float t = std::clamp(distance / kFade, 0.0f, 1.0f);
    t = t * t * (3 - 2 * t);
    out.height = border.height[nearest] * (1 - t);
    out.color = border.color[nearest] + (border.meanColor - border.color[nearest]) * t;
    out.type = t < 0.5f ? border.type[nearest] : border.mainType;
    return out;
}

} // namespace

std::set<int> terrainImages(RSArea *area, int skip) {
    std::set<int> images;
    if (!area) {
        return images;
    }
    for (int level = 0; level < NUM_LODS; level++) {
        for (int i = 0; i < BLOCKS_PER_MAP; i++) {
            AreaBlock *b = area->GetAreaBlockByID(level, i);
            if (!b) {
                continue;
            }
            for (int v = 0; v < b->sideSize * b->sideSize; v++) {
                for (int id : {(int)b->vertice[v].lowerImageID, (int)b->vertice[v].upperImageID}) {
                    if (id != TEXTURE_NONE && id != skip) {
                        images.insert(id);
                    }
                }
            }
        }
    }
    return images;
}

namespace {

// a tileable value noise lattice
float latticeNoise(int x, int y, int period, int seed) {
    x = ((x % period) + period) % period;
    y = ((y % period) + period) % period;
    return latticeHash(x, y, seed);
}

// a grey noise of 256 x 256 that repeats, with a mean of 0.5 for a multiplied material: octaves of value noise, ridged for the waves;
// strength 100 is about +-50 % of brightness at one deviation
r4::assets::Image noiseImage(const std::string &name, int strength, bool ridged) {
    const int n = 256;
    const int detailOctaves[4] = {8, 16, 32, 64};
    const float detailWeights[4] = {0.35f, 0.30f, 0.20f, 0.15f};
    const int waveOctaves[3] = {6, 12, 24};
    const float waveWeights[3] = {0.5f, 0.3f, 0.2f};
    const int count = ridged ? 3 : 4;
    const int *octaves = ridged ? waveOctaves : detailOctaves;
    const float *weights = ridged ? waveWeights : detailWeights;
    const float amplitude = 0.5f * (float)strength / 100.0f;
    r4::assets::Image img;
    img.name = name;
    img.width = n;
    img.height = n;
    img.channels = 4;
    img.mipmaps = true;
    img.pixels.resize((size_t)n * n * 4);
    for (int y = 0; y < n; y++) {
        for (int x = 0; x < n; x++) {
            float sum = 0.0f;
            for (int o = 0; o < count; o++) {
                const int period = octaves[o];
                const float fx = (float)x / n * period;
                const float fy = (float)y / n * period;
                const int ix = (int)fx;
                const int iy = (int)fy;
                float tx = fx - ix;
                float ty = fy - iy;
                tx = tx * tx * (3.0f - 2.0f * tx);
                ty = ty * ty * (3.0f - 2.0f * ty);
                const int seed = ridged ? 10 + o : o;
                const float a = latticeNoise(ix, iy, period, seed);
                const float b = latticeNoise(ix + 1, iy, period, seed);
                const float c = latticeNoise(ix, iy + 1, period, seed);
                const float d = latticeNoise(ix + 1, iy + 1, period, seed);
                const float v = (a + (b - a) * tx) * (1.0f - ty) + (c + (d - c) * tx) * ty;
                sum += weights[o] * (ridged ? 1.0f - std::abs(2.0f * v - 1.0f) : v);
            }
            // the sum has a deviation of about 0.12
            const float value = std::clamp(0.5f * (1.0f + amplitude * (sum - 0.5f) / 0.12f), 0.0f, 1.0f);
            uint8_t *p = &img.pixels[((size_t)y * n + x) * 4];
            p[0] = p[1] = p[2] = (uint8_t)(value * 255.0f);
            p[3] = 255;
        }
    }
    return img;
}

constexpr float kDetailTile = 2500.0f;
constexpr float kWaveTile = 1500.0f;

// the sides of an image of the atlas as powers of 2, -1 for the others
int exactLog2(int size) {
    int bits = 0;
    while ((1 << (bits + 1)) <= size) {
        bits++;
    }
    return (1 << bits) == size ? bits : -1;
}

// the terrain of an area: its materials, its blocks at each level with their seams and skirts, the quadtree of the blocks and the land outside the map
class TerrainBuilder {
public:
    TerrainBuilder(RSArea *area, const VGAPalette &palette, const std::vector<float> &lodRanges, const TerrainLight &light, const TerrainSea &sea, const TerrainDetail &detail);
    std::shared_ptr<r4::assets::Model> build();

private:
    static constexpr int BASE_MATERIAL = 0;
    static constexpr int WAVE_LAYERS = 2;
    static constexpr float SKIRT_DEPTH = 600.0f;
    static constexpr float WAVE_SCALE[WAVE_LAYERS] = {
        1.0f,
        1.7f,
    };

    struct Cell {
        const MapVertex *current;
        const MapVertex *right;
        const MapVertex *bottomRight;
        const MapVertex *bottom;
    };

    // the materials
    int rampImageIndex();
    int addMaterial(const r4::assets::Material &material);
    r4::assets::Material groundMaterial(const std::string &name) const;
    void addBaseMaterial();
    void loadCell(size_t index);
    void loadCells();
    void addAtlas();
    void addSea();
    void addDetail();
    void addWaveMaterials();

    // the blocks
    std::vector<Cell> blockCells(int level, int block) const;
    const MapVertex *blockVertex(int level, int block, int x, int y) const;
    uint32_t topTone(uint8_t type) const;
    uint32_t vertexColor(const MapVertex *v) const;
    void computeNormals();
    static void addFaceNormal(std::unordered_map<const MapVertex *, r4::Vec3> &sums, float relief, const MapVertex *a, const MapVertex *b, const MapVertex *c);
    void addVertex(int material, const MapVertex *v, uint32_t color, r4::Vec2 uv, const MapVertex *normalOf = nullptr);
    void addTriangle(const MapVertex *a, const MapVertex *b, const MapVertex *c, const float (*colors)[4], uint16_t imageID, const float (*uv)[2]);
    void addWaves(const MapVertex *a, const MapVertex *b, const MapVertex *c);
    void addCell(const Cell &cell);
    void addSkirt(const MapVertex *a, const MapVertex *b);
    void addSkirts(int level, int block);
    r4::assets::Node takeMeshes(const std::string &name);
    void addBlock(int block);
    int buildQuadTree(int x0, int y0, int size);
    r4::assets::Node mergedBlocks(int x0, int y0, int x1, int y1);

    // the land outside the map
    static uint32_t outsideColor(const Outside &o);
    MapVertex outsidePoint(float x, float z) const;
    void addOutsideTriangle(const MapVertex *p0, uint32_t c0, const MapVertex *p1, uint32_t c1, const MapVertex *p2, uint32_t c2);
    void addStrip(const std::vector<const MapVertex *> &chain, const MapVertex &o0, const MapVertex &o1);
    void addCollar(int level, int block);
    r4::assets::Node outsideTile(float xa, float za, float xb, float zb, float cell);
    void addOutsideRing(const std::string &name, float inner, float outer, float cell);

    RSArea *area;
    const VGAPalette &palette;
    const std::vector<float> &lodRanges;
    const TerrainLight &light;
    const TerrainSea &sea;
    const TerrainDetail &detail;
    std::vector<PaletteRange> ranges;
    bool dynamic;
    bool plainTextures;
    std::shared_ptr<r4::assets::Model> model;
    int rampIndex{-1};

    // the images of the atlas: the cell of each image, and the log2 of its width and height in that cell
    std::map<int, int> atlasCell;
    std::vector<RSImage *> sources;
    std::vector<r4::assets::Image> cells;
    std::vector<uint32_t> cellSizeBits;
    int atlasMaterial{-1};
    int seaMaterial{-1};
    int detailMaterial{-1};
    int waveMaterial[WAVE_LAYERS];

    // what is being built: the meshes of a node by material, at a level
    std::vector<std::unordered_map<const MapVertex *, r4::Vec3>> normals;
    int currentLevel{0};
    std::map<int, r4::assets::Mesh> meshes;
    std::vector<r4::Vec3> blockCenter;
    std::vector<int> blockNode;
    std::vector<int> coarsestNode;
    Border border;
};

TerrainBuilder::TerrainBuilder(RSArea *area, const VGAPalette &palette, const std::vector<float> &lodRanges, const TerrainLight &light, const TerrainSea &sea, const TerrainDetail &detail) : area(area), palette(palette), lodRanges(lodRanges), light(light), sea(sea), detail(detail) {
    if (light.ranges) {
        this->ranges = *light.ranges;
    }
    this->dynamic = light.dynamic && !this->ranges.empty();
    this->plainTextures = area->tileSet() == TileSet::PACIFIC_STRIKE;
    this->model = std::make_shared<r4::assets::Model>();
    this->model->source = "terrain";
    std::fill(this->waveMaterial, this->waveMaterial + WAVE_LAYERS, -1);
    this->normals.resize(NUM_LODS);
    this->blockCenter.assign(BLOCKS_PER_MAP, r4::Vec3{0.0f, 0.0f, 0.0f});
    this->blockNode.assign(BLOCKS_PER_MAP, -1);
    this->coarsestNode.assign(BLOCKS_PER_MAP, -1);
}

int TerrainBuilder::rampImageIndex() {
    if (this->rampIndex < 0) {
        this->model->images.push_back(rampImage(this->palette, this->ranges, RampFirst::ITSELF));
        this->rampIndex = (int)this->model->images.size() - 1;
    }
    return this->rampIndex;
}

int TerrainBuilder::addMaterial(const r4::assets::Material &material) {
    this->model->materials.push_back(material);
    return (int)this->model->materials.size() - 1;
}

// a layer over the colors of the ground, with the last image of the model
r4::assets::Material TerrainBuilder::groundMaterial(const std::string &name) const {
    r4::assets::Material m;
    m.name = name;
    m.shading = r4::assets::Shading::UNLIT;
    m.diffuse = {1, 1, 1, 1};
    m.diffuseImage = (int)this->model->images.size() - 1;
    m.decal = true;
    m.doubleSided = true;
    return m;
}

void TerrainBuilder::addBaseMaterial() {
    r4::assets::Material colors;
    colors.name = "terrain colors";
    colors.doubleSided = true;
    if (this->dynamic) {
        colors.shading = r4::assets::Shading::PALETTE_RAMP;
        colors.diffuseImage = this->rampImageIndex();
        colors.rampAmbient = this->light.lighting.ambient;
        colors.rampLight = this->light.lighting.light;
    } else {
        colors.shading = r4::assets::Shading::UNLIT;
        colors.vertexColors = true;
        colors.diffuse = {1, 1, 1, 1};
    }
    this->addMaterial(colors);
}

void TerrainBuilder::loadCell(size_t index) {
    this->cells[index] = indexTexture(*this->sources[index], this->palette);
}

// the textures of the terrain, upscaled on all the cores
void TerrainBuilder::loadCells() {
    for (int imageID : terrainImages(this->area, this->sea.image)) {
        RSImage *src = this->area->GetImageByID(imageID);
        if (!src || !src->data || !src->width || !src->height) {
            continue;
        }
        this->atlasCell[imageID] = (int)this->sources.size();
        this->sources.push_back(src);
    }
    this->cells.resize(this->sources.size());
    parallelFor(this->sources.size(), std::bind(&TerrainBuilder::loadCell, this, std::placeholders::_1));
}

void TerrainBuilder::addAtlas() {
    this->loadCells();
    if (this->cells.empty()) {
        return;
    }
    int largest = 0;
    for (const r4::assets::Image &cell : this->cells) {
        largest = std::max({largest, cell.width, cell.height});
    }
    int cellBits = 0;
    while ((1 << cellBits) < largest) {
        cellBits++;
    }
    const int cellSize = 1 << cellBits;
    for (const r4::assets::Image &cell : this->cells) {
        int w = exactLog2(cell.width);
        int h = exactLog2(cell.height);
        if (w < 0 || h < 0) {
            w = cellBits;
            h = cellBits;
        }
        this->cellSizeBits.push_back((uint32_t)(w | h << 4));
    }
    const int columns = (int)std::ceil(std::sqrt((double)this->cells.size()));
    const int rows = ((int)this->cells.size() + columns - 1) / columns;
    r4::assets::Image atlas;
    atlas.name = "terrain textures";
    atlas.width = columns * cellSize;
    atlas.height = rows * cellSize;
    atlas.channels = 2;
    atlas.clampS = true;
    atlas.clampT = true;
    atlas.mipmaps = false;
    atlas.pixels.assign((size_t)atlas.width * atlas.height * 2, 0);
    for (size_t k = 0; k < this->cells.size(); k++) {
        const r4::assets::Image &cell = this->cells[k];
        const int x0 = (int)(k % columns) * cellSize;
        const int y0 = (int)(k / columns) * cellSize;
        const int w = 1 << (this->cellSizeBits[k] & 15);
        const int h = 1 << (this->cellSizeBits[k] >> 4);
        for (int y = 0; y < h; y++) {
            for (int x = 0; x < w; x++) {
                const uint8_t *from = &cell.pixels[((size_t)(y * cell.height / h) * cell.width + x * cell.width / w) * 2];
                uint8_t *to = &atlas.pixels[((size_t)(y0 + y) * atlas.width + x0 + x) * 2];
                to[0] = from[0];
                to[1] = from[1];
            }
        }
    }
    r4::assets::Material m;
    m.diffuseImage = this->rampImageIndex();
    this->model->images.push_back(std::move(atlas));
    m.name = "terrain textures";
    m.shading = r4::assets::Shading::PALETTE_RAMP;
    m.vertexColors = !this->dynamic || this->plainTextures;
    m.rampAmbient = this->light.lighting.ambient;
    m.rampLight = this->light.lighting.light;
    m.indexImage = (int)this->model->images.size() - 1;
    m.indexAtlasColumns = columns;
    m.indexAtlasRows = rows;
    m.alpha = r4::assets::AlphaMode::BLEND;
    m.decal = true;
    m.doubleSided = true;
    this->atlasMaterial = this->addMaterial(m);
}

// the sea of Pacific Strike: its tile repeated over the world, over the colors as the atlas, as the GL_DECAL of the game
void TerrainBuilder::addSea() {
    const RSImage *src = this->sea.tile;
    if (this->sea.image < 0 || !src || !src->data || !src->width || !src->height) {
        return;
    }
    r4::assets::Image tile;
    tile.name = "sea";
    tile.width = (int)src->width;
    tile.height = (int)src->height;
    tile.channels = 4;
    tile.pixels.resize((size_t)tile.width * tile.height * 4);
    for (int y = 0; y < tile.height; y++) {
        for (int x = 0; x < tile.width; x++) {
            const uint32_t c = texelColor(this->palette, src->data[(size_t)y * tile.width + x]) | 0xff000000u;
            std::memcpy(&tile.pixels[((size_t)(tile.height - 1 - y) * tile.width + x) * 4], &c, 4);
        }
    }
    const TextureQuality &quality = textureQuality();
    if (quality.upscale != r4::assets::Upscale::NONE) {
        tile = upscaled(tile, quality.upscale);
        tile.name = "sea";
    }
    tile.clampS = false;
    tile.clampT = false;
    tile.mipmaps = quality.mipmaps;
    this->model->images.push_back(std::move(tile));
    this->seaMaterial = this->addMaterial(this->groundMaterial("sea"));
}

// the detail, multiplied on the finest level
void TerrainBuilder::addDetail() {
    if (this->detail.detail <= 0) {
        return;
    }
    this->model->images.push_back(noiseImage("terrain detail", std::min(this->detail.detail, 100), false));
    r4::assets::Material m = this->groundMaterial("terrain detail");
    m.alpha = r4::assets::AlphaMode::MULTIPLY;
    this->detailMaterial = this->addMaterial(m);
}

// the waves, multiplied on the finest level: two layers that drift in different directions, in tiles per second
void TerrainBuilder::addWaveMaterials() {
    if (this->detail.waves <= 0) {
        return;
    }
    this->model->images.push_back(noiseImage("water waves", std::min(this->detail.waves, 100), true));
    const r4::Vec2 drift[WAVE_LAYERS] = {
        {0.010f, 0.006f},
        {-0.007f, 0.012f},
    };
    for (int layer = 0; layer < WAVE_LAYERS; layer++) {
        r4::assets::Material m = this->groundMaterial("water waves " + std::to_string(layer + 1));
        m.vertexColors = true;
        m.alpha = r4::assets::AlphaMode::MULTIPLY;
        m.uvScroll = drift[layer];
        m.fadeStart = 8000.0f;
        m.fadeEnd = 30000.0f;
        m.drawOrder = layer;
        this->waveMaterial[layer] = this->addMaterial(m);
    }
}

// the cells of a block, then those of its seams with the blocks on its right, below it and at its corner
std::vector<TerrainBuilder::Cell> TerrainBuilder::blockCells(int level, int block) const {
    std::vector<Cell> found;
    AreaBlock *b = this->area->GetAreaBlockByID(level, block);
    if (!b || b->sideSize < 2) {
        return found;
    }
    const int side = b->sideSize;
    const int last = BLOCK_PER_MAP_SIDE - 1;
    for (int x = 0; x < side - 1; x++) {
        for (int y = 0; y < side - 1; y++) {
            found.push_back({b->GetVertice(x, y), b->GetVertice(x + 1, y), b->GetVertice(x + 1, y + 1), b->GetVertice(x, y + 1)});
        }
    }
    AreaBlock *right = block % BLOCK_PER_MAP_SIDE != last ? this->area->GetAreaBlockByID(level, block + 1) : nullptr;
    AreaBlock *below = block / BLOCK_PER_MAP_SIDE != last ? this->area->GetAreaBlockByID(level, block + BLOCK_PER_MAP_SIDE) : nullptr;
    if (right) {
        for (int y = 0; y < side - 1; y++) {
            found.push_back({b->GetVertice(side - 1, y), right->GetVertice(0, y), right->GetVertice(0, y + 1), b->GetVertice(side - 1, y + 1)});
        }
    }
    if (below) {
        for (int x = 0; x < side - 1; x++) {
            found.push_back({b->GetVertice(x, side - 1), b->GetVertice(x + 1, side - 1), below->GetVertice(x + 1, 0), below->GetVertice(x, 0)});
        }
    }
    AreaBlock *corner = right && below ? this->area->GetAreaBlockByID(level, block + 1 + BLOCK_PER_MAP_SIDE) : nullptr;
    if (corner) {
        found.push_back({b->GetVertice(side - 1, side - 1), right->GetVertice(0, side - 1), corner->GetVertice(0, 0), below->GetVertice(side - 1, 0)});
    }
    return found;
}

// a vertex of a block, or the first one of the next block when x or y is the side of the block; null out of the map
const MapVertex *TerrainBuilder::blockVertex(int level, int block, int x, int y) const {
    const int side = this->area->GetAreaBlockByID(level, block)->sideSize;
    int bx = block % BLOCK_PER_MAP_SIDE;
    int by = block / BLOCK_PER_MAP_SIDE;
    if (x == side) {
        bx++;
        x = 0;
    }
    if (y == side) {
        by++;
        y = 0;
    }
    if (bx >= BLOCK_PER_MAP_SIDE || by >= BLOCK_PER_MAP_SIDE) {
        return nullptr;
    }
    return this->area->GetAreaBlockByID(level, by * BLOCK_PER_MAP_SIDE + bx)->GetVertice(x, y);
}

// the brightest tone of the ramp of a terrain type, as a palette index
uint32_t TerrainBuilder::topTone(uint8_t type) const {
    const PaletteRange &range = type < this->ranges.size() ? this->ranges[type] : this->ranges[0];
    return (uint32_t)std::min(255, range.first + range.shades) | 0xff000000u;
}

uint32_t TerrainBuilder::vertexColor(const MapVertex *v) const {
    return this->dynamic ? this->topTone(v->type) : VGAPalette::packColor(v->color);
}

void TerrainBuilder::addFaceNormal(std::unordered_map<const MapVertex *, r4::Vec3> &sums, float relief, const MapVertex *a, const MapVertex *b, const MapVertex *c) {
    r4::Vec3 pa{a->v.x, a->v.y * relief, a->v.z};
    r4::Vec3 pb{b->v.x, b->v.y * relief, b->v.z};
    r4::Vec3 pc{c->v.x, c->v.y * relief, c->v.z};
    r4::Vec3 f = r4::cross(pb - pa, pc - pa);
    if (f.y < 0) {
        f = -f;
    }
    sums[a] += f;
    sums[b] += f;
    sums[c] += f;
}

void TerrainBuilder::computeNormals() {
    for (int level = 0; level < NUM_LODS; level++) {
        std::unordered_map<const MapVertex *, r4::Vec3> &sums = this->normals[level];
        for (int i = 0; i < BLOCKS_PER_MAP; i++) {
            for (const Cell &cell : this->blockCells(level, i)) {
                addFaceNormal(sums, this->light.relief, cell.current, cell.bottomRight, cell.bottom);
                addFaceNormal(sums, this->light.relief, cell.current, cell.right, cell.bottomRight);
            }
        }
        for (auto &[vertex, normal] : sums) {
            normal = r4::length(normal) > 0 ? r4::normalize(normal) : r4::Vec3{0.0f, 1.0f, 0.0f};
        }
    }
}

// normalOf: the vertex of the map whose normal it takes, itself without it
void TerrainBuilder::addVertex(int material, const MapVertex *v, uint32_t color, r4::Vec2 uv, const MapVertex *normalOf) {
    r4::assets::Mesh &mesh = this->meshes[material];
    r4::assets::Vertex out;
    out.position = {v->v.x, v->v.y, v->v.z};
    out.normal = {0.0f, 1.0f, 0.0f};
    if (this->dynamic) {
        auto it = this->normals[this->currentLevel].find(normalOf ? normalOf : v);
        if (it != this->normals[this->currentLevel].end()) {
            out.normal = it->second;
        }
    }
    out.uv = uv;
    out.color = color;
    mesh.vertices.push_back(out);
    mesh.indices.push_back((uint32_t)mesh.vertices.size() - 1);
}

void TerrainBuilder::addTriangle(const MapVertex *a, const MapVertex *b, const MapVertex *c, const float (*colors)[4], uint16_t imageID, const float (*uv)[2]) {
    const MapVertex *corner[3] = {a, b, c};
    if (this->dynamic) {
        const uint32_t tone = this->topTone(RSArea::highestVertex(a, b, c)->type);
        for (int k = 0; k < 3; k++) {
            this->addVertex(BASE_MATERIAL, corner[k], tone, {0.0f, 0.0f});
        }
        if (this->area->isTerrainFlat()) {
            std::vector<r4::assets::Vertex> &vertices = this->meshes[BASE_MATERIAL].vertices;
            const size_t first = vertices.size() - 3;
            r4::Vec3 sum = vertices[first].normal + vertices[first + 1].normal + vertices[first + 2].normal;
            for (int k = 0; k < 3; k++) {
                vertices[first + k].normal = r4::normalize(sum);
            }
        }
    } else {
        for (int k = 0; k < 3; k++) {
            this->addVertex(BASE_MATERIAL, corner[k], VGAPalette::packColor(colors[k]), {0.0f, 0.0f});
        }
    }
    if (imageID == TEXTURE_NONE) {
        return;
    }
    if (this->seaMaterial >= 0 && imageID == this->sea.image) {
        for (int k = 0; k < 3; k++) {
            this->addVertex(this->seaMaterial, corner[k], 0xffffffffu, {corner[k]->v.x / this->sea.tileMeters, corner[k]->v.z / this->sea.tileMeters});
        }
        return;
    }
    auto cell = this->atlasCell.find(imageID);
    if (this->atlasMaterial < 0 || cell == this->atlasCell.end()) {
        return;
    }
    const uint32_t cellBits = (uint32_t)(cell->second & 0xff) << 8 | (uint32_t)(cell->second >> 8 & 0xff) << 16 | this->cellSizeBits[cell->second] << 24;
    float intensity[3];
    for (int k = 0; k < 3; k++) {
        intensity[k] = corner[k]->flag / 255.0f;
    }
    if (this->area->isTerrainFlat()) {
        float average = (intensity[0] + intensity[1] + intensity[2]) / 3;
        std::fill(intensity, intensity + 3, average);
    }
    if (this->plainTextures) {
        std::fill(intensity, intensity + 3, 1.0f);
    }
    for (int k = 0; k < 3; k++) {
        const uint32_t level = (uint32_t)(intensity[k] * 255 + 0.5f);
        this->addVertex(this->atlasMaterial, corner[k], level | cellBits, {uv[k][0], 1 - uv[k][1]});
    }
}

// the waves on water without a texture: weaker near the shore
void TerrainBuilder::addWaves(const MapVertex *a, const MapVertex *b, const MapVertex *c) {
    if (a->type != TERRAIN_WATER || b->type != TERRAIN_WATER || c->type != TERRAIN_WATER) {
        return;
    }
    for (int layer = 0; layer < WAVE_LAYERS; layer++) {
        for (const MapVertex *v : {a, b, c}) {
            const float shore = std::clamp((v->waterShare - 0.4f) / 0.5f, 0.0f, 1.0f);
            this->addVertex(this->waveMaterial[layer], v, VGAPalette::packColor(1, 1, 1, shore), {v->v.x / kWaveTile * WAVE_SCALE[layer], v->v.z / kWaveTile * WAVE_SCALE[layer]});
        }
    }
}

void TerrainBuilder::addCell(const Cell &cell) {
    const MapVertex *current = cell.current;
    const uint16_t lowerImage = this->area->isTextureShown(current->lowerImageID) ? current->lowerImageID : (uint16_t)TEXTURE_NONE;
    const uint16_t upperImage = this->area->isTextureShown(current->upperImageID) ? current->upperImageID : (uint16_t)TEXTURE_NONE;
    this->addTriangle(current, cell.bottomRight, cell.bottom, current->lowerColors, lowerImage, current->lowerUV);
    this->addTriangle(current, cell.right, cell.bottomRight, current->upperColors, upperImage, current->upperUV);
    if (this->currentLevel != 0) {
        return;
    }
    if (this->detailMaterial >= 0) {
        for (const MapVertex *v : {current, cell.bottomRight, cell.bottom, current, cell.right, cell.bottomRight}) {
            this->addVertex(this->detailMaterial, v, 0xffffffffu, {v->v.x / kDetailTile, v->v.z / kDetailTile});
        }
    }
    if (this->waveMaterial[0] < 0) {
        return;
    }
    if (lowerImage == TEXTURE_NONE) {
        this->addWaves(current, cell.bottomRight, cell.bottom);
    }
    if (upperImage == TEXTURE_NONE) {
        this->addWaves(current, cell.right, cell.bottomRight);
    }
}

// a wall under a side of a block: it hides the cracks between two levels
void TerrainBuilder::addSkirt(const MapVertex *a, const MapVertex *b) {
    if (!a || !b) {
        return;
    }
    MapVertex underA = *a;
    MapVertex underB = *b;
    underA.v.y -= SKIRT_DEPTH;
    underB.v.y -= SKIRT_DEPTH;
    const uint32_t colorA = this->vertexColor(a);
    const uint32_t colorB = this->vertexColor(b);
    this->addVertex(BASE_MATERIAL, a, colorA, {0.0f, 0.0f});
    this->addVertex(BASE_MATERIAL, b, colorB, {0.0f, 0.0f});
    this->addVertex(BASE_MATERIAL, &underB, colorB, {0.0f, 0.0f}, b);
    this->addVertex(BASE_MATERIAL, a, colorA, {0.0f, 0.0f});
    this->addVertex(BASE_MATERIAL, &underB, colorB, {0.0f, 0.0f}, b);
    this->addVertex(BASE_MATERIAL, &underA, colorA, {0.0f, 0.0f}, a);
}

void TerrainBuilder::addSkirts(int level, int block) {
    const int side = this->area->GetAreaBlockByID(level, block)->sideSize;
    const int endX = block % BLOCK_PER_MAP_SIDE != BLOCK_PER_MAP_SIDE - 1 ? side : side - 1;
    const int endY = block / BLOCK_PER_MAP_SIDE != BLOCK_PER_MAP_SIDE - 1 ? side : side - 1;
    for (int x = 0; x < endX; x++) {
        this->addSkirt(this->blockVertex(level, block, x, 0), this->blockVertex(level, block, x + 1, 0));
        this->addSkirt(this->blockVertex(level, block, x, endY), this->blockVertex(level, block, x + 1, endY));
    }
    for (int y = 0; y < endY; y++) {
        this->addSkirt(this->blockVertex(level, block, 0, y), this->blockVertex(level, block, 0, y + 1));
        this->addSkirt(this->blockVertex(level, block, endX, y), this->blockVertex(level, block, endX, y + 1));
    }
}

// the meshes built since the last call, in a node
r4::assets::Node TerrainBuilder::takeMeshes(const std::string &name) {
    r4::assets::Node node;
    node.name = name;
    for (auto &[material, mesh] : this->meshes) {
        mesh.material = material;
        mesh.name = this->model->materials[material].name;
        mesh.computeBounds();
        node.meshes.push_back((int)this->model->meshes.size());
        this->model->meshes.push_back(std::move(mesh));
    }
    this->meshes.clear();
    return node;
}

uint32_t TerrainBuilder::outsideColor(const Outside &o) {
    return VGAPalette::packColor(o.color.x, o.color.y, o.color.z, 1);
}

MapVertex TerrainBuilder::outsidePoint(float x, float z) const {
    MapVertex v{};
    v.v.x = x;
    v.v.y = outside(this->border, x, z).height;
    v.v.z = z;
    return v;
}

// with the dynamic light, the three corners take the tone of the land at the middle of the triangle
void TerrainBuilder::addOutsideTriangle(const MapVertex *p0, uint32_t c0, const MapVertex *p1, uint32_t c1, const MapVertex *p2, uint32_t c2) {
    if (this->dynamic) {
        const uint32_t tone = this->topTone(outside(this->border, (p0->v.x + p1->v.x + p2->v.x) / 3, (p0->v.z + p1->v.z + p2->v.z) / 3).type);
        c0 = tone;
        c1 = tone;
        c2 = tone;
    }
    this->addVertex(BASE_MATERIAL, p0, c0, {0.0f, 0.0f});
    this->addVertex(BASE_MATERIAL, p1, c1, {0.0f, 0.0f});
    this->addVertex(BASE_MATERIAL, p2, c2, {0.0f, 0.0f});
}

// the land between a side of the map (chain) and the segment o0 o1 of the edge of the collar
void TerrainBuilder::addStrip(const std::vector<const MapVertex *> &chain, const MapVertex &o0, const MapVertex &o1) {
    if (chain.size() < 2 || this->border.position.empty()) {
        return;
    }
    const size_t count = chain.size();
    const Outside a = outside(this->border, o0.v.x, o0.v.z);
    const Outside b = outside(this->border, o1.v.x, o1.v.z);
    std::vector<MapVertex> outer(count);
    std::vector<uint32_t> outerColor(count);
    for (size_t k = 0; k < count; k++) {
        float t = (float)k / (float)(count - 1);
        outer[k].v.x = o0.v.x + (o1.v.x - o0.v.x) * t;
        outer[k].v.y = o0.v.y + (o1.v.y - o0.v.y) * t;
        outer[k].v.z = o0.v.z + (o1.v.z - o0.v.z) * t;
        Outside o;
        o.color = a.color + (b.color - a.color) * t;
        outerColor[k] = outsideColor(o);
    }
    for (size_t k = 0; k + 1 < count; k++) {
        const uint32_t inner0 = VGAPalette::packColor(chain[k]->color);
        const uint32_t inner1 = VGAPalette::packColor(chain[k + 1]->color);
        this->addOutsideTriangle(chain[k], inner0, chain[k + 1], inner1, &outer[k + 1], outerColor[k + 1]);
        this->addOutsideTriangle(chain[k], inner0, &outer[k + 1], outerColor[k + 1], &outer[k], outerColor[k]);
    }
}

// the collar along the sides of a block that are on the edge of the map
void TerrainBuilder::addCollar(int level, int block) {
    const int last = BLOCK_PER_MAP_SIDE - 1;
    const int bx = block % BLOCK_PER_MAP_SIDE;
    const int by = block / BLOCK_PER_MAP_SIDE;
    AreaBlock *b = this->area->GetAreaBlockByID(level, block);
    if (!b || b->sideSize < 2) {
        return;
    }
    const int side = b->sideSize;
    const float x0 = -kMapHalf + bx * BLOCK_WIDTH;
    const float z0 = -kMapHalf + by * BLOCK_WIDTH;
    const float xs = bx == 0 ? -kCollarEdge : x0;
    const float xe = bx == last ? kCollarEdge : x0 + BLOCK_WIDTH;
    const float zs = by == 0 ? -kCollarEdge : z0;
    const float ze = by == last ? kCollarEdge : z0 + BLOCK_WIDTH;
    AreaBlock *next = bx < last ? this->area->GetAreaBlockByID(level, block + 1) : nullptr;
    AreaBlock *below = by < last ? this->area->GetAreaBlockByID(level, block + BLOCK_PER_MAP_SIDE) : nullptr;
    std::vector<const MapVertex *> chain;
    if (by == 0) {
        chain.clear();
        for (int x = 0; x < side; x++) {
            chain.push_back(b->GetVertice(x, 0));
        }
        if (next) {
            chain.push_back(next->GetVertice(0, 0));
        }
        this->addStrip(chain, this->outsidePoint(xs, -kCollarEdge), this->outsidePoint(xe, -kCollarEdge));
    }
    if (by == last) {
        chain.clear();
        for (int x = 0; x < side; x++) {
            chain.push_back(b->GetVertice(x, side - 1));
        }
        if (next) {
            chain.push_back(next->GetVertice(0, side - 1));
        }
        this->addStrip(chain, this->outsidePoint(xs, kCollarEdge), this->outsidePoint(xe, kCollarEdge));
    }
    if (bx == 0) {
        chain.clear();
        for (int y = 0; y < side; y++) {
            chain.push_back(b->GetVertice(0, y));
        }
        if (below) {
            chain.push_back(below->GetVertice(0, 0));
        }
        this->addStrip(chain, this->outsidePoint(-kCollarEdge, zs), this->outsidePoint(-kCollarEdge, ze));
    }
    if (bx == last) {
        chain.clear();
        for (int y = 0; y < side; y++) {
            chain.push_back(b->GetVertice(side - 1, y));
        }
        if (below) {
            chain.push_back(below->GetVertice(side - 1, 0));
        }
        this->addStrip(chain, this->outsidePoint(kCollarEdge, zs), this->outsidePoint(kCollarEdge, ze));
    }
}

// a block: a LOD node with a child for each level
void TerrainBuilder::addBlock(int block) {
    r4::assets::Node group;
    group.name = "block " + std::to_string(block % BLOCK_PER_MAP_SIDE) + "," + std::to_string(block / BLOCK_PER_MAP_SIDE);
    r4::assets::Node lod;
    lod.name = "levels of detail";
    lod.kind = r4::assets::NodeKind::LOD;
    lod.lodRanges = this->lodRanges;
    AreaBlock *finest = this->area->GetAreaBlockByID(0, block);
    if (finest && finest->sideSize >= 2) {
        r4::Box box;
        for (int v = 0; v < finest->sideSize * finest->sideSize; v++) {
            const MapVertex *p = &finest->vertice[v];
            box.extend({p->v.x, p->v.y, p->v.z});
        }
        this->blockCenter[block] = box.center();
        lod.lodCenter = this->blockCenter[block];
        lod.hasLodCenter = true;
    }
    std::vector<r4::assets::Node> levels;
    for (int level = 0; level < NUM_LODS; level++) {
        this->currentLevel = level;
        AreaBlock *b = this->area->GetAreaBlockByID(level, block);
        if (b && b->sideSize >= 2) {
            for (const Cell &cell : this->blockCells(level, block)) {
                this->addCell(cell);
            }
            this->addSkirts(level, block);
        }
        this->addCollar(level, block);
        levels.push_back(this->takeMeshes("LVL" + std::to_string(level) + " (" + std::to_string(b ? b->sideSize * b->sideSize : 0) + " vertices)"));
    }
    const int groupIndex = (int)this->model->nodes.size();
    this->model->nodes.push_back(group);
    this->blockNode[block] = groupIndex;
    const int lodIndex = (int)this->model->nodes.size();
    this->model->nodes.push_back(lod);
    this->model->nodes[groupIndex].children.push_back(lodIndex);
    for (const r4::assets::Node &level : levels) {
        this->model->nodes.push_back(level);
        this->model->nodes[lodIndex].children.push_back((int)this->model->nodes.size() - 1);
        this->coarsestNode[block] = (int)this->model->nodes.size() - 1;
    }
}

// the coarsest level of the blocks from x0, y0 to x1, y1 (not included), a mesh for each material
r4::assets::Node TerrainBuilder::mergedBlocks(int x0, int y0, int x1, int y1) {
    for (int by = y0; by < y1; by++) {
        for (int bx = x0; bx < x1; bx++) {
            const int coarsest = this->coarsestNode[by * BLOCK_PER_MAP_SIDE + bx];
            if (coarsest < 0) {
                continue;
            }
            for (int index : this->model->nodes[coarsest].meshes) {
                const r4::assets::Mesh &from = this->model->meshes[index];
                r4::assets::Mesh &to = this->meshes[from.material];
                const uint32_t base = (uint32_t)to.vertices.size();
                to.vertices.insert(to.vertices.end(), from.vertices.begin(), from.vertices.end());
                for (uint32_t i : from.indices) {
                    to.indices.push_back(base + i);
                }
            }
        }
    }
    return this->takeMeshes("LVL" + std::to_string(NUM_LODS - 1) + " merged");
}

// the node of a square of size x size blocks: its four quarters near, its blocks merged far; -1 out of the map
int TerrainBuilder::buildQuadTree(int x0, int y0, int size) {
    const int n = BLOCK_PER_MAP_SIDE;
    if (x0 >= n || y0 >= n) {
        return -1;
    }
    if (size == 1) {
        return this->blockNode[y0 * n + x0];
    }
    const int half = size / 2;
    r4::assets::Node nearNode;
    nearNode.name = "blocks";
    for (int dy = 0; dy < 2; dy++) {
        for (int dx = 0; dx < 2; dx++) {
            const int child = this->buildQuadTree(x0 + dx * half, y0 + dy * half, half);
            if (child >= 0) {
                nearNode.children.push_back(child);
            }
        }
    }
    if (nearNode.children.empty()) {
        return -1;
    }
    const int x1 = std::min(n, x0 + size);
    const int y1 = std::min(n, y0 + size);
    r4::Vec3 center{0.0f, 0.0f, 0.0f};
    for (int by = y0; by < y1; by++) {
        for (int bx = x0; bx < x1; bx++) {
            center += this->blockCenter[by * n + bx];
        }
    }
    center /= (float)((x1 - x0) * (y1 - y0));
    float reach = 0;
    for (int by = y0; by < y1; by++) {
        for (int bx = x0; bx < x1; bx++) {
            reach = std::max(reach, r4::length(this->blockCenter[by * n + bx] - center));
        }
    }
    const float coarsestFrom = this->lodRanges.size() >= NUM_LODS ? this->lodRanges[NUM_LODS - 1] : 0;
    const r4::assets::Node farNode = this->mergedBlocks(x0, y0, x1, y1);
    r4::assets::Node lod;
    lod.name = "quad " + std::to_string(x0) + "," + std::to_string(y0) + " (" + std::to_string(x1 - x0) + " x " + std::to_string(y1 - y0) + " blocks)";
    lod.kind = r4::assets::NodeKind::LOD;
    lod.lodRanges = {0, coarsestFrom + reach, 1e30f};
    lod.lodCenter = center;
    lod.hasLodCenter = true;
    this->model->nodes.push_back(nearNode);
    lod.children.push_back((int)this->model->nodes.size() - 1);
    this->model->nodes.push_back(farNode);
    lod.children.push_back((int)this->model->nodes.size() - 1);
    this->model->nodes.push_back(lod);
    return (int)this->model->nodes.size() - 1;
}

// a rectangle of land outside the map, in squares of about cell
r4::assets::Node TerrainBuilder::outsideTile(float xa, float za, float xb, float zb, float cell) {
    this->currentLevel = 0;
    const int nx = std::max(1, (int)std::lround((xb - xa) / cell));
    const int nz = std::max(1, (int)std::lround((zb - za) / cell));
    const size_t row = (size_t)nx + 1;
    std::vector<MapVertex> grid;
    std::vector<uint32_t> colors;
    for (int z = 0; z <= nz; z++) {
        for (int x = 0; x <= nx; x++) {
            const MapVertex v = this->outsidePoint(xa + (xb - xa) * x / nx, za + (zb - za) * z / nz);
            grid.push_back(v);
            colors.push_back(outsideColor(outside(this->border, v.v.x, v.v.z)));
        }
    }
    for (int z = 0; z < nz; z++) {
        for (int x = 0; x < nx; x++) {
            const size_t current = z * row + x;
            const size_t right = current + 1;
            const size_t bottom = current + row;
            const size_t bottomRight = bottom + 1;
            this->addOutsideTriangle(&grid[current], colors[current], &grid[bottomRight], colors[bottomRight], &grid[bottom], colors[bottom]);
            this->addOutsideTriangle(&grid[current], colors[current], &grid[right], colors[right], &grid[bottomRight], colors[bottomRight]);
        }
    }
    return this->takeMeshes("tile " + std::to_string((int)(xa / 1000)) + "," + std::to_string((int)(za / 1000)) + " km");
}

// the land from inner to outer around the map: the eight rectangles around the middle, those of the middle sides in two
void TerrainBuilder::addOutsideRing(const std::string &name, float inner, float outer, float cell) {
    r4::assets::Node group;
    group.name = name;
    const int groupIndex = (int)this->model->nodes.size();
    this->model->nodes.push_back(group);
    this->model->nodes[0].children.push_back(groupIndex);
    const float edges[4] = {-outer, -inner, inner, outer};
    for (int zi = 0; zi < 3; zi++) {
        for (int xi = 0; xi < 3; xi++) {
            if (xi == 1 && zi == 1) {
                continue;
            }
            std::vector<std::pair<float, float>> xspans{{edges[xi], edges[xi + 1]}};
            if (xi == 1) {
                xspans = {{edges[xi], 0.0f}, {0.0f, edges[xi + 1]}};
            }
            std::vector<std::pair<float, float>> zspans{{edges[zi], edges[zi + 1]}};
            if (zi == 1) {
                zspans = {{edges[zi], 0.0f}, {0.0f, edges[zi + 1]}};
            }
            for (const auto &[x0, x1] : xspans) {
                for (const auto &[z0, z1] : zspans) {
                    this->model->nodes.push_back(this->outsideTile(x0, z0, x1, z1, cell));
                    this->model->nodes[groupIndex].children.push_back((int)this->model->nodes.size() - 1);
                }
            }
        }
    }
}

std::shared_ptr<r4::assets::Model> TerrainBuilder::build() {
    this->addBaseMaterial();
    this->addAtlas();
    this->addSea();
    this->addDetail();
    this->addWaveMaterials();
    if (this->dynamic) {
        this->computeNormals();
    }
    r4::assets::Node root;
    root.name = "terrain";
    this->model->nodes.push_back(root);
    this->border = mapBorder(this->area);
    for (int i = 0; i < BLOCKS_PER_MAP; i++) {
        this->addBlock(i);
    }
    int side = 1;
    while (side < BLOCK_PER_MAP_SIDE) {
        side *= 2;
    }
    const int quadRoot = this->buildQuadTree(0, 0, side);
    if (quadRoot >= 0) {
        this->model->nodes[0].children.push_back(quadRoot);
    }
    if (this->model->meshes.empty()) {
        return nullptr;
    }
    if (this->border.position.empty()) {
        return this->model;
    }
    this->addOutsideRing("outside, inner ring", kCollarEdge, kInnerRingEdge, BLOCK_WIDTH);
    this->addOutsideRing("outside, outer ring", kInnerRingEdge, kWorldEdge, kWorldEdge);
    return this->model;
}

} // namespace

std::shared_ptr<r4::assets::Model> terrainModel(RSArea *area, const VGAPalette &palette, const std::vector<float> &lodRanges, const TerrainLight &light, const TerrainSea &sea, const TerrainDetail &detail) {
    if (!area || !area->GetAreaBlockByID(0, 0)) {
        return nullptr;
    }
    return TerrainBuilder(area, palette, lodRanges, light, sea, detail).build();
}

namespace {

// smooth value noise that repeats after cells lattice cells: the tiles join without a seam
float runwayNoise(float u, float v, int cells, int seed) {
    const float fx = u * cells;
    const float fy = v * cells;
    const int ix = (int)std::floor(fx);
    const int iy = (int)std::floor(fy);
    float tx = fx - ix;
    float ty = fy - iy;
    tx = tx * tx * (3.0f - 2.0f * tx);
    ty = ty * ty * (3.0f - 2.0f * ty);
    const int x0 = ix % cells;
    const int y0 = iy % cells;
    const int x1 = (ix + 1) % cells;
    const int y1 = (iy + 1) % cells;
    const float a = latticeHash(x0, y0, seed);
    const float b = latticeHash(x1, y0, seed);
    const float c = latticeHash(x0, y1, seed);
    const float d = latticeHash(x1, y1, seed);
    return (a * (1.0f - tx) + b * tx) * (1.0f - ty) + (c * (1.0f - tx) + d * tx) * ty;
}

// 3 x 3 blur of an RGB picture, the edges clamped
void blurRGB(std::vector<float> &pixels, int w, int h) {
    std::vector<float> out(pixels.size());
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            for (int c = 0; c < 3; c++) {
                float sum = 0.0f;
                float weight = 0.0f;
                for (int dy = -1; dy <= 1; dy++) {
                    for (int dx = -1; dx <= 1; dx++) {
                        const int xx = std::clamp(x + dx, 0, w - 1);
                        const int yy = std::clamp(y + dy, 0, h - 1);
                        const float k = (dx == 0 ? 2.0f : 1.0f) * (dy == 0 ? 2.0f : 1.0f);
                        sum += pixels[((size_t)yy * w + xx) * 3 + c] * k;
                        weight += k;
                    }
                }
                out[((size_t)y * w + x) * 3 + c] = sum / weight;
            }
        }
    }
    pixels.swap(out);
}

// a tile of a runway at size x size: its colors (a hole takes the color of the triangle and stays clear), smoothed when it is noisy asphalt, enlarged,
// and a grain of three sizes with a speckle; the tiles with large flat areas of a light color (painted numbers) keep their sharp edges
r4::assets::Image runwayTile(const RSImage &src, const VGAPalette &palette, const Texel &under, int size) {
    const int w = (int)src.width;
    const int h = (int)src.height;
    std::vector<float> source((size_t)w * h * 3);
    std::vector<float> opacity((size_t)w * h);
    std::map<uint32_t, int> colors;
    for (int i = 0; i < w * h; i++) {
        const Texel &t = palette.colors[src.data[i]];
        const Texel &o = t.a ? t : under;
        source[(size_t)i * 3] = o.r / 255.0f;
        source[(size_t)i * 3 + 1] = o.g / 255.0f;
        source[(size_t)i * 3 + 2] = o.b / 255.0f;
        opacity[(size_t)i] = t.a ? 1.0f : 0.0f;
        colors[(uint32_t)(o.r >> 2) << 12 | (uint32_t)(o.g >> 2) << 6 | (uint32_t)(o.b >> 2)]++;
    }
    int modeCount = 0;
    uint32_t modeKey = 0;
    for (const auto &[key, count] : colors) {
        if (count > modeCount) {
            modeCount = count;
            modeKey = key;
        }
    }
    const float modeLuma = ((float)(modeKey >> 12 & 63) + (float)(modeKey >> 6 & 63) + (float)(modeKey & 63)) * 4.0f / (3.0f * 255.0f);
    // the dark flat tiles are rubber marks: smoothed as the asphalt, else their coarse pixels show next to the others
    const bool sharp = (float)modeCount / (float)(w * h) >= 0.30f && modeLuma >= 0.30f;
    if (!sharp) {
        blurRGB(source, w, h);
        blurRGB(source, w, h);
    }
    const int outW = size;
    const int outH = std::max(2, (int)((long long)size * h / w));
    r4::assets::Image out;
    out.name = std::string("runway ") + src.name;
    out.width = outW;
    out.height = outH;
    out.channels = 4;
    out.clampS = out.clampT = true;
    out.mipmaps = true;
    out.pixels.resize((size_t)outW * outH * 4);
    for (int y = 0; y < outH; y++) {
        const float sy = ((y + 0.5f) / outH) * h - 0.5f;
        const int y0 = std::clamp((int)std::floor(sy), 0, h - 1);
        const int y1 = std::min(h - 1, y0 + 1);
        const float fy = std::clamp(sy - y0, 0.0f, 1.0f);
        for (int x = 0; x < outW; x++) {
            const float sx = ((x + 0.5f) / outW) * w - 0.5f;
            const int x0 = std::clamp((int)std::floor(sx), 0, w - 1);
            const int x1 = std::min(w - 1, x0 + 1);
            const float fx = std::clamp(sx - x0, 0.0f, 1.0f);
            float rgb[3];
            float luma = 0.0f;
            for (int c = 0; c < 3; c++) {
                const float top = source[((size_t)y0 * w + x0) * 3 + c] * (1.0f - fx) + source[((size_t)y0 * w + x1) * 3 + c] * fx;
                const float bottom = source[((size_t)y1 * w + x0) * 3 + c] * (1.0f - fx) + source[((size_t)y1 * w + x1) * 3 + c] * fx;
                rgb[c] = top * (1.0f - fy) + bottom * fy;
                luma += rgb[c] / 3.0f;
            }
            const float u = (x + 0.5f) / outW;
            const float v = (y + 0.5f) / outH;
            float grain = 0.0f;
            grain += (runwayNoise(u, v, 21, 100) - 0.5f) * 0.10f;
            grain += (runwayNoise(u, v, 85, 101) - 0.5f) * 0.14f;
            grain += (runwayNoise(u, v, 341, 102) - 0.5f) * 0.20f;
            grain += (latticeHash(x, y, 103) - 0.5f) * 0.22f;
            // the rubber (dark) shows less aggregate than the bare light asphalt
            const float factor = 1.0f + grain * (0.35f + 1.1f * std::min(1.0f, luma * 1.6f));
            // the rows of R4nkine from the bottom
            uint8_t *d = &out.pixels[((size_t)(outH - 1 - y) * outW + x) * 4];
            for (int c = 0; c < 3; c++) {
                d[c] = (uint8_t)std::clamp(rgb[c] * factor * 255.0f, 0.0f, 255.0f);
            }
            const float topOpacity = opacity[(size_t)y0 * w + x0] * (1.0f - fx) + opacity[(size_t)y0 * w + x1] * fx;
            const float bottomOpacity = opacity[(size_t)y1 * w + x0] * (1.0f - fx) + opacity[(size_t)y1 * w + x1] * fx;
            d[3] = (uint8_t)std::lround((topOpacity * (1.0f - fy) + bottomOpacity * fy) * 255.0f);
        }
    }
    return out;
}

// worn paint: a grey grain of about 0.7 to 1.0 that repeats, multiplied on the flat color of the markings
r4::assets::Image markingGrain() {
    const int n = 512;
    r4::assets::Image img;
    img.name = "runway markings grain";
    img.width = n;
    img.height = n;
    img.channels = 4;
    img.mipmaps = true;
    img.pixels.resize((size_t)n * n * 4);
    for (int y = 0; y < n; y++) {
        for (int x = 0; x < n; x++) {
            const float u = (x + 0.5f) / n;
            const float v = (y + 0.5f) / n;
            float grain = 0.0f;
            grain += (runwayNoise(u, v, 6, 11) - 0.5f) * 0.30f;
            grain += (runwayNoise(u, v, 24, 12) - 0.5f) * 0.22f;
            grain += (runwayNoise(u, v, 96, 13) - 0.5f) * 0.18f;
            grain += (latticeHash(x, y, 14) - 0.5f) * 0.20f;
            uint8_t *d = &img.pixels[((size_t)y * n + x) * 4];
            d[0] = d[1] = d[2] = (uint8_t)(std::clamp(0.90f + grain, 0.0f, 1.0f) * 255.0f);
            d[3] = 255;
        }
    }
    return img;
}

// one meter of the ground for 1/128 of the grain
constexpr float kGrainScale = 1.0f / 128.0f;

// the overlays of an area (runways or craters) as a model: a mesh for each overlay and material, drawn without depth after the terrain
class OverlayBuilder {
public:
    OverlayBuilder(RSArea *area, const VGAPalette &palette, const std::vector<AreaOverlay> &overlays, int imageBase, float uvScale, bool clearHoles);
    // high resolution: a material for each tile (too large together in an atlas), one for the flat markings with their grain
    std::shared_ptr<r4::assets::Model> buildDetailed(int hdSize);
    // all the tiles in one image
    std::shared_ptr<r4::assets::Model> buildAtlas();

private:
    static constexpr int MAX_TRIANGLES = 400;
    static constexpr int MAX_IMAGE_SIDE = 128;
    static constexpr int NOT_DRAWN = -1;

    void collectImages(int imageBase);
    int addMaterial(const std::string &name, int image, int order);
    // the cell of a triangle, 0 for a flat color, NOT_DRAWN for a detail of a plain runway
    int triangleCell(const AreaOverlayTriangles &tri) const;
    void addTriangle(r4::assets::Mesh &mesh, const AreaOverlay &overlay, const AreaOverlayTriangles &tri, int cell, const r4::Vec2 uv[3]);
    void addMesh(r4::assets::Mesh mesh, int material);
    std::shared_ptr<r4::assets::Model> finish();
    r4::assets::Image cellPicture(size_t cell) const;
    r4::assets::Image atlasPicture(const std::vector<r4::assets::Image> &cells) const;
    r4::Vec2 atlasUV(int cell, float u, float v) const;

    RSArea *area;
    const VGAPalette &palette;
    const std::vector<AreaOverlay> &overlays;
    float uvScale;
    bool clearHoles;
    bool plain;
    std::shared_ptr<r4::assets::Model> model;
    r4::assets::Node root;
    std::map<int, int> cellOf;
    std::vector<RSImage *> cellImage{nullptr};
    std::vector<int> cellColor{-1};
    // the atlas: its grid of cells, each with a border that repeats the edges of its image
    int columns{0};
    int rows{0};
    int cellSide{0};
    int border{0};
    int scale{1};
};

OverlayBuilder::OverlayBuilder(RSArea *area, const VGAPalette &palette, const std::vector<AreaOverlay> &overlays, int imageBase, float uvScale, bool clearHoles) : area(area), palette(palette), overlays(overlays), uvScale(uvScale), clearHoles(clearHoles) {
    this->plain = !clearHoles && !area->areRunwaysDetailed();
    this->model = std::make_shared<r4::assets::Model>();
    this->model->source = "overlays";
    this->root.name = "overlays";
    this->collectImages(imageBase);
}

void OverlayBuilder::collectImages(int imageBase) {
    for (const AreaOverlay &ov : this->overlays) {
        for (uint16_t j : ov.drawList) {
            if (j >= MAX_TRIANGLES || !ov.vertices) {
                continue;
            }
            int c = ov.trianles[j].color;
            if (c == PALETTE_CLEAR || this->cellOf.count(c)) {
                continue;
            }
            RSImage *src = this->area->GetImageByID(c + imageBase);
            if (!src || !src->data || !src->width || !src->height || src->width > MAX_IMAGE_SIDE || src->height > MAX_IMAGE_SIDE) {
                continue;
            }
            this->cellOf[c] = (int)this->cellImage.size();
            this->cellImage.push_back(src);
            this->cellColor.push_back(c);
        }
    }
}

int OverlayBuilder::addMaterial(const std::string &name, int image, int order) {
    r4::assets::Material m;
    m.name = name;
    m.shading = r4::assets::Shading::UNLIT;
    m.vertexColors = true;
    m.diffuse = {1, 1, 1, 1};
    m.diffuseImage = image;
    m.doubleSided = true;
    m.decal = true;
    m.alpha = r4::assets::AlphaMode::BLEND;
    m.drawOrder = order;
    this->model->materials.push_back(m);
    return (int)this->model->materials.size() - 1;
}

int OverlayBuilder::triangleCell(const AreaOverlayTriangles &tri) const {
    auto it = this->cellOf.find(tri.color);
    const int cell = tri.color != PALETTE_CLEAR && it != this->cellOf.end() ? it->second : 0;
    if (!this->plain) {
        return cell;
    }
    return cell == 0 || RSArea::isRunwayDetail(tri.color) ? NOT_DRAWN : 0;
}

void OverlayBuilder::addTriangle(r4::assets::Mesh &mesh, const AreaOverlay &overlay, const AreaOverlayTriangles &tri, int cell, const r4::Vec2 uv[3]) {
    const uint32_t color = cell == 0 ? texelColor(this->palette, (uint8_t)(tri.color & 0xff)) | 0xff000000u : 0xffffffffu;
    for (int k = 0; k < 3; k++) {
        const AoVPoints &p = overlay.vertices[tri.verticesIdx[k]];
        r4::assets::Vertex v;
        v.position = {(float)p.x, (float)p.y, (float)p.z};
        v.normal = {0.0f, 1.0f, 0.0f};
        v.uv = uv[k];
        v.color = color;
        if (this->plain) {
            float tone[4] = {
                0.0f,
                0.0f,
                0.0f,
                1.0f,
            };
            this->area->plainRunwayColor(tri.type, p.pad, tone);
            tone[3] = 1.0f;
            v.color = VGAPalette::packColor(tone);
        }
        mesh.vertices.push_back(v);
        mesh.indices.push_back((uint32_t)mesh.vertices.size() - 1);
    }
}

void OverlayBuilder::addMesh(r4::assets::Mesh mesh, int material) {
    mesh.name = "overlay";
    mesh.material = material;
    mesh.computeBounds();
    this->root.meshes.push_back((int)this->model->meshes.size());
    this->model->meshes.push_back(std::move(mesh));
}

std::shared_ptr<r4::assets::Model> OverlayBuilder::finish() {
    if (this->model->meshes.empty()) {
        return nullptr;
    }
    this->model->nodes.push_back(this->root);
    return this->model;
}

std::shared_ptr<r4::assets::Model> OverlayBuilder::buildDetailed(int hdSize) {
    this->model->images.push_back(markingGrain());
    const int flat = this->addMaterial("runway markings", (int)this->model->images.size() - 1, 2);
    std::vector<int> cellMaterial(this->cellImage.size(), flat);
    for (size_t cell = 1; cell < this->cellImage.size(); cell++) {
        this->model->images.push_back(runwayTile(*this->cellImage[cell], this->palette, this->palette.colors[this->cellColor[cell] & 0xff], std::min(hdSize, 4096)));
        const int order = RSArea::isRunwayDetail((uint16_t)this->cellColor[cell]) ? 2 : 1;
        cellMaterial[cell] = this->addMaterial(this->model->images.back().name, (int)this->model->images.size() - 1, order);
    }
    for (const AreaOverlay &ov : this->overlays) {
        if (!ov.vertices || ov.nbTriangles <= 0) {
            continue;
        }
        std::map<int, r4::assets::Mesh> meshes;
        for (uint16_t j : ov.drawList) {
            if (j >= MAX_TRIANGLES) {
                continue;
            }
            const AreaOverlayTriangles &tri = ov.trianles[j];
            const int cell = this->triangleCell(tri);
            if (cell == NOT_DRAWN) {
                continue;
            }
            r4::Vec2 uv[3];
            for (int k = 0; k < 3; k++) {
                const AoVPoints &p = ov.vertices[tri.verticesIdx[k]];
                if (cell == 0) {
                    uv[k] = {(float)p.x * kGrainScale, (float)p.z * kGrainScale};
                } else {
                    uv[k] = {(tri.uv[k].u + 0.5f) / this->cellImage[cell]->width, 1.0f - (tri.uv[k].v + 0.5f) / this->cellImage[cell]->height};
                }
            }
            this->addTriangle(meshes[cellMaterial[cell]], ov, tri, cell, uv);
        }
        for (auto &[material, mesh] : meshes) {
            this->addMesh(std::move(mesh), material);
        }
    }
    return this->finish();
}

// the image of a cell in its colors, a hole in the color of its triangle and clear; a white texel for the flat colors
r4::assets::Image OverlayBuilder::cellPicture(size_t cell) const {
    const RSImage *src = this->cellImage[cell];
    const Texel &under = this->palette.colors[this->cellColor[cell] & 0xff];
    r4::assets::Image c;
    c.width = src ? (int)src->width : 1;
    c.height = src ? (int)src->height : 1;
    c.channels = 4;
    c.clampS = c.clampT = true;
    c.pixels.assign((size_t)c.width * c.height * 4, 255);
    if (!src) {
        return c;
    }
    for (int y = 0; y < c.height; y++) {
        for (int x = 0; x < c.width; x++) {
            const Texel &t = this->palette.colors[src->data[(size_t)y * c.width + x]];
            const Texel &o = t.a ? t : under;
            uint8_t *d = &c.pixels[((size_t)y * c.width + x) * 4];
            d[0] = o.r;
            d[1] = o.g;
            d[2] = o.b;
            d[3] = t.a ? 255 : 0;
        }
    }
    return this->scale > 1 ? upscaled(c, textureQuality().upscale) : c;
}

// the cells in a grid, the rows of R4nkine from the bottom
r4::assets::Image OverlayBuilder::atlasPicture(const std::vector<r4::assets::Image> &cells) const {
    r4::assets::Image atlas;
    atlas.name = "overlay atlas";
    atlas.width = this->columns * this->cellSide;
    atlas.height = this->rows * this->cellSide;
    atlas.channels = 4;
    atlas.mipmaps = textureQuality().mipmaps;
    atlas.clampS = atlas.clampT = true;
    atlas.pixels.assign((size_t)atlas.width * atlas.height * 4, 255);
    for (size_t cell = 0; cell < cells.size(); cell++) {
        const int x0 = (int)(cell % this->columns) * this->cellSide;
        const int y0 = (int)(cell / this->columns) * this->cellSide;
        const r4::assets::Image &c = cells[cell];
        for (int y = 0; y < this->cellSide; y++) {
            const int sy = std::clamp(y - this->border, 0, c.height - 1);
            for (int x = 0; x < this->cellSide; x++) {
                const int sx = std::clamp(x - this->border, 0, c.width - 1);
                std::memcpy(&atlas.pixels[((size_t)(atlas.height - 1 - y0 - y) * atlas.width + x0 + x) * 4], &c.pixels[((size_t)sy * c.width + sx) * 4], 4);
            }
        }
    }
    return atlas;
}

// u and v in texels of the image of the game, from its top left
r4::Vec2 OverlayBuilder::atlasUV(int cell, float u, float v) const {
    const float px = (cell % this->columns) * this->cellSide + this->border + u * this->scale;
    const float py = (cell / this->columns) * this->cellSide + this->border + v * this->scale;
    return r4::Vec2{px / (float)(this->columns * this->cellSide), 1 - py / (float)(this->rows * this->cellSide)};
}

std::shared_ptr<r4::assets::Model> OverlayBuilder::buildAtlas() {
    const TextureQuality &quality = textureQuality();
    this->scale = r4::assets::upscaleFactor(quality.upscale);
    this->border = quality.mipmaps ? 8 : 2;
    this->cellSide = MAX_IMAGE_SIDE * this->scale + 2 * this->border;
    this->columns = (int)std::ceil(std::sqrt((double)this->cellImage.size()));
    this->rows = ((int)this->cellImage.size() + this->columns - 1) / this->columns;
    std::vector<r4::assets::Image> cells;
    for (size_t cell = 0; cell < this->cellImage.size(); cell++) {
        cells.push_back(this->cellPicture(cell));
    }
    this->model->images.push_back(this->atlasPicture(cells));
    const int material = this->addMaterial("overlays", 0, this->clearHoles ? 3 : 1);
    for (const AreaOverlay &ov : this->overlays) {
        if (!ov.vertices || ov.nbTriangles <= 0) {
            continue;
        }
        r4::assets::Mesh mesh;
        for (uint16_t j : ov.drawList) {
            if (j >= MAX_TRIANGLES) {
                continue;
            }
            const AreaOverlayTriangles &tri = ov.trianles[j];
            const int cell = this->triangleCell(tri);
            if (cell == NOT_DRAWN) {
                continue;
            }
            const RSImage *img = this->cellImage[cell];
            r4::Vec2 uv[3];
            for (int k = 0; k < 3; k++) {
                if (img == nullptr) {
                    uv[k] = this->atlasUV(0, 64, 64);
                } else if (this->clearHoles) {
                    uv[k] = this->atlasUV(cell, tri.uv[k].u / this->uvScale * img->width, tri.uv[k].v / this->uvScale * img->height);
                } else {
                    uv[k] = this->atlasUV(cell, tri.uv[k].u + 0.5f, tri.uv[k].v + 0.5f);
                }
            }
            this->addTriangle(mesh, ov, tri, cell, uv);
        }
        if (!mesh.indices.empty()) {
            this->addMesh(std::move(mesh), material);
        }
    }
    return this->finish();
}

} // namespace

std::shared_ptr<r4::assets::Model> overlayModel(RSArea *area, const VGAPalette &palette, const std::vector<AreaOverlay> &overlays, int imageBase, float uvScale, bool clearHoles, int hdSize) {
    if (!area || overlays.empty()) {
        return nullptr;
    }
    OverlayBuilder builder(area, palette, overlays, imageBase, uvScale, clearHoles);
    if (hdSize >= 128 && !clearHoles) {
        return builder.buildDetailed(hdSize);
    }
    return builder.buildAtlas();
}

r4::Mat4 mapObjectMatrix(const MapObject &object) {
    const float (*o)[3] = object.orientation;
    r4::Mat4 rotation(1.0f);
    rotation[0] = r4::Vec4(o[1][0], o[1][2], -o[1][1], 0);
    rotation[1] = r4::Vec4(o[2][0], o[2][2], -o[2][1], 0);
    rotation[2] = r4::Vec4(o[0][0], o[0][2], -o[0][1], 0);
    return r4::translate({object.position.x, object.position.y, object.position.z}) * rotation;
}

r4::Mat4 missionPartMatrix(const MISN_PART &part) {
    return r4::translate({part.position.x, part.position.y, part.position.z}) * r4::rotate(r4::radians(360.0f - (float)part.azymuth + 90.0f), {0.0f, 1.0f, 0.0f}) * r4::rotate(r4::radians((float)part.pitch), {0.0f, 0.0f, 1.0f}) * r4::rotate(r4::radians(-(float)part.roll), {1.0f, 0.0f, 0.0f});
}

int scImage(TileSet tiles, int image) {
    if (tiles == TileSet::WINGS_OF_GLORY) {
        return -1;
    }
    if (tiles == TileSet::STRIKE_COMMANDER || image == TEXTURE_NONE || image < 220) {
        return image;
    }
    return image < 226 ? -1 : image - 3;
}

bool scTerrainTypes(TileSet tiles) {
    return tiles != TileSet::WINGS_OF_GLORY;
}

bool scPalette(TileSet tiles) {
    return tiles != TileSet::WINGS_OF_GLORY;
}

bool groundHeight(RSArea *area, float x, float z, float &height) {
    if (!area || std::abs(x) >= kMapHalf || std::abs(z) >= kMapHalf) {
        return false;
    }
    const float u = (x + kMapHalf) / kCell;
    const float v = (z + kMapHalf) / kCell;
    const int gx = std::clamp((int)std::floor(u), 0, kMapSide - 2);
    const int gz = std::clamp((int)std::floor(v), 0, kMapSide - 2);
    const MapVertex *current = mapVertex(area, gx, gz);
    const MapVertex *right = mapVertex(area, gx + 1, gz);
    const MapVertex *bottomRight = mapVertex(area, gx + 1, gz + 1);
    const MapVertex *bottom = mapVertex(area, gx, gz + 1);
    if (!current || !right || !bottomRight || !bottom) {
        return false;
    }
    const float fx = std::clamp(u - gx, 0.0f, 1.0f);
    const float fz = std::clamp(v - gz, 0.0f, 1.0f);
    if (fx >= fz) {
        height = current->v.y + fx * (right->v.y - current->v.y) + fz * (bottomRight->v.y - right->v.y);
    } else {
        height = current->v.y + fz * (bottom->v.y - current->v.y) + fx * (bottomRight->v.y - bottom->v.y);
    }
    return true;
}

r4::Mat4 onGround(RSArea *area, const RSEntity *entity, const r4::Mat4 &matrix, bool flies) {
    float ground = 0;
    if (!entity || entity->vertices.empty() || !groundHeight(area, matrix[3].x, matrix[3].z, ground)) {
        return matrix;
    }
    float lowest = 0;
    bool first = true;
    for (const Point3D &v : entity->vertices) {
        float y = (matrix * r4::Vec4(v.x, v.y, v.z, 1)).y;
        if (first || y < lowest) {
            lowest = y;
            first = false;
        }
    }
    if (flies && lowest >= ground) {
        return matrix;
    }
    r4::Mat4 placed = matrix;
    placed[3].y += ground - lowest;
    return placed;
}

namespace {

// a number of 0..1 from integers: the same at each load
float hash01(uint32_t a, uint32_t b, uint32_t seed) {
    uint32_t h = a * 0x8da6b343u ^ b * 0xd8163841u ^ seed * 0xcb1ab31fu;
    h ^= h >> 13;
    h *= 0x5bd1e995u;
    h ^= h >> 15;
    return (h & 0xffffff) / (float)0x1000000;
}

// a smooth noise of 0..1 over the map: woods and clearings
float valueNoise(float x, float z, float scale, uint32_t seed) {
    float fx = x / scale;
    float fz = z / scale;
    int ix = (int)std::floor(fx);
    int iz = (int)std::floor(fz);
    float tx = fx - ix;
    float tz = fz - iz;
    tx = tx * tx * (3 - 2 * tx);
    tz = tz * tz * (3 - 2 * tz);
    const float h00 = hash01((uint32_t)ix, (uint32_t)iz, seed);
    const float h10 = hash01((uint32_t)(ix + 1), (uint32_t)iz, seed);
    const float h01 = hash01((uint32_t)ix, (uint32_t)(iz + 1), seed);
    const float h11 = hash01((uint32_t)(ix + 1), (uint32_t)(iz + 1), seed);
    const float a = h00 + (h10 - h00) * tx;
    const float b = h01 + (h11 - h01) * tx;
    return a + (b - a) * tz;
}

// a small random generator, for the trees of a triangle
struct Random {
    uint32_t state;
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state & 0xffffff) / (float)0x1000000;
    }
};

} // namespace

namespace {

// x perKm2 at the heart of a wood and between the woods
constexpr float kWoodCore = 25;
constexpr float kScattered = 0.1f;

bool green(const MapVertex *a, const MapVertex *b, const MapVertex *c) {
    int type = RSArea::highestVertex(a, b, c)->type;
    return (type == TERRAIN_GREEN || type == TERRAIN_JUNGLE) && a->type != TERRAIN_WATER && b->type != TERRAIN_WATER && c->type != TERRAIN_WATER;
}

// a triangle of the map whose image shows something on the ground: from the texels of the image to the ground
class TextureTriangle {
public:
    TextureTriangle(const MapVertex *a, const MapVertex *b, const MapVertex *c, const float (*uv)[2], float width, float height);
    // the image has no area on the triangle
    bool isFlat() const;
    // a texel as shares of the sides a b and a c
    r4::Vec2 shares(r4::Vec2 texel) const;
    static bool contains(r4::Vec2 shares, float tolerance = 0.0f);
    r4::Vec3 ground(r4::Vec2 shares) const;

private:
    r4::Vec3 corner[3];
    r4::Vec2 texel[3];
    float det;
};

TextureTriangle::TextureTriangle(const MapVertex *a, const MapVertex *b, const MapVertex *c, const float (*uv)[2], float width, float height) {
    const MapVertex *vertices[3] = {a, b, c};
    for (int k = 0; k < 3; k++) {
        this->corner[k] = {vertices[k]->v.x, vertices[k]->v.y, vertices[k]->v.z};
        this->texel[k] = {uv[k][0] * width, uv[k][1] * height};
    }
    this->det = (this->texel[1].x - this->texel[0].x) * (this->texel[2].y - this->texel[0].y) - (this->texel[2].x - this->texel[0].x) * (this->texel[1].y - this->texel[0].y);
}

bool TextureTriangle::isFlat() const {
    return std::abs(this->det) < 1e-6f;
}

r4::Vec2 TextureTriangle::shares(r4::Vec2 p) const {
    const r4::Vec2 &t0 = this->texel[0];
    const r4::Vec2 &t1 = this->texel[1];
    const r4::Vec2 &t2 = this->texel[2];
    const float s = ((p.x - t0.x) * (t2.y - t0.y) - (t2.x - t0.x) * (p.y - t0.y)) / this->det;
    const float t = ((t1.x - t0.x) * (p.y - t0.y) - (p.x - t0.x) * (t1.y - t0.y)) / this->det;
    return r4::Vec2{s, t};
}

bool TextureTriangle::contains(r4::Vec2 shares, float tolerance) {
    return shares.x >= -tolerance && shares.y >= -tolerance && shares.x + shares.y <= 1 + tolerance;
}

r4::Vec3 TextureTriangle::ground(r4::Vec2 shares) const {
    return this->corner[0] + (this->corner[1] - this->corner[0]) * shares.x + (this->corner[2] - this->corner[0]) * shares.y;
}

// the forests of an area: the chunks with some green, then the trees of a chunk
class ForestPlanter {
public:
    ForestPlanter(RSArea *area, const ForestSettings &settings);
    std::vector<ForestChunk> findChunks();
    void plantChunk(ForestChunk &chunk);

private:
    struct Triangle {
        const MapVertex *a;
        const MapVertex *b;
        const MapVertex *c;
        int image;
        uint32_t key; // its number on the map, for the random generator of its trees
        const float (*uv)[2];
    };
    struct Box {
        float x0;
        float z0;
        float x1;
        float z1;
    };

    std::vector<Triangle> chunkTriangles(int cx, int cz) const;
    bool hasTrees(const Triangle &triangle);
    const std::vector<uint32_t> &treeTexels(int id);
    void findRunways();
    bool isFree(float x, float z) const;
    Random randomOf(const Triangle &triangle) const;
    void plant(ForestChunk &chunk, r4::Vec3 position, bool jungle, float species, float turn, float size);
    void plantFromTexture(ForestChunk &chunk, const Triangle &triangle);
    void plantFromNoise(ForestChunk &chunk, const Triangle &triangle);

    RSArea *area;
    const ForestSettings &settings;
    int cells; // the side of a chunk in cells of the map
    std::vector<Box> runways;
};

ForestPlanter::ForestPlanter(RSArea *area, const ForestSettings &settings) : area(area), settings(settings) {
    this->cells = std::max(1, (int)std::lround(settings.chunk / kCell));
}

// the lower then the upper triangle of each cell of a chunk, as RSArea
std::vector<ForestPlanter::Triangle> ForestPlanter::chunkTriangles(int cx, int cz) const {
    std::vector<Triangle> triangles;
    for (int y = cz * this->cells; y < (cz + 1) * this->cells; y++) {
        for (int x = cx * this->cells; x < (cx + 1) * this->cells; x++) {
            const MapVertex *cur = mapVertex(this->area, x, y);
            const MapVertex *right = mapVertex(this->area, x + 1, y);
            const MapVertex *bottomRight = mapVertex(this->area, x + 1, y + 1);
            const MapVertex *bottom = mapVertex(this->area, x, y + 1);
            if (!cur || !right || !bottomRight || !bottom) {
                continue;
            }
            const uint32_t key = (uint32_t)(y * kMapSide + x) * 2;
            triangles.push_back({cur, bottomRight, bottom, (int)cur->lowerImageID, key, cur->lowerUV});
            triangles.push_back({cur, right, bottomRight, (int)cur->upperImageID, key + 1, cur->upperUV});
        }
    }
    return triangles;
}

// dark green texels whose neighbors vary; none when they are too few
const std::vector<uint32_t> &ForestPlanter::treeTexels(int id) {
    const ForestSettings &st = this->settings;
    static const std::vector<uint32_t> none;
    const int sc = scImage(st.tiles, id);
    if (id == TEXTURE_NONE || !st.palette || st.notWoods.count(sc) || st.bare.count(sc)) {
        return none;
    }
    auto &cache = *st.treeTexels;
    auto it = cache.find(id);
    if (it != cache.end()) {
        return it->second;
    }
    std::vector<uint32_t> &out = cache[id];
    RSImage *img = this->area->GetImageByID(id);
    if (!img || !img->data || !img->width || !img->height) {
        return out;
    }
    const int w = (int)img->width;
    const int h = (int)img->height;
    size_t visible = 0;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint8_t k = img->data[(size_t)y * w + x];
            if (k == PALETTE_CLEAR) {
                continue;
            }
            visible++;
            const Texel &t = st.palette->colors[k];
            if (t.g < t.r + 6 || t.g < t.b + 6 || t.luminance() > 78) {
                continue;
            }
            int lo = 255;
            int hi = 0;
            for (int yy = std::max(0, y - 1); yy <= std::min(h - 1, y + 1); yy++) {
                for (int xx = std::max(0, x - 1); xx <= std::min(w - 1, x + 1); xx++) {
                    if (img->data[(size_t)yy * w + xx] != PALETTE_CLEAR) {
                        const int l = st.palette->colors[img->data[(size_t)yy * w + xx]].luminance();
                        lo = std::min(lo, l);
                        hi = std::max(hi, l);
                    }
                }
            }
            if (hi - lo >= 10) {
                out.push_back((uint32_t)(y * w + x));
            }
        }
    }
    if (out.size() < st.minTreeShare * visible) {
        out.clear();
    }
    return out;
}

bool ForestPlanter::hasTrees(const Triangle &triangle) {
    if (this->settings.mode == ForestMode::TEXTURES) {
        return !this->treeTexels(triangle.image).empty();
    }
    return green(triangle.a, triangle.b, triangle.c);
}

std::vector<ForestChunk> ForestPlanter::findChunks() {
    std::vector<ForestChunk> chunks;
    const int perSide = (kMapSide - 1 + this->cells - 1) / this->cells;
    const float half = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    for (int cz = 0; cz < perSide; cz++) {
        for (int cx = 0; cx < perSide; cx++) {
            bool any = false;
            float low = 1e30f;
            float high = -1e30f;
            for (const Triangle &triangle : this->chunkTriangles(cx, cz)) {
                if (!this->hasTrees(triangle)) {
                    continue;
                }
                any = true;
                for (const MapVertex *v : {triangle.a, triangle.b, triangle.c}) {
                    low = std::min(low, v->v.y);
                    high = std::max(high, v->v.y);
                }
            }
            if (!any) {
                continue;
            }
            ForestChunk chunk;
            chunk.cx = cx;
            chunk.cz = cz;
            float side = this->cells * kCell;
            float trees = 40 * this->settings.treeScale;
            chunk.center = {-half + (cx + 0.5f) * side, (low + high + trees) / 2, -half + (cz + 0.5f) * side};
            float dy = (high + trees - low) / 2;
            chunk.radius = std::sqrt(side * side / 2 + dy * dy);
            chunks.push_back(chunk);
        }
    }
    return chunks;
}

// the runways with a margin: no tree on them
void ForestPlanter::findRunways() {
    this->runways.clear();
    for (const AreaOverlay &ov : this->area->objectOverlay) {
        if (ov.verticesVec.empty()) {
            continue;
        }
        Box b{1e30f, 1e30f, -1e30f, -1e30f};
        for (const AoVPoints &p : ov.verticesVec) {
            b.x0 = std::min(b.x0, (float)p.x);
            b.x1 = std::max(b.x1, (float)p.x);
            b.z0 = std::min(b.z0, (float)p.z);
            b.z1 = std::max(b.z1, (float)p.z);
        }
        const float margin = 300;
        this->runways.push_back({b.x0 - margin, b.z0 - margin, b.x1 + margin, b.z1 + margin});
    }
}

bool ForestPlanter::isFree(float x, float z) const {
    for (const Box &b : this->runways) {
        if (x > b.x0 && x < b.x1 && z > b.z0 && z < b.z1) {
            return false;
        }
    }
    for (const r4::Vec3 &k : this->settings.keepOut) {
        if ((x - k.x) * (x - k.x) + (z - k.y) * (z - k.y) < k.z * k.z) {
            return false;
        }
    }
    return true;
}

Random ForestPlanter::randomOf(const Triangle &triangle) const {
    return Random{triangle.key * 2654435761u + this->settings.seed * 97u + 1};
}

void ForestPlanter::plant(ForestChunk &chunk, r4::Vec3 position, bool jungle, float species, float turn, float size) {
    float conifers = jungle ? 0.1f : 0.35f + std::clamp((position.y - 500) / 3000, 0.0f, 0.5f);
    int sp = species < conifers ? (jungle ? TREE_JUNGLE_CONIFER : TREE_CONIFER) : (jungle ? TREE_JUNGLE_BROADLEAF : TREE_BROADLEAF);
    r4::scene::Placement t;
    t.position = position;
    t.heading = turn * 6.2831853f;
    t.scale = (0.7f + size * 0.6f) * this->settings.treeScale;
    t.scaleUp = t.scale * (0.85f + species * 0.3f);
    chunk.trees[sp].push_back(t);
}

// TEXTURES: a tree on some of the tree texels that the triangle shows
void ForestPlanter::plantFromTexture(ForestChunk &chunk, const Triangle &triangle) {
    const std::vector<uint32_t> &texels = this->treeTexels(triangle.image);
    if (texels.empty()) {
        return;
    }
    RSImage *img = this->area->GetImageByID(triangle.image);
    const float w = (float)img->width;
    const float h = (float)img->height;
    const TextureTriangle texture(triangle.a, triangle.b, triangle.c, triangle.uv, w, h);
    if (texture.isFlat()) {
        return;
    }
    const bool jungle = RSArea::highestVertex(triangle.a, triangle.b, triangle.c)->type == TERRAIN_JUNGLE;
    const float chance = (kCell / w) * (kCell / h) / this->settings.areaPerTree * this->settings.density;
    Random rnd = this->randomOf(triangle);
    for (uint32_t texel : texels) {
        r4::Vec2 tex{(float)(texel % (uint32_t)w) + rnd.next(), (float)(texel / (uint32_t)w) + rnd.next()};
        float keep = rnd.next();
        float species = rnd.next();
        float turn = rnd.next();
        float size = rnd.next();
        if (keep >= chance) {
            continue;
        }
        const r4::Vec2 shares = texture.shares(tex);
        if (!TextureTriangle::contains(shares)) {
            continue;
        }
        const r4::Vec3 p = texture.ground(shares);
        if (this->isFree(p.x, p.z)) {
            this->plant(chunk, p, jungle, species, turn, size);
        }
    }
}

// NOISE: trees at random on the green triangles, in the woods of the noise or as many as their image says
void ForestPlanter::plantFromNoise(ForestChunk &chunk, const Triangle &triangle) {
    const ForestSettings &st = this->settings;
    const int sc = scImage(st.tiles, triangle.image);
    if (!green(triangle.a, triangle.b, triangle.c) || st.bare.count(sc)) {
        return;
    }
    const bool jungle = RSArea::highestVertex(triangle.a, triangle.b, triangle.c)->type == TERRAIN_JUNGLE;
    auto it = st.images.find(sc);
    bool woodImage = triangle.image != TEXTURE_NONE && it != st.images.end();
    r4::Vec3 pa{triangle.a->v.x, triangle.a->v.y, triangle.a->v.z};
    r4::Vec3 pb{triangle.b->v.x, triangle.b->v.y, triangle.b->v.z};
    r4::Vec3 pc{triangle.c->v.x, triangle.c->v.y, triangle.c->v.z};
    float areaKm2 = 0.5f * std::abs((pb.x - pa.x) * (pc.z - pa.z) - (pc.x - pa.x) * (pb.z - pa.z)) / 1e6f;
    Random rnd = this->randomOf(triangle);
    float top = (woodImage ? it->second : st.perKm2 * kWoodCore) * st.density * (jungle ? st.jungleDensity : 1.0f);
    float expected = top * areaKm2;
    int n = (int)expected + (rnd.next() < expected - (int)expected ? 1 : 0);
    for (int i = 0; i < n; i++) {
        float u = rnd.next();
        float v = rnd.next();
        if (u + v > 1) {
            u = 1 - u;
            v = 1 - v;
        }
        r4::Vec3 p = pa + (pb - pa) * u + (pc - pa) * v;
        float keep = rnd.next();
        float species = rnd.next();
        float turn = rnd.next();
        float size = rnd.next();
        if (!woodImage) {
            float wood = valueNoise(p.x, p.z, 2500, st.seed) * 0.7f + valueNoise(p.x, p.z, 600, st.seed + 7) * 0.3f;
            float share = std::clamp((wood - (jungle ? 0.45f : 0.6f)) * 5.0f, 0.0f, 1.0f) + kScattered / kWoodCore;
            if (keep > share) {
                continue;
            }
        }
        if (this->isFree(p.x, p.z)) {
            this->plant(chunk, p, jungle, species, turn, size);
        }
    }
}

void ForestPlanter::plantChunk(ForestChunk &chunk) {
    this->findRunways();
    for (const Triangle &triangle : this->chunkTriangles(chunk.cx, chunk.cz)) {
        if (this->settings.mode == ForestMode::TEXTURES) {
            this->plantFromTexture(chunk, triangle);
        } else {
            this->plantFromNoise(chunk, triangle);
        }
    }
}

} // namespace

std::vector<ForestChunk> forestChunks(RSArea *area, const ForestSettings &settings) {
    if (!area) {
        return {};
    }
    return ForestPlanter(area, settings).findChunks();
}

void plantForest(RSArea *area, const ForestSettings &settings, ForestChunk &chunk) {
    for (std::vector<r4::scene::Placement> &trees : chunk.trees) {
        trees.clear();
    }
    if (!area) {
        return;
    }
    ForestPlanter(area, settings).plantChunk(chunk);
}

namespace {

// the mesh of a tree: solids of rings (radius, height) about the vertical axis, each face with its normal and its palette color
class TreeBuilder {
public:
    // no face under a solid: a tree is seen from above, the faces turned to the ground are not drawn
    void addSolid(const std::vector<std::pair<float, float>> &rings, int sides, uint32_t color, float turn = 0);

    r4::assets::Mesh mesh;

private:
    static std::vector<r4::Vec3> ring(int sides, float radius, float y, float turn);
    void addTriangle(r4::Vec3 a, r4::Vec3 b, r4::Vec3 c, r4::Vec3 center, uint32_t color);
};

std::vector<r4::Vec3> TreeBuilder::ring(int sides, float radius, float y, float turn) {
    std::vector<r4::Vec3> points;
    for (int i = 0; i < sides; i++) {
        float a = (i + turn) * 6.2831853f / sides;
        points.push_back({radius * std::cos(a), y, radius * std::sin(a)});
    }
    return points;
}

void TreeBuilder::addTriangle(r4::Vec3 a, r4::Vec3 b, r4::Vec3 c, r4::Vec3 center, uint32_t color) {
    r4::Vec3 n = r4::cross(b - a, c - a);
    if (r4::dot(n, (a + b + c) / 3.0f - center) < 0) {
        std::swap(b, c);
        n = -n;
    }
    n = r4::normalize(n);
    for (r4::Vec3 p : {a, b, c}) {
        r4::assets::Vertex v;
        v.position = p;
        v.normal = n;
        v.color = (color & 0xff) | 0xff000000u;
        this->mesh.vertices.push_back(v);
        this->mesh.indices.push_back((uint32_t)this->mesh.vertices.size() - 1);
    }
}

void TreeBuilder::addSolid(const std::vector<std::pair<float, float>> &rings, int sides, uint32_t color, float turn) {
    r4::Vec3 center{0.0f, (rings.front().second + rings.back().second) / 2.0f, 0.0f};
    for (size_t k = 0; k + 1 < rings.size(); k++) {
        std::vector<r4::Vec3> lo = ring(sides, rings[k].first, rings[k].second, turn);
        std::vector<r4::Vec3> hi = ring(sides, rings[k + 1].first, rings[k + 1].second, turn);
        for (int i = 0; i < sides; i++) {
            int j = (i + 1) % sides;
            if (rings[k].first > 0) {
                this->addTriangle(lo[i], lo[j], hi[j], center, color);
            }
            if (rings[k + 1].first > 0) {
                this->addTriangle(lo[i], hi[j], hi[i], center, color);
            }
        }
    }
}

} // namespace

std::shared_ptr<r4::assets::Model> treeModel(int species, bool simple, const VGAPalette &palette, const std::vector<PaletteRange> &ranges, Lighting lighting) {
    using namespace r4::assets;
    auto model = std::make_shared<Model>();
    const std::string name = std::string(isConifer(species) ? "conifer" : "broadleaf") + (isJungleTree(species) ? " (jungle)" : "") + (simple ? " simple" : "");
    model->images.push_back(rampImage(palette, ranges));
    Material m;
    m.name = "tree, palette ramp";
    m.shading = Shading::PALETTE_RAMP;
    m.diffuseImage = 0;
    m.rampAmbient = lighting.ambient;
    m.rampLight = lighting.light;
    model->materials.push_back(m);
    TreeBuilder builder;
    builder.mesh.name = name;
    builder.mesh.material = 0;
    const uint32_t green = isJungleTree(species) ? PALETTE_JUNGLE_RAMP : PALETTE_GREEN_RAMP;
    const uint32_t conifer = green + 13;
    const uint32_t leaves = green + 18;
    const uint32_t trunk = PALETTE_BROWN_RAMP + 10;
    // detailed: 6 + 5 + 5 triangles for a conifer (37 before), 6 + 20 for a broadleaf (55); simple: 3 (6) and 6 (8)
    if (isConifer(species)) {
        if (simple) {
            builder.addSolid({{5.5f, 2.0f}, {0.0f, 25.0f}}, 3, conifer, 0.5f);
        } else {
            builder.addSolid({{0.8f, 0.0f}, {0.6f, 5.0f}}, 3, trunk);
            builder.addSolid({{6.0f, 4.0f}, {0.0f, 17.0f}}, 5, conifer);
            builder.addSolid({{4.5f, 11.0f}, {0.0f, 25.0f}}, 5, conifer, 0.5f);
        }
    } else {
        if (simple) {
            builder.addSolid({{7.0f, 11.0f}, {0.0f, 21.0f}}, 3, leaves);
            builder.addSolid({{0.0f, 5.0f}, {7.0f, 11.0f}}, 3, leaves);
        } else {
            builder.addSolid({{0.9f, 0.0f}, {0.7f, 6.0f}}, 3, trunk);
            builder.addSolid({{0.0f, 5.5f}, {6.5f, 10.0f}, {5.5f, 16.0f}, {0.0f, 21.0f}}, 5, leaves);
        }
    }
    model->meshes.push_back(std::move(builder.mesh));
    Node root;
    root.name = name;
    root.meshes = {0};
    model->nodes.push_back(root);
    return model;
}

namespace {

// a rectangle of texels from the top left of its image, x1 and y1 included, and a height
struct Footprint {
    int x0;
    int y0;
    int x1;
    int y1;
    float height;
};

// read by hand on the images of TXMPACK; the dark towers of the downtowns higher
const std::map<int, std::vector<Footprint>> kBuildings{
    // 223-228 : the harbor (64 x 64, a triangle each half): sheds on the piers, goods
    {TEXTURE_HARBOR_A, {{16, 13, 63, 16, 16.0f}, {50, 17, 55, 39, 16.0f}, {5, 50, 38, 54, 16.0f}}},
    {TEXTURE_HARBOR_B, {{22, 3, 58, 7, 16.0f}, {8, 34, 19, 52, 12.0f}, {23, 48, 45, 53, 16.0f}}},
    {TEXTURE_HARBOR_C, {{22, 3, 56, 9, 16.0f}, {7, 15, 14, 40, 16.0f}}},
    {TEXTURE_HARBOR_D, {{15, 4, 44, 10, 16.0f}, {4, 18, 12, 38, 16.0f}, {47, 19, 58, 32, 12.0f}, {13, 53, 19, 58, 10.0f}, {48, 41, 56, 46, 10.0f}}},
    {TEXTURE_HARBOR_E, {{25, 8, 63, 15, 16.0f}, {6, 45, 46, 54, 16.0f}}},
    {TEXTURE_HARBOR_F, {{47, 9, 56, 46, 16.0f}, {9, 50, 44, 55, 16.0f}}},
    // 229 : downtown
    {TEXTURE_DOWNTOWN_A, {{5, 4, 24, 27, 140.0f}, {25, 3, 41, 12, 30.0f}, {43, 3, 57, 29, 70.0f}, {67, 3, 93, 23, 60.0f}, {5, 37, 26, 57, 160.0f}, {26, 37, 46, 57, 90.0f}, {46, 37, 58, 57, 120.0f}, {67, 34, 88, 58, 200.0f}, {98, 35, 117, 58, 80.0f}, {8, 67, 55, 91, 35.0f}, {100, 68, 122, 92, 150.0f}, {68, 82, 100, 90, 25.0f}, {35, 102, 53, 119, 60.0f}, {76, 99, 119, 121, 50.0f}}},
    // 230 : downtown, the other
    {TEXTURE_DOWNTOWN_B, {{5, 5, 27, 24, 90.0f}, {37, 4, 57, 27, 150.0f}, {5, 26, 14, 59, 40.0f}, {13, 46, 29, 58, 40.0f}, {38, 29, 57, 59, 180.0f}, {68, 8, 92, 55, 70.0f}, {104, 17, 116, 53, 110.0f}, {4, 68, 25, 94, 60.0f}, {34, 67, 59, 88, 130.0f}, {69, 68, 89, 98, 160.0f}, {69, 101, 92, 124, 100.0f}, {100, 77, 122, 119, 25.0f}, {44, 99, 60, 115, 25.0f}}},
    // 233 : a farm
    {TEXTURE_FARM, {{34, 69, 53, 82, 18.0f}, {74, 74, 80, 80, 14.0f}, {84, 86, 94, 96, 12.0f}, {17, 87, 24, 105, 12.0f}, {17, 107, 24, 117, 10.0f}, {56, 80, 61, 84, 8.0f}}},
    // 248 : a village on green, with its church
    {TEXTURE_VILLAGE_GREEN_A, {{9, 11, 32, 30, 18.0f}, {36, 34, 50, 57, 30.0f}, {51, 44, 59, 57, 12.0f}, {84, 18, 109, 46, 25.0f}, {107, 4, 114, 8, 10.0f}, {119, 28, 126, 35, 10.0f}, {3, 53, 9, 58, 10.0f}, {11, 53, 17, 58, 10.0f}, {19, 53, 25, 58, 10.0f}, {12, 69, 56, 78, 14.0f}, {47, 81, 54, 87, 10.0f}, {20, 88, 30, 97, 12.0f}, {20, 100, 30, 109, 12.0f}, {44, 89, 56, 100, 16.0f}, {44, 103, 56, 113, 16.0f}, {81, 69, 86, 79, 14.0f}, {93, 71, 107, 80, 12.0f}, {113, 71, 123, 82, 12.0f}, {69, 73, 77, 79, 10.0f}, {69, 80, 77, 85, 10.0f}, {69, 86, 77, 91, 10.0f}, {69, 98, 76, 102, 10.0f}, {69, 104, 76, 108, 10.0f}, {99, 91, 107, 100, 12.0f}, {99, 102, 107, 106, 10.0f}, {99, 108, 107, 113, 10.0f}, {69, 115, 104, 124, 14.0f}}},
    // 249 : a village on green
    {TEXTURE_VILLAGE_GREEN_B, {{33, 24, 44, 33, 12.0f}, {19, 33, 28, 43, 12.0f}, {30, 46, 40, 56, 12.0f}, {49, 35, 56, 45, 10.0f}, {50, 48, 57, 56, 10.0f}, {68, 51, 75, 56, 9.0f}, {3, 53, 9, 58, 9.0f}, {11, 53, 17, 58, 9.0f}, {19, 53, 25, 58, 9.0f}, {77, 53, 83, 58, 9.0f}, {85, 53, 91, 58, 9.0f}, {93, 53, 99, 58, 9.0f}, {101, 53, 107, 58, 9.0f}, {109, 53, 115, 58, 9.0f}, {117, 53, 123, 58, 9.0f}, {78, 69, 122, 78, 14.0f}, {113, 81, 120, 87, 10.0f}, {19, 71, 34, 82, 12.0f}, {38, 70, 44, 76, 10.0f}, {47, 70, 54, 80, 12.0f}}},
    // 250 : a village on sand
    {TEXTURE_VILLAGE_SAND_A, {{55, 31, 61, 41, 10.0f}, {26, 41, 40, 45, 8.0f}, {26, 48, 40, 53, 8.0f}, {45, 40, 51, 45, 9.0f}, {57, 47, 63, 56, 10.0f}, {43, 52, 48, 55, 8.0f}, {73, 44, 90, 49, 8.0f}, {73, 50, 90, 55, 8.0f}, {98, 50, 116, 56, 10.0f}, {22, 70, 35, 75, 8.0f}, {38, 76, 42, 92, 7.0f}, {48, 76, 52, 92, 7.0f}, {53, 89, 58, 93, 8.0f}, {62, 69, 82, 86, 12.0f}, {76, 84, 82, 95, 10.0f}, {88, 69, 95, 75, 10.0f}, {97, 69, 112, 76, 12.0f}, {97, 81, 110, 86, 8.0f}, {98, 92, 105, 98, 10.0f}, {38, 102, 45, 108, 9.0f}}},
    // 251 : a village on sand, with its silos
    {TEXTURE_VILLAGE_SAND_B, {{39, 13, 45, 26, 30.0f}, {49, 13, 56, 27, 30.0f}, {5, 25, 13, 37, 12.0f}, {70, 6, 88, 17, 10.0f}, {8, 47, 26, 57, 12.0f}, {28, 44, 41, 51, 10.0f}, {28, 52, 42, 59, 10.0f}, {43, 53, 50, 59, 9.0f}, {71, 31, 103, 56, 14.0f}, {104, 43, 111, 49, 12.0f}, {51, 42, 57, 47, 10.0f}, {9, 68, 40, 74, 10.0f}, {23, 77, 43, 84, 10.0f}, {44, 75, 51, 80, 9.0f}, {45, 81, 52, 86, 10.0f}, {86, 70, 112, 77, 10.0f}, {79, 75, 86, 81, 10.0f}, {104, 78, 125, 92, 12.0f}, {15, 90, 42, 117, 12.0f}, {44, 90, 54, 103, 10.0f}, {44, 107, 51, 112, 10.0f}, {60, 96, 95, 117, 10.0f}, {99, 98, 120, 117, 12.0f}, {61, 87, 73, 92, 9.0f}, {89, 90, 97, 96, 10.0f}, {68, 115, 75, 121, 9.0f}}},
};

constexpr int kWallTints = 4;

enum class Facade {
    OFFICES,
    HOUSES,
    INDUSTRY
};
Facade facadeOf(int image) {
    if (image == TEXTURE_DOWNTOWN_A || image == TEXTURE_DOWNTOWN_B) {
        return Facade::OFFICES;
    }
    if (image >= TEXTURE_HARBOR_A && image <= TEXTURE_HARBOR_F) {
        return Facade::INDUSTRY;
    }
    return Facade::HOUSES;
}

// the connected light grey roofs of 2 x 2 texels at least
std::vector<Footprint> housesOf(const RSImage *img, const VGAPalette &palette) {
    std::vector<Footprint> houses;
    const int w = (int)img->width;
    const int h = (int)img->height;
    std::vector<uint8_t> light((size_t)w * h);
    for (size_t i = 0; i < light.size(); i++) {
        uint8_t k = img->data[i];
        const Texel &t = palette.colors[k];
        int lo = std::min({t.r, t.g, t.b});
        int hi = std::max({t.r, t.g, t.b});
        light[i] = k != PALETTE_CLEAR && hi - lo <= 12 && t.luminance() >= 0x8c;
    }
    std::vector<int> stack;
    for (int start = 0; start < w * h; start++) {
        if (!light[start]) {
            continue;
        }
        int x0 = w;
        int y0 = h;
        int x1 = -1;
        int y1 = -1;
        int n = 0;
        stack.push_back(start);
        light[start] = 0;
        while (!stack.empty()) {
            int j = stack.back();
            stack.pop_back();
            int x = j % w;
            int y = j / w;
            x0 = std::min(x0, x);
            x1 = std::max(x1, x);
            y0 = std::min(y0, y);
            y1 = std::max(y1, y);
            n++;
            const int nx[4] = {x + 1, x - 1, x, x};
            const int ny[4] = {y, y, y + 1, y - 1};
            for (int k = 0; k < 4; k++) {
                if (nx[k] >= 0 && ny[k] >= 0 && nx[k] < w && ny[k] < h && light[(size_t)ny[k] * w + nx[k]]) {
                    light[(size_t)ny[k] * w + nx[k]] = 0;
                    stack.push_back(ny[k] * w + nx[k]);
                }
            }
        }
        if (n >= 4 && x1 - x0 >= 1 && y1 - y0 >= 1) {
            houses.push_back({x0, y0, x1, y1, 11 + hash01((uint32_t)x0, (uint32_t)y0, 3) * 5});
        }
    }
    return houses;
}

// the 1940s, an image of 8 x 8 m: 2 floors of 4 m with 2 windows each, of shutters on boards (houses) or cut in plaster (offices);
// corrugated sheet (industry)
r4::assets::Image fortiesFacadeImage(Facade kind) {
    r4::assets::Image img;
    img.name = kind == Facade::OFFICES ? "facade, offices 1940s" : kind == Facade::HOUSES ? "facade, houses 1940s" : "facade, industry 1940s";
    img.width = img.height = 16;
    img.channels = 4;
    img.pixels.resize(16 * 16 * 4);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            uint8_t *d = &img.pixels[((size_t)y * 16 + x) * 4];
            // in a quarter of 4 x 4 m: the window at 2..5 across, 2..5 up
            const int qx = x % 8;
            const int qy = y % 8;
            const bool window = qx >= 2 && qx <= 5 && qy >= 2 && qy <= 5;
            int c[3];
            switch (kind) {
            case Facade::HOUSES:
                if (window) {
                    c[0] = 40;
                    c[1] = 44;
                    c[2] = 48;
                } else if ((qx == 1 || qx == 6) && qy >= 2 && qy <= 5) {
                    c[0] = 92;
                    c[1] = 104;
                    c[2] = 80;
                } else {
                    const int seam = y % 2 == 0 ? 22 : 0;
                    c[0] = 176 - seam;
                    c[1] = 150 - seam;
                    c[2] = 112 - seam;
                }
                break;
            case Facade::OFFICES:
                if (window) {
                    c[0] = 44;
                    c[1] = 50;
                    c[2] = 56;
                } else if (qy == 1 && qx >= 1 && qx <= 6) {
                    c[0] = 222;
                    c[1] = 214;
                    c[2] = 196;
                } else {
                    c[0] = 196;
                    c[1] = 186;
                    c[2] = 166;
                }
                break;
            default:
                c[0] = x % 2 == 0 ? 104 : 126;
                c[1] = x % 2 == 0 ? 100 : 122;
                c[2] = x % 2 == 0 ? 94 : 114;
                break;
            }
            d[0] = (uint8_t)c[0];
            d[1] = (uint8_t)c[1];
            d[2] = (uint8_t)c[2];
            d[3] = 255;
        }
    }
    img.mipmaps = true;
    return img;
}

// floors of 8 x 8: rows of windows, one window by floor, or plain cladding
r4::assets::Image facadeImage(Facade kind) {
    r4::assets::Image img;
    img.name = kind == Facade::OFFICES ? "facade, offices" : kind == Facade::HOUSES ? "facade, houses" : "facade, industry";
    img.width = img.height = 16;
    img.channels = 4;
    img.pixels.resize(16 * 16 * 4);
    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {
            uint8_t *d = &img.pixels[((size_t)y * 16 + x) * 4];
            uint8_t c[3];
            switch (kind) {
            case Facade::OFFICES:
                if (y >= 5 && y <= 12 && (x % 8) >= 1 && (x % 8) <= 6) {
                    c[0] = 46;
                    c[1] = 58;
                    c[2] = 72;
                } else {
                    c[0] = 150;
                    c[1] = 150;
                    c[2] = 146;
                }
                break;
            case Facade::HOUSES:
                if (y >= 6 && y <= 11 && x >= 5 && x <= 10) {
                    c[0] = 46;
                    c[1] = 58;
                    c[2] = 72;
                } else {
                    c[0] = 196;
                    c[1] = 186;
                    c[2] = 160;
                }
                break;
            default:
                c[0] = c[1] = c[2] = (uint8_t)(x % 4 == 0 ? 92 : 118);
                break;
            }
            d[0] = c[0];
            d[1] = c[1];
            d[2] = c[2];
            d[3] = 255;
        }
    }
    img.mipmaps = true;
    return img;
}

// the buildings of the cities of an area: a mesh for each cell and material, the roofs with the texture of the map
class CityBuilder {
public:
    CityBuilder(RSArea *area, const VGAPalette &palette, Lighting lighting, const std::vector<r4::Vec3> &keepOut, TileSet tiles);
    std::shared_ptr<r4::assets::Model> build();
    size_t buildingCount() const {
        return this->count;
    }

private:
    // an image that shows buildings: the material of its roofs (-1: not in the data), its footprints and its size in texels
    struct Built {
        int roofs = -1;
        std::vector<Footprint> footprints;
        float w = 0;
        float h = 0;
        Facade facade = Facade::HOUSES;
    };
    struct Building {
        r4::Vec2 corner[4]; // x and z on the ground
        r4::Vec2 middle;
        r4::Vec3 roof[4];
        r4::Vec3 foot[4];
        r4::Vec2 roofUV[4];
        float rise = 0; // the height of the ridge over the eaves, 0 for a flat roof
        int roofMaterial = -1;
        int wallMaterial = -1;
    };

    int addMaterial(const std::string &name, int image, r4::Vec3 tint);
    void addWallMaterials();
    r4::assets::Image roofImage(const RSImage &src, const std::string &name) const;
    Built *builtOf(int id);
    bool isFree(r4::Vec2 lo, r4::Vec2 hi) const;
    void addCell(int x, int y);
    void addTriangle(const MapVertex *a, const MapVertex *b, const MapVertex *c, int image, const float (*uv)[2], uint32_t seed);
    void addBuilding(const Built &built, const Footprint &footprint, const TextureTriangle &triangle, uint32_t seed, uint32_t number);
    float buildingHeight(float height, Facade facade, float pick) const;
    float roofRise(const Building &building, Facade facade) const;
    void addGableRoof(const Building &building);
    void addWalls(const Building &building);
    static void addQuad(r4::assets::Mesh &mesh, const r4::Vec3 (&p)[4], const r4::Vec2 (&uv)[4], r4::Vec3 normal);
    static r4::Vec3 outward(const Building &building, int k, int j);
    static r4::Vec3 upwardNormal(const r4::Vec3 (&p)[4]);

    RSArea *area;
    const VGAPalette &palette;
    Lighting lighting;
    const std::vector<r4::Vec3> &keepOut;
    TileSet tiles;
    bool forties;
    std::shared_ptr<r4::assets::Model> model;
    int walls[3][kWallTints];
    std::map<int, Built> built;
    size_t count{0};
    // the cell being built: its meshes by material, and its footprints already built (image, number)
    std::map<int, r4::assets::Mesh> meshes;
    std::set<std::pair<int, size_t>> placed;
};

CityBuilder::CityBuilder(RSArea *area, const VGAPalette &palette, Lighting lighting, const std::vector<r4::Vec3> &keepOut, TileSet tiles) : area(area), palette(palette), lighting(lighting), keepOut(keepOut), tiles(tiles) {
    this->forties = tiles == TileSet::PACIFIC_STRIKE;
    this->model = std::make_shared<r4::assets::Model>();
    this->model->source = "cities";
    r4::assets::Node root;
    root.name = "cities";
    this->model->nodes.push_back(root);
    this->addWallMaterials();
}

int CityBuilder::addMaterial(const std::string &name, int image, r4::Vec3 tint) {
    r4::assets::Material m;
    m.name = name;
    m.shading = r4::assets::Shading::PALETTE_RAMP;
    m.rampTextured = true;
    m.rampAmbient = this->lighting.ambient;
    m.rampLight = this->lighting.light;
    m.diffuseImage = image;
    m.diffuse = {tint, 1};
    this->model->materials.push_back(m);
    return (int)this->model->materials.size() - 1;
}

void CityBuilder::addWallMaterials() {
    // the facades in a few tints, times their texture: concrete, stone, glass, plaster, ochre, brick, rust
    const r4::Vec3 tints[3][kWallTints] = {
        {{1.0f, 1.0f, 1.0f}, {1.3f, 1.22f, 1.08f}, {0.85f, 0.97f, 1.2f}, {1.35f, 1.32f, 1.28f}},
        {{1.0f, 1.0f, 1.0f}, {1.4f, 1.22f, 0.95f}, {1.35f, 1.35f, 1.32f}, {1.25f, 0.98f, 0.85f}},
        {{1.0f, 1.0f, 1.0f}, {1.15f, 1.1f, 1.0f}, {0.9f, 0.97f, 1.08f}, {1.22f, 0.98f, 0.8f}},
    };
    for (Facade f : {Facade::OFFICES, Facade::HOUSES, Facade::INDUSTRY}) {
        this->model->images.push_back(this->forties ? fortiesFacadeImage(f) : facadeImage(f));
        for (int t = 0; t < kWallTints; t++) {
            this->walls[(int)f][t] = this->addMaterial(this->model->images.back().name + " " + std::to_string(t), (int)this->model->images.size() - 1, tints[(int)f][t]);
        }
    }
}

// an image of the map as the texture of the roofs, the rows of R4nkine from the bottom
r4::assets::Image CityBuilder::roofImage(const RSImage &src, const std::string &name) const {
    r4::assets::Image img;
    img.name = name;
    img.width = (int)src.width;
    img.height = (int)src.height;
    img.channels = 4;
    img.pixels.resize((size_t)img.width * img.height * 4);
    for (int y = 0; y < img.height; y++) {
        for (int x = 0; x < img.width; x++) {
            const uint32_t c = texelColor(this->palette, src.data[(size_t)y * img.width + x]) | 0xff000000u;
            std::memcpy(&img.pixels[((size_t)(img.height - 1 - y) * img.width + x) * 4], &c, 4);
        }
    }
    finishTexture(img);
    return img;
}

// the buildings that an image shows, null without any
CityBuilder::Built *CityBuilder::builtOf(int id) {
    // the footprints of the image of Strike Commander that shows the same
    const int sc = scImage(this->tiles, id);
    if (id == TEXTURE_NONE || sc < 0 || (sc != TEXTURE_HOUSES && !kBuildings.count(sc))) {
        return nullptr;
    }
    auto it = this->built.find(id);
    if (it != this->built.end()) {
        return it->second.roofs >= 0 ? &it->second : nullptr;
    }
    Built &b = this->built[id];
    RSImage *src = this->area->GetImageByID(id);
    if (!src || !src->data || !src->width || !src->height) {
        return nullptr;
    }
    const std::string name = "roofs " + std::to_string(id);
    this->model->images.push_back(this->roofImage(*src, name));
    b.roofs = this->addMaterial(name, (int)this->model->images.size() - 1, r4::Vec3(1.0f));
    b.w = (float)src->width;
    b.h = (float)src->height;
    b.facade = facadeOf(sc);
    b.footprints = sc == TEXTURE_HOUSES ? housesOf(src, this->palette) : kBuildings.at(sc);
    return &b;
}

bool CityBuilder::isFree(r4::Vec2 lo, r4::Vec2 hi) const {
    for (const r4::Vec3 &k : this->keepOut) {
        float dx = std::max({lo.x - k.x, 0.0f, k.x - hi.x});
        float dz = std::max({lo.y - k.y, 0.0f, k.y - hi.y});
        if (dx * dx + dz * dz < k.z * k.z) {
            return false;
        }
    }
    return true;
}

void CityBuilder::addQuad(r4::assets::Mesh &mesh, const r4::Vec3 (&p)[4], const r4::Vec2 (&uv)[4], r4::Vec3 normal) {
    bool flip = r4::dot(r4::cross(p[1] - p[0], p[2] - p[0]), normal) < 0;
    uint32_t base = (uint32_t)mesh.vertices.size();
    for (int k = 0; k < 4; k++) {
        r4::assets::Vertex v;
        v.position = p[k];
        v.normal = normal;
        v.uv = uv[k];
        v.color = 0xffffffffu;
        mesh.vertices.push_back(v);
    }
    const uint32_t order[2][6] = {{0, 1, 2, 0, 2, 3}, {0, 2, 1, 0, 3, 2}};
    for (uint32_t i : order[flip ? 1 : 0]) {
        mesh.indices.push_back(base + i);
    }
}

// the normal of the side from the corner k to the corner j, out of the building
r4::Vec3 CityBuilder::outward(const Building &building, int k, int j) {
    const r4::Vec2(&c)[4] = building.corner;
    r4::Vec2 e = c[j] - c[k];
    r4::Vec2 out{e.y, -e.x};
    if (r4::dot(out, (c[k] + c[j]) * 0.5f - building.middle) < 0) {
        out = -out;
    }
    return r4::normalize(r4::Vec3{out.x, 0, out.y});
}

r4::Vec3 CityBuilder::upwardNormal(const r4::Vec3 (&p)[4]) {
    r4::Vec3 n = r4::normalize(r4::cross(p[1] - p[0], p[2] - p[0]));
    return n.y < 0 ? -n : n;
}

// the height of a footprint, varied by pick (0..1); the 1940s: offices of 2 to 6 floors of 4 m, low sheds, houses of 1 or 2 floors
// (the church of a village higher)
float CityBuilder::buildingHeight(float height, Facade facade, float pick) const {
    if (this->forties) {
        if (facade == Facade::OFFICES) {
            return std::clamp(std::round(height * (0.6f + 1.3f * pick) * 0.15f / 4.0f) * 4.0f, 8.0f, 24.0f);
        }
        if (facade == Facade::INDUSTRY) {
            return height * (0.45f + 0.25f * pick);
        }
        return std::clamp(height * (0.35f + 0.2f * pick), 3.5f, height >= 25 ? 15.0f : 8.0f);
    }
    if (facade == Facade::OFFICES) {
        // whole floors of 8
        return std::max(8.0f, std::round(height * (0.6f + 1.3f * pick) / 8.0f) * 8.0f);
    }
    if (facade == Facade::INDUSTRY) {
        return height * (0.75f + 0.6f * pick);
    }
    return height * (0.8f + 0.5f * pick);
}

// the 1940s: a roof of two slopes but the offices
float CityBuilder::roofRise(const Building &building, Facade facade) const {
    const r4::Vec2(&c)[4] = building.corner;
    const float across = std::min(r4::length(c[1] - c[0]), r4::length(c[3] - c[0]));
    if (this->forties && facade == Facade::HOUSES) {
        return std::min(0.35f * across, 6.0f);
    }
    if (this->forties && facade == Facade::INDUSTRY) {
        return std::min(0.18f * across, 5.0f);
    }
    return 0;
}

// the ridge along the longer side: i0 i1 and i3 i2 are the eaves, i3 i0 and i1 i2 the gables
void CityBuilder::addGableRoof(const Building &building) {
    const r4::Vec2(&c)[4] = building.corner;
    const r4::Vec3(&roof)[4] = building.roof;
    const r4::Vec2(&roofUV)[4] = building.roofUV;
    const int i0 = r4::length(c[1] - c[0]) >= r4::length(c[3] - c[0]) ? 0 : 1;
    const int i1 = (i0 + 1) % 4;
    const int i2 = (i0 + 2) % 4;
    const int i3 = (i0 + 3) % 4;
    const r4::Vec3 lift{0.0f, building.rise, 0.0f};
    const r4::Vec3 ra = (roof[i0] + roof[i3]) * 0.5f + lift;
    const r4::Vec3 rb = (roof[i1] + roof[i2]) * 0.5f + lift;
    const r4::Vec2 ua = (roofUV[i0] + roofUV[i3]) * 0.5f;
    const r4::Vec2 ub = (roofUV[i1] + roofUV[i2]) * 0.5f;
    r4::assets::Mesh &roofs = this->meshes[building.roofMaterial];
    const r4::Vec3 slope0[4] = {roof[i0], roof[i1], rb, ra};
    const r4::Vec2 slope0UV[4] = {roofUV[i0], roofUV[i1], ub, ua};
    addQuad(roofs, slope0, slope0UV, upwardNormal(slope0));
    const r4::Vec3 slope1[4] = {roof[i3], roof[i2], rb, ra};
    const r4::Vec2 slope1UV[4] = {roofUV[i3], roofUV[i2], ub, ua};
    addQuad(roofs, slope1, slope1UV, upwardNormal(slope1));
    const int ends[2][2] = {{i3, i0}, {i1, i2}};
    const r4::Vec3 apex[2] = {ra, rb};
    for (int g = 0; g < 2; g++) {
        const int k = ends[g][0];
        const int j = ends[g][1];
        const float len = r4::length(c[j] - c[k]) / 8;
        const r4::Vec3 p[4] = {roof[k], roof[j], apex[g], apex[g]};
        const r4::Vec2 uv[4] = {{0.0f, 0.0f}, {len, 0.0f}, {len * 0.5f, building.rise / 8}, {len * 0.5f, building.rise / 8}};
        addQuad(this->meshes[building.wallMaterial], p, uv, outward(building, k, j));
    }
}

void CityBuilder::addWalls(const Building &building) {
    for (int k = 0; k < 4; k++) {
        const int j = (k + 1) % 4;
        const r4::Vec3 p[4] = {building.foot[k], building.foot[j], building.roof[j], building.roof[k]};
        const float len = r4::length(building.corner[j] - building.corner[k]) / 8;
        const float up = (building.roof[k].y - building.foot[k].y) / 8;
        const r4::Vec2 uv[4] = {{0.0f, -up}, {len, -up}, {len, 0.0f}, {0.0f, 0.0f}};
        addQuad(this->meshes[building.wallMaterial], p, uv, outward(building, k, j));
    }
}

// seed, number: the same footprint varies from a cell to another, the same at each load: its height and the tint of its walls
void CityBuilder::addBuilding(const Built &built, const Footprint &footprint, const TextureTriangle &triangle, uint32_t seed, uint32_t number) {
    const float u[4] = {(float)footprint.x0, (float)footprint.x1 + 1.0f, (float)footprint.x1 + 1.0f, (float)footprint.x0};
    const float v[4] = {(float)footprint.y0, (float)footprint.y0, (float)footprint.y1 + 1.0f, (float)footprint.y1 + 1.0f};
    Building building;
    r4::Vec2(&c)[4] = building.corner;
    r4::Vec2 lo{1e30f, 1e30f};
    r4::Vec2 hi{-1e30f, -1e30f};
    for (int k = 0; k < 4; k++) {
        const r4::Vec3 p = triangle.ground(triangle.shares({u[k], v[k]}));
        c[k] = {p.x, p.z};
        lo = r4::Vec2{std::min(lo.x, c[k].x), std::min(lo.y, c[k].y)};
        hi = r4::Vec2{std::max(hi.x, c[k].x), std::max(hi.y, c[k].y)};
    }
    if (!this->isFree(lo, hi)) {
        return;
    }
    float low = 1e30f;
    float high = -1e30f;
    for (int k = 0; k < 4; k++) {
        float g = this->area->getY(c[k].x, c[k].y) - 5;
        low = std::min(low, g);
        high = std::max(high, g);
    }
    const float pick = hash01(seed, number, 11);
    const float top = high + this->buildingHeight(footprint.height, built.facade, pick);
    const float bottom = low - 10;
    for (int k = 0; k < 4; k++) {
        building.roof[k] = {c[k].x, top, c[k].y};
        building.foot[k] = {c[k].x, bottom, c[k].y};
        building.roofUV[k] = {u[k] / built.w, 1 - v[k] / built.h};
    }
    building.middle = (c[0] + c[1] + c[2] + c[3]) * 0.25f;
    building.rise = this->roofRise(building, built.facade);
    building.roofMaterial = built.roofs;
    building.wallMaterial = this->walls[(int)built.facade][std::min(kWallTints - 1, (int)(hash01(seed, number, 12) * kWallTints))];
    if (building.rise > 0) {
        this->addGableRoof(building);
    } else {
        addQuad(this->meshes[building.roofMaterial], building.roof, building.roofUV, {0.0f, 1.0f, 0.0f});
    }
    this->addWalls(building);
    this->count++;
}

// the buildings whose center is on a triangle of the map
void CityBuilder::addTriangle(const MapVertex *a, const MapVertex *b, const MapVertex *c, int image, const float (*uv)[2], uint32_t seed) {
    const Built *built = this->builtOf(image);
    if (!built) {
        return;
    }
    const TextureTriangle triangle(a, b, c, uv, built->w, built->h);
    if (triangle.isFlat()) {
        return;
    }
    for (size_t i = 0; i < built->footprints.size(); i++) {
        const Footprint &f = built->footprints[i];
        const r4::Vec2 center{(f.x0 + f.x1 + 1) * 0.5f, (f.y0 + f.y1 + 1) * 0.5f};
        if (!TextureTriangle::contains(triangle.shares(center), 1e-4f) || this->placed.count({image, i})) {
            continue;
        }
        this->placed.insert({image, i});
        this->addBuilding(*built, f, triangle, seed, (uint32_t)(image * 64 + i));
    }
}

void CityBuilder::addCell(int x, int y) {
    const MapVertex *cur = mapVertex(this->area, x, y);
    const MapVertex *right = mapVertex(this->area, x + 1, y);
    const MapVertex *bottomRight = mapVertex(this->area, x + 1, y + 1);
    const MapVertex *bottom = mapVertex(this->area, x, y + 1);
    if (!cur || !right || !bottomRight || !bottom) {
        return;
    }
    this->meshes.clear();
    this->placed.clear();
    const uint32_t seed = (uint32_t)(y * kMapSide + x);
    this->addTriangle(cur, bottomRight, bottom, cur->lowerImageID, cur->lowerUV, seed);
    this->addTriangle(cur, right, bottomRight, cur->upperImageID, cur->upperUV, seed);
    if (this->meshes.empty()) {
        return;
    }
    r4::assets::Node node;
    node.name = "city " + std::to_string(x) + "," + std::to_string(y);
    for (auto &[material, mesh] : this->meshes) {
        mesh.material = material;
        mesh.name = node.name + " " + this->model->materials[material].name;
        this->model->meshes.push_back(std::move(mesh));
        node.meshes.push_back((int)this->model->meshes.size() - 1);
    }
    this->model->nodes.push_back(node);
    this->model->nodes[0].children.push_back((int)this->model->nodes.size() - 1);
}

std::shared_ptr<r4::assets::Model> CityBuilder::build() {
    for (int y = 0; y + 1 < kMapSide; y++) {
        for (int x = 0; x + 1 < kMapSide; x++) {
            this->addCell(x, y);
        }
    }
    if (this->model->nodes[0].children.empty()) {
        return nullptr;
    }
    return this->model;
}

} // namespace

std::shared_ptr<r4::assets::Model> cityModel(RSArea *area, const VGAPalette &palette, Lighting lighting, const std::vector<r4::Vec3> &keepOut, size_t *buildings, TileSet tiles) {
    if (buildings) {
        *buildings = 0;
    }
    if (!area) {
        return nullptr;
    }
    CityBuilder builder(area, palette, lighting, keepOut, tiles);
    std::shared_ptr<r4::assets::Model> model = builder.build();
    if (buildings) {
        *buildings = builder.buildingCount();
    }
    return model;
}

} // namespace r4bridge
