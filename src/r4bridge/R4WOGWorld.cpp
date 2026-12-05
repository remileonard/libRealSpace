//
//  R4WOGWorld.cpp
//  libRealSpace
//
#include "R4WOGWorld.h"
#include "R4Data.h"

#include "../realspace/RSArea.h"
#include "../realspace/RLEShape.h"
#include "../realspace/RSImage.h"
#include "../engine/precomp.h"

#include <algorithm>
#include <cmath>

namespace r4bridge {

namespace {

const int kWOGCellsPerBlock = 20;
const int kWOGMapSide = BLOCK_PER_MAP_SIDE * kWOGCellsPerBlock;
const float kWOGCell = BLOCK_WIDTH / (float)kWOGCellsPerBlock;
const uint8_t kWOGClear = 255;

struct WOGRandom {
    uint32_t state;
    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return (state & 0xffffff) / (float)0x1000000;
    }
};

float wogHash01(uint32_t x, uint32_t z, uint32_t seed) {
    uint32_t h = x * 374761393u + z * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xffffff) / (float)0x1000000;
}

// bruit lisse de 0 à 1 : les bois et les clairières
float wogNoise(float x, float z, float scale, uint32_t seed) {
    float fx = x / scale;
    float fz = z / scale;
    int ix = (int)std::floor(fx);
    int iz = (int)std::floor(fz);
    float tx = fx - ix;
    float tz = fz - iz;
    tx = tx * tx * (3 - 2 * tx);
    tz = tz * tz * (3 - 2 * tz);
    float v00 = wogHash01((uint32_t)ix, (uint32_t)iz, seed);
    float v10 = wogHash01((uint32_t)(ix + 1), (uint32_t)iz, seed);
    float v01 = wogHash01((uint32_t)ix, (uint32_t)(iz + 1), seed);
    float v11 = wogHash01((uint32_t)(ix + 1), (uint32_t)(iz + 1), seed);
    float a = v00 + (v10 - v00) * tx;
    float b = v01 + (v11 - v01) * tx;
    return a + (b - a) * tz;
}

// le sommet de la case (ligne, colonne) : la case va de v.x à v.x + 1 000 et de v.z à v.z + 1 000 (WOGArea::ParseBlocks)
const MapVertex *wogCell(RSArea *area, int row, int column) {
    if (row < 0 || column < 0 || row >= kWOGMapSide || column >= kWOGMapSide) {
        return nullptr;
    }
    AreaBlock *block = area->GetAreaBlockByCoo(0, column / kWOGCellsPerBlock, row / kWOGCellsPerBlock);
    if (block == nullptr || block->sideSize != kWOGCellsPerBlock) {
        return nullptr;
    }
    return block->GetVertice(column % kWOGCellsPerBlock, row % kWOGCellsPerBlock);
}

bool wogGreen(const MapVertex *cell, const WOGForestSettings &st) {
    return cell != nullptr && cell->type == st.greenClass && (int)cell->lowerImageID == st.greenImage;
}

int wogCellsPerChunk(const WOGForestSettings &st) {
    return std::max(1, (int)std::lround(st.chunk / kWOGCell));
}

bool wogFree(RSArea *area, const WOGForestSettings &st, float x, float z) {
    const float margin = 300.0f;
    for (const AreaOverlay &ov : area->objectOverlay) {
        if (ov.verticesVec.empty()) {
            continue;
        }
        float x0 = 1e30f;
        float z0 = 1e30f;
        float x1 = -1e30f;
        float z1 = -1e30f;
        for (const AoVPoints &p : ov.verticesVec) {
            x0 = std::min(x0, (float)p.x);
            x1 = std::max(x1, (float)p.x);
            z0 = std::min(z0, (float)p.z);
            z1 = std::max(z1, (float)p.z);
        }
        if (x > x0 - margin && x < x1 + margin && z > z0 - margin && z < z1 + margin) {
            return false;
        }
    }
    for (const r4::Vec3 &k : st.keepOut) {
        if ((x - k.x) * (x - k.x) + (z - k.y) * (z - k.y) < k.z * k.z) {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<ForestChunk> wogForestChunks(RSArea *area, const WOGForestSettings &st) {
    std::vector<ForestChunk> chunks;
    if (area == nullptr) {
        return chunks;
    }
    const int cells = wogCellsPerChunk(st);
    const int perSide = (kWOGMapSide + cells - 1) / cells;
    const float half = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    float tallest = 0.0f;
    for (int cz = 0; cz < perSide; cz++) {
        for (int cx = 0; cx < perSide; cx++) {
            bool any = false;
            for (int row = cz * cells; row < (cz + 1) * cells && !any; row++) {
                for (int column = cx * cells; column < (cx + 1) * cells && !any; column++) {
                    any = wogGreen(wogCell(area, row, column), st);
                }
            }
            if (!any) {
                continue;
            }
            ForestChunk chunk;
            chunk.cx = cx;
            chunk.cz = cz;
            float side = cells * kWOGCell;
            tallest = 30.0f;
            chunk.center = {
                -half + (cx + 0.5f) * side,
                tallest / 2,
                -half + (cz + 0.5f) * side
            };
            chunk.radius = std::sqrt(side * side / 2 + tallest * tallest / 4);
            chunks.push_back(chunk);
        }
    }
    return chunks;
}

void plantWOGForest(RSArea *area, const WOGForestSettings &st, ForestChunk &chunk) {
    for (auto &trees : chunk.trees) {
        trees.clear();
    }
    if (area == nullptr || st.typeCount <= 0) {
        return;
    }
    const int cells = wogCellsPerChunk(st);
    for (int row = chunk.cz * cells; row < (chunk.cz + 1) * cells; row++) {
        for (int column = chunk.cx * cells; column < (chunk.cx + 1) * cells; column++) {
            const MapVertex *cell = wogCell(area, row, column);
            if (!wogGreen(cell, st)) {
                continue;
            }
            WOGRandom rnd{(uint32_t)(row * kWOGMapSide + column) * 2654435761u + st.seed * 97u + 1};
            float areaKm2 = kWOGCell * kWOGCell / 1e6f;
            float expected = st.perKm2 * st.density * areaKm2;
            int count = (int)expected + (rnd.next() < expected - (int)expected ? 1 : 0);
            for (int i = 0; i < count; i++) {
                float x = cell->v.x + rnd.next() * kWOGCell;
                float z = cell->v.z + rnd.next() * kWOGCell;
                float keep = rnd.next();
                float kind = rnd.next();
                float turn = rnd.next();
                float size = rnd.next();
                float wood = wogNoise(x, z, 2500.0f, st.seed) * 0.7f + wogNoise(x, z, 600.0f, st.seed + 7) * 0.3f;
                float share = std::clamp((wood - 0.6f) * 5.0f, 0.0f, 1.0f) + 0.004f;
                if (keep > share || !wogFree(area, st, x, z)) {
                    continue;
                }
                int type = std::min(st.typeCount - 1, (int)(kind * st.typeCount));
                r4::scene::Placement placement;
                placement.position = {
                    x,
                    cell->v.y,
                    z
                };
                placement.heading = turn * 6.2831853f;
                placement.scale = 0.8f + size * 0.4f;
                placement.scaleUp = placement.scale;
                chunk.trees[type].push_back(placement);
            }
        }
    }
}

namespace {

// maisons par case selon la texture de ville (TOWNS, textures 66 à 81)
int wogHousesPerCell(int image) {
    if (image >= 66 && image <= 68) {
        return 10;
    }
    if (image == 69) {
        return 6;
    }
    if (image >= 70 && image <= 75) {
        return 30;
    }
    if (image >= 76 && image <= 81) {
        return 20;
    }
    return 0;
}

bool wogHouseFree(const std::vector<WOGHouse> &houses, const std::vector<float> &radii, const std::vector<float> &ruinedRadii, float x, float z, float radius) {
    for (const WOGHouse &house : houses) {
        float other = house.ruined ? ruinedRadii[house.model] : radii[house.model];
        float dx = house.placement.position.x - x;
        float dz = house.placement.position.z - z;
        float gap = radius + other + 5.0f;
        if (dx * dx + dz * dz < gap * gap) {
            return false;
        }
    }
    return true;
}

} // namespace

std::vector<WOGHouse> wogHouses(RSArea *area, const WOGHouseSettings &st) {
    std::vector<WOGHouse> houses;
    if (area == nullptr || st.intactRadius.empty() || st.ruinedRadius.empty()) {
        return houses;
    }
    const float margin = 40.0f;
    for (int row = 0; row < kWOGMapSide; row++) {
        for (int column = 0; column < kWOGMapSide; column++) {
            const MapVertex *cell = wogCell(area, row, column);
            if (cell == nullptr) {
                continue;
            }
            int image = (int)cell->lowerImageID;
            int wanted = (int)std::lround(wogHousesPerCell(image) * st.density);
            if (wanted <= 0) {
                continue;
            }
            bool ruined = image >= 76;
            const std::vector<float> &radii = ruined ? st.ruinedRadius : st.intactRadius;
            WOGRandom rnd{(uint32_t)(row * kWOGMapSide + column) * 2246822519u + st.seed * 131u + 7};
            std::vector<WOGHouse> cellHouses;
            for (int attempt = 0; attempt < wanted * 10 && (int)cellHouses.size() < wanted; attempt++) {
                int model = std::min((int)radii.size() - 1, (int)(rnd.next() * radii.size()));
                float radius = radii[model];
                float x = cell->v.x + margin + rnd.next() * (kWOGCell - 2 * margin);
                float z = cell->v.z + margin + rnd.next() * (kWOGCell - 2 * margin);
                int quarter = std::min(3, (int)(rnd.next() * 4));
                bool clear = true;
                for (const r4::Vec3 &k : st.keepOut) {
                    float gap = k.z + radius;
                    if ((x - k.x) * (x - k.x) + (z - k.y) * (z - k.y) < gap * gap) {
                        clear = false;
                        break;
                    }
                }
                if (!clear || !wogHouseFree(cellHouses, st.intactRadius, st.ruinedRadius, x, z, radius)) {
                    continue;
                }
                WOGHouse house;
                house.ruined = ruined;
                house.model = model;
                house.placement.position = r4::Vec3(x, cell->v.y, z);
                house.placement.heading = quarter * 1.5707963f;
                house.placement.scale = 1.0f;
                house.placement.scaleUp = 1.0f;
                cellHouses.push_back(house);
            }
            houses.insert(houses.end(), cellHouses.begin(), cellHouses.end());
        }
    }
    return houses;
}

std::vector<WOGTrenchCell> wogTrenchCells(RSArea *area) {
    std::vector<WOGTrenchCell> cells;
    if (area == nullptr) {
        return cells;
    }
    for (int row = 0; row < kWOGMapSide; row++) {
        for (int column = 0; column < kWOGMapSide; column++) {
            const MapVertex *cell = wogCell(area, row, column);
            if (cell == nullptr) {
                continue;
            }
            int image = (int)cell->lowerImageID;
            if ((image >= 148 && image <= 161) || (image >= 210 && image <= 223)) {
                WOGTrenchCell trench;
                trench.image = image;
                trench.corner = r4::Vec3(cell->v.x, cell->v.y, cell->v.z);
                cells.push_back(trench);
            }
        }
    }
    return cells;
}

namespace {

void wogAddQuad(r4::assets::Mesh &mesh, r4::Vec3 a, r4::Vec3 b, r4::Vec3 c, r4::Vec3 d, r4::Vec3 normal, uint32_t color) {
    uint32_t base = (uint32_t)mesh.vertices.size();
    r4::Vec3 corners[4];
    corners[0] = a;
    corners[1] = b;
    corners[2] = c;
    corners[3] = d;
    for (int k = 0; k < 4; k++) {
        r4::assets::Vertex v;
        v.position = corners[k];
        v.normal = normal;
        v.color = color;
        mesh.vertices.push_back(v);
    }
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 1);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 0);
    mesh.indices.push_back(base + 2);
    mesh.indices.push_back(base + 3);
}

uint32_t wogColor(const Texel &t, float shade) {
    uint32_t r = (uint32_t)std::min(255.0f, t.r * shade);
    uint32_t g = (uint32_t)std::min(255.0f, t.g * shade);
    uint32_t b = (uint32_t)std::min(255.0f, t.b * shade);
    return r | (g << 8) | (b << 16) | 0xff000000u;
}

} // namespace

std::shared_ptr<r4::assets::Model> trenchModel(RSImage *image, const VGAPalette &palette, float cellSize, float height, const std::string &name) {
    using namespace r4::assets;
    auto model = std::make_shared<Model>();
    const int w = (int)image->width;
    const int h = (int)image->height;
    std::vector<float> lum((size_t)w * h);
    for (int i = 0; i < w * h; i++) {
        const Texel &t = palette.colors[image->data[i]];
        lum[i] = (t.r + t.g + t.b) / 3.0f;
    }
    std::vector<float> sorted = lum;
    std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
    const float threshold = sorted[sorted.size() / 2] * 0.65f;
    // le tracé : pixels sombres, en morceaux d'au moins 30 pixels (8 voisins)
    std::vector<uint8_t> dark((size_t)w * h, 0);
    for (int i = 0; i < w * h; i++) {
        dark[i] = lum[i] < threshold ? 1 : 0;
    }
    std::vector<uint8_t> trench((size_t)w * h, 0);
    std::vector<uint8_t> seen((size_t)w * h, 0);
    std::vector<int> stack;
    std::vector<int> piece;
    for (int start = 0; start < w * h; start++) {
        if (!dark[start] || seen[start]) {
            continue;
        }
        piece.clear();
        stack.push_back(start);
        seen[start] = 1;
        while (!stack.empty()) {
            int i = stack.back();
            stack.pop_back();
            piece.push_back(i);
            int x = i % w;
            int y = i / w;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx;
                    int ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) {
                        continue;
                    }
                    int n = ny * w + nx;
                    if (dark[n] && !seen[n]) {
                        seen[n] = 1;
                        stack.push_back(n);
                    }
                }
            }
        }
        if (piece.size() >= 30) {
            for (int i : piece) {
                trench[i] = 1;
            }
        }
    }
    // le parapet : les pixels hors du tracé qui le touchent (8 voisins)
    std::vector<uint8_t> parapet((size_t)w * h, 0);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            if (trench[y * w + x]) {
                continue;
            }
            for (int dy = -1; dy <= 1 && !parapet[y * w + x]; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    int nx = x + dx;
                    int ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < w && ny < h && trench[ny * w + nx]) {
                        parapet[y * w + x] = 1;
                        break;
                    }
                }
            }
        }
    }
    Material m;
    m.name = name;
    m.shading = Shading::PHONG;
    m.diffuse = r4::Vec4(1.0f, 1.0f, 1.0f, 1.0f);
    m.ambient = r4::Vec3(0.55f, 0.55f, 0.55f);
    m.vertexColors = true;
    m.doubleSided = true;
    model->materials.push_back(m);
    Mesh mesh;
    mesh.name = name;
    mesh.material = 0;
    // pixels 1 à l - 2 sur la case (WOGArea::textureUV)
    const float sx = cellSize / (float)(w - 3);
    const float sz = cellSize / (float)(h - 3);
    for (int y = 1; y < h - 1; y++) {
        for (int x = 1; x < w - 1; x++) {
            if (!parapet[y * w + x]) {
                continue;
            }
            const Texel &t = palette.colors[image->data[y * w + x]];
            uint32_t top = wogColor(t, 1.1f);
            uint32_t side = wogColor(t, 0.7f);
            float x0 = (x - 1) * sx;
            float x1 = x0 + sx;
            float z0 = (y - 1) * sz;
            float z1 = z0 + sz;
            wogAddQuad(mesh, r4::Vec3(x0, height, z0), r4::Vec3(x0, height, z1), r4::Vec3(x1, height, z1), r4::Vec3(x1, height, z0), r4::Vec3(0.0f, 1.0f, 0.0f), top);
            if (!parapet[y * w + x - 1]) {
                wogAddQuad(mesh, r4::Vec3(x0, 0.0f, z0), r4::Vec3(x0, 0.0f, z1), r4::Vec3(x0, height, z1), r4::Vec3(x0, height, z0), r4::Vec3(-1.0f, 0.0f, 0.0f), side);
            }
            if (!parapet[y * w + x + 1]) {
                wogAddQuad(mesh, r4::Vec3(x1, 0.0f, z1), r4::Vec3(x1, 0.0f, z0), r4::Vec3(x1, height, z0), r4::Vec3(x1, height, z1), r4::Vec3(1.0f, 0.0f, 0.0f), side);
            }
            if (!parapet[(y - 1) * w + x]) {
                wogAddQuad(mesh, r4::Vec3(x1, 0.0f, z0), r4::Vec3(x0, 0.0f, z0), r4::Vec3(x0, height, z0), r4::Vec3(x1, height, z0), r4::Vec3(0.0f, 0.0f, -1.0f), side);
            }
            if (!parapet[(y + 1) * w + x]) {
                wogAddQuad(mesh, r4::Vec3(x0, 0.0f, z1), r4::Vec3(x1, 0.0f, z1), r4::Vec3(x1, height, z1), r4::Vec3(x0, height, z1), r4::Vec3(0.0f, 0.0f, 1.0f), side);
            }
        }
    }
    mesh.computeBounds();
    model->meshes.push_back(std::move(mesh));
    Node root;
    root.name = name;
    root.meshes = {0};
    model->nodes.push_back(root);
    return model;
}

std::shared_ptr<r4::assets::Model> imageTreeModel(RLEShape *shape, const VGAPalette &palette, float height, const std::string &name) {
    using namespace r4::assets;
    auto model = std::make_shared<Model>();
    int width = shape->GetWidth();
    int rows = shape->GetHeight();
    FrameBuffer frame(width, rows);
    frame.fillWithColor(kWOGClear);
    Point2D position;
    position.x = shape->GetLeft();
    position.y = shape->GetTop();
    shape->SetPosition(&position);
    frame.drawShape(shape);
    Image image;
    image.name = name;
    image.width = width;
    image.height = rows;
    image.channels = 4;
    image.clampS = true;
    image.clampT = true;
    image.pixels.resize((size_t)width * rows * 4);
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < width; x++) {
            uint8_t index = frame.framebuffer[(size_t)y * width + x];
            const Texel &t = palette.colors[index];
            uint8_t *p = &image.pixels[((size_t)(rows - 1 - y) * width + x) * 4];
            p[0] = t.r;
            p[1] = t.g;
            p[2] = t.b;
            p[3] = index == kWOGClear ? 0 : 255;
        }
    }
    finishTexture(image);
    model->images.push_back(std::move(image));
    Material m;
    m.name = name;
    m.shading = Shading::UNLIT;
    m.diffuse = {
        1.0f,
        1.0f,
        1.0f,
        1.0f
    };
    m.diffuseImage = 0;
    m.alpha = AlphaMode::MASK;
    m.alphaCutoff = 0.5f;
    m.doubleSided = true;
    model->materials.push_back(m);
    Mesh mesh;
    mesh.name = name;
    mesh.material = 0;
    float half = height * (float)width / (float)std::max(1, rows) / 2.0f;
    // deux plans croisés : x de -half à half, puis z de -half à half
    for (int plane = 0; plane < 2; plane++) {
        float ax = plane == 0 ? 1.0f : 0.0f;
        float az = plane == 0 ? 0.0f : 1.0f;
        uint32_t base = (uint32_t)mesh.vertices.size();
        for (int corner = 0; corner < 4; corner++) {
            float side = (corner == 0 || corner == 3) ? -1.0f : 1.0f;
            float up = corner >= 2 ? 1.0f : 0.0f;
            Vertex v;
            v.position = {
                ax * side * half,
                up * height,
                az * side * half
            };
            v.normal = {
                az,
                0.0f,
                -ax
            };
            v.uv = {
                side < 0 ? 0.0f : 1.0f,
                up
            };
            mesh.vertices.push_back(v);
        }
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 1);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 0);
        mesh.indices.push_back(base + 2);
        mesh.indices.push_back(base + 3);
    }
    mesh.computeBounds();
    model->meshes.push_back(std::move(mesh));
    Node root;
    root.name = name;
    root.meshes = {0};
    model->nodes.push_back(root);
    return model;
}

} // namespace r4bridge
