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
            chunk.radius = std::sqrt(side * side / 2 + tallest * tallest / 4) + st.groveRadiusMax;
            chunks.push_back(chunk);
        }
    }
    return chunks;
}

// des bosquets sur les cases vertes : leur nombre suit grovesPerKm2 x density et le bruit, leurs arbres sont tirés autour d'un
// centre, plus serrés au milieu, sans sortir des cases vertes
void plantWOGForest(RSArea *area, const WOGForestSettings &st, ForestChunk &chunk, WOGForestStats &stats) {
    for (auto &trees : chunk.trees) {
        trees.clear();
    }
    if (area == nullptr || st.typeCount <= 0) {
        return;
    }
    const int cells = wogCellsPerChunk(st);
    const float half = BLOCK_WIDTH * BLOCK_PER_MAP_SIDE_DIV_2;
    std::vector<r4::Vec2> grove;
    for (int row = chunk.cz * cells; row < (chunk.cz + 1) * cells; row++) {
        for (int column = chunk.cx * cells; column < (chunk.cx + 1) * cells; column++) {
            const MapVertex *cell = wogCell(area, row, column);
            if (!wogGreen(cell, st)) {
                continue;
            }
            WOGRandom rnd{(uint32_t)(row * kWOGMapSide + column) * 2654435761u + st.seed * 97u + 1};
            float cx = cell->v.x + kWOGCell / 2;
            float cz = cell->v.z + kWOGCell / 2;
            float wood = wogNoise(cx, cz, 2500.0f, st.seed) * 0.7f + wogNoise(cx, cz, 600.0f, st.seed + 7) * 0.3f;
            float woods = std::clamp((wood - 0.45f) * 3.0f, 0.0f, 1.0f);
            float expected = st.grovesPerKm2 * st.density * (kWOGCell * kWOGCell / 1e6f) * (0.2f + 1.8f * woods);
            int groves = (int)expected + (rnd.next() < expected - (int)expected ? 1 : 0);
            for (int g = 0; g < groves; g++) {
                stats.groves++;
                float gx = cell->v.x + rnd.next() * kWOGCell;
                float gz = cell->v.z + rnd.next() * kWOGCell;
                float radius = st.groveRadiusMin + rnd.next() * (st.groveRadiusMax - st.groveRadiusMin);
                int span = std::max(0, st.groveTreesMax - st.groveTreesMin);
                int count = st.groveTreesMin + std::min(span, (int)(rnd.next() * (span + 1)));
                grove.clear();
                for (int attempt = 0; attempt < count * 4 && (int)grove.size() < count; attempt++) {
                    float angle = rnd.next() * 6.2831853f;
                    float distance = radius * rnd.next();
                    float x = gx + std::cos(angle) * distance;
                    float z = gz + std::sin(angle) * distance;
                    float kind = rnd.next();
                    float turn = rnd.next();
                    float size = rnd.next();
                    stats.tried++;
                    bool apart = true;
                    for (const r4::Vec2 &other : grove) {
                        if ((other.x - x) * (other.x - x) + (other.y - z) * (other.y - z) < st.treeSpacing * st.treeSpacing) {
                            apart = false;
                            break;
                        }
                    }
                    if (!apart) {
                        continue;
                    }
                    int treeRow = (int)std::floor((z + half) / kWOGCell);
                    int treeColumn = (int)std::floor((x + half) / kWOGCell);
                    if (!wogGreen(wogCell(area, treeRow, treeColumn), st)) {
                        stats.offGreen++;
                        continue;
                    }
                    if (!wogFree(area, st, x, z)) {
                        stats.keptOut++;
                        continue;
                    }
                    int type = 0;
                    if (st.typeCount > 1 && kind >= st.firstTypeShare) {
                        float rest = (kind - st.firstTypeShare) / (1.0f - st.firstTypeShare);
                        type = 1 + std::min(st.typeCount - 2, (int)(rest * (st.typeCount - 1)));
                    }
                    r4::scene::Placement placement;
                    placement.position = r4::Vec3(x, cell->v.y, z);
                    placement.heading = turn * 6.2831853f;
                    placement.scale = 0.8f + size * 0.4f;
                    placement.scaleUp = placement.scale;
                    chunk.trees[type].push_back(placement);
                    grove.push_back(r4::Vec2(x, z));
                    stats.planted++;
                }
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

struct WOGPoint {
    float x;
    float y;
};

bool wogPixel(const std::vector<uint8_t> &mask, int w, int h, int x, int y) {
    return x >= 0 && y >= 0 && x < w && y < h && mask[(size_t)y * w + x] != 0;
}

// amincissement de Zhang-Suen : le tracé réduit à une ligne d'un pixel
void wogThin(std::vector<uint8_t> &mask, int w, int h) {
    std::vector<int> remove;
    bool changed = true;
    while (changed) {
        changed = false;
        for (int step = 0; step < 2; step++) {
            remove.clear();
            for (int y = 1; y < h - 1; y++) {
                for (int x = 1; x < w - 1; x++) {
                    if (!mask[(size_t)y * w + x]) {
                        continue;
                    }
                    int p[8];
                    p[0] = wogPixel(mask, w, h, x, y - 1);
                    p[1] = wogPixel(mask, w, h, x + 1, y - 1);
                    p[2] = wogPixel(mask, w, h, x + 1, y);
                    p[3] = wogPixel(mask, w, h, x + 1, y + 1);
                    p[4] = wogPixel(mask, w, h, x, y + 1);
                    p[5] = wogPixel(mask, w, h, x - 1, y + 1);
                    p[6] = wogPixel(mask, w, h, x - 1, y);
                    p[7] = wogPixel(mask, w, h, x - 1, y - 1);
                    int count = 0;
                    int transitions = 0;
                    for (int k = 0; k < 8; k++) {
                        count += p[k];
                        if (!p[k] && p[(k + 1) % 8]) {
                            transitions++;
                        }
                    }
                    if (count < 2 || count > 6 || transitions != 1) {
                        continue;
                    }
                    if (step == 0 && (p[0] * p[2] * p[4] != 0 || p[2] * p[4] * p[6] != 0)) {
                        continue;
                    }
                    if (step == 1 && (p[0] * p[2] * p[6] != 0 || p[0] * p[4] * p[6] != 0)) {
                        continue;
                    }
                    remove.push_back(y * w + x);
                }
            }
            for (int i : remove) {
                mask[i] = 0;
            }
            if (!remove.empty()) {
                changed = true;
            }
        }
    }
}

int wogNeighbours(const std::vector<uint8_t> &skeleton, int w, int h, int i, int *out) {
    int x = i % w;
    int y = i / w;
    int count = 0;
    for (int dy = -1; dy <= 1; dy++) {
        for (int dx = -1; dx <= 1; dx++) {
            if ((dx != 0 || dy != 0) && wogPixel(skeleton, w, h, x + dx, y + dy)) {
                out[count] = (y + dy) * w + x + dx;
                count++;
            }
        }
    }
    return count;
}

// une polyligne depuis start vers next, jusqu'à une extrémité ou un embranchement (un nœud : 1, ou 3 voisins et plus)
std::vector<int> wogWalk(const std::vector<uint8_t> &skeleton, std::vector<uint8_t> &visited, int w, int h, int start, int next) {
    std::vector<int> path;
    path.push_back(start);
    int previous = start;
    int current = next;
    int around[8];
    while (true) {
        path.push_back(current);
        int count = wogNeighbours(skeleton, w, h, current, around);
        if (count != 2 || visited[current]) {
            break;
        }
        visited[current] = 1;
        int following = around[0] == previous ? around[1] : around[0];
        previous = current;
        current = following;
        if (current == start) {
            path.push_back(current);
            break;
        }
    }
    return path;
}

// moyenne glissante (extrémités fixes), puis un point sur deux
std::vector<WOGPoint> wogSmooth(const std::vector<WOGPoint> &points) {
    std::vector<WOGPoint> current = points;
    for (int pass = 0; pass < 3; pass++) {
        std::vector<WOGPoint> next = current;
        for (size_t i = 1; i + 1 < current.size(); i++) {
            next[i].x = (current[i - 1].x + 2 * current[i].x + current[i + 1].x) / 4;
            next[i].y = (current[i - 1].y + 2 * current[i].y + current[i + 1].y) / 4;
        }
        current = next;
    }
    std::vector<WOGPoint> sparse;
    for (size_t i = 0; i < current.size(); i += 2) {
        sparse.push_back(current[i]);
    }
    if (current.size() > 1 && (current.size() - 1) % 2 != 0) {
        sparse.push_back(current.back());
    }
    return sparse;
}

// demi-largeur du tracé en un point, le long de la normale (pixels)
float wogHalfWidth(const std::vector<uint8_t> &trench, int w, int h, WOGPoint p, float nx, float ny) {
    float total = 0;
    for (int side = -1; side <= 1; side += 2) {
        float d = 0.5f;
        while (d < 5.0f && wogPixel(trench, w, h, (int)std::floor(p.x + side * nx * d + 0.5f), (int)std::floor(p.y + side * ny * d + 0.5f))) {
            d += 0.5f;
        }
        total += d;
    }
    return total / 2;
}

void wogAddTriangle(r4::assets::Mesh &mesh, r4::Vec3 a, r4::Vec3 b, r4::Vec3 c, uint32_t color) {
    r4::Vec3 normal = r4::cross(b - a, c - a);
    if (normal.y < 0) {
        normal = -normal;
    }
    normal = r4::normalize(normal);
    r4::Vec3 corners[3];
    corners[0] = a;
    corners[1] = b;
    corners[2] = c;
    for (int k = 0; k < 3; k++) {
        r4::assets::Vertex v;
        v.position = corners[k];
        v.normal = normal;
        v.color = color;
        mesh.vertices.push_back(v);
        mesh.indices.push_back((uint32_t)mesh.vertices.size() - 1);
    }
}

uint32_t wogRGB(float r, float g, float b, float shade) {
    uint32_t cr = (uint32_t)std::min(255.0f, r * shade);
    uint32_t cg = (uint32_t)std::min(255.0f, g * shade);
    uint32_t cb = (uint32_t)std::min(255.0f, b * shade);
    return cr | (cg << 8) | (cb << 16) | 0xff000000u;
}

} // namespace

std::shared_ptr<r4::assets::Model> trenchModel(RSImage *image, const VGAPalette &palette, float cellSize, float height, float slope, const std::string &name) {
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
    int around[8];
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
            int count = wogNeighbours(dark, w, h, i, around);
            for (int k = 0; k < count; k++) {
                if (!seen[around[k]]) {
                    seen[around[k]] = 1;
                    stack.push_back(around[k]);
                }
            }
        }
        if (piece.size() >= 30) {
            for (int i : piece) {
                trench[i] = 1;
            }
        }
    }
    // couleur de la terre : moyenne des pixels hors du tracé
    float earthR = 0;
    float earthG = 0;
    float earthB = 0;
    size_t earth = 0;
    for (int i = 0; i < w * h; i++) {
        if (!trench[i]) {
            const Texel &t = palette.colors[image->data[i]];
            earthR += t.r;
            earthG += t.g;
            earthB += t.b;
            earth++;
        }
    }
    if (earth > 0) {
        earthR /= earth;
        earthG /= earth;
        earthB /= earth;
    }
    const uint32_t crest = wogRGB(earthR, earthG, earthB, 1.05f);
    const uint32_t inner = wogRGB(earthR, earthG, earthB, 0.55f);
    // ligne médiane et polylignes
    std::vector<uint8_t> skeleton = trench;
    wogThin(skeleton, w, h);
    std::vector<uint8_t> visited((size_t)w * h, 0);
    std::vector<std::vector<int>> paths;
    for (int i = 0; i < w * h; i++) {
        if (!skeleton[i] || wogNeighbours(skeleton, w, h, i, around) == 2) {
            continue;
        }
        int count = wogNeighbours(skeleton, w, h, i, around);
        for (int k = 0; k < count; k++) {
            if (!visited[around[k]]) {
                paths.push_back(wogWalk(skeleton, visited, w, h, i, around[k]));
            }
        }
    }
    for (int i = 0; i < w * h; i++) {
        if (skeleton[i] && !visited[i] && wogNeighbours(skeleton, w, h, i, around) == 2) {
            visited[i] = 1;
            paths.push_back(wogWalk(skeleton, visited, w, h, i, around[0]));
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
    // pixels 1 à l - 2 sur la case (WOGArea::textureUV) : le centre du pixel t est à (t - 0,5) x pas
    const float sx = cellSize / (float)(w - 3);
    const float sz = cellSize / (float)(h - 3);
    const float innerFace = 0.6f;
    for (const std::vector<int> &path : paths) {
        if (path.size() < 3) {
            continue;
        }
        std::vector<WOGPoint> raw;
        for (int i : path) {
            WOGPoint p;
            p.x = (float)(i % w);
            p.y = (float)(i / w);
            raw.push_back(p);
        }
        std::vector<WOGPoint> points = wogSmooth(raw);
        if (points.size() < 2) {
            continue;
        }
        // une extrémité à moins de 3 pixels du bord de la case est prolongée jusqu'au bord
        for (size_t e = 0; e < points.size(); e += points.size() - 1) {
            WOGPoint &p = points[e];
            if (p.x < 4.0f) {
                p.x = 0.5f;
            } else if (p.x > w - 5.0f) {
                p.x = w - 1.5f;
            }
            if (p.y < 4.0f) {
                p.y = 0.5f;
            } else if (p.y > h - 5.0f) {
                p.y = h - 1.5f;
            }
        }
        size_t n = points.size();
        std::vector<r4::Vec3> lipA(n);
        std::vector<r4::Vec3> lipB(n);
        std::vector<r4::Vec3> footInA(n);
        std::vector<r4::Vec3> footInB(n);
        std::vector<r4::Vec3> footOutA(n);
        std::vector<r4::Vec3> footOutB(n);
        for (size_t i = 0; i < n; i++) {
            const WOGPoint &prev = points[i == 0 ? 0 : i - 1];
            const WOGPoint &next = points[i + 1 < n ? i + 1 : n - 1];
            float tx = next.x - prev.x;
            float ty = next.y - prev.y;
            float len = std::sqrt(tx * tx + ty * ty);
            if (len < 1e-4f) {
                len = 1;
            }
            float nx = -ty / len;
            float ny = tx / len;
            float halfPixels = wogHalfWidth(trench, w, h, points[i], nx, ny);
            float cx = (points[i].x - 0.5f) * sx;
            float cz = (points[i].y - 0.5f) * sz;
            float half = halfPixels * sx;
            lipA[i] = r4::Vec3(cx + nx * half, height, cz + ny * half);
            lipB[i] = r4::Vec3(cx - nx * half, height, cz - ny * half);
            footInA[i] = r4::Vec3(cx + nx * (half - innerFace), 0.0f, cz + ny * (half - innerFace));
            footInB[i] = r4::Vec3(cx - nx * (half - innerFace), 0.0f, cz - ny * (half - innerFace));
            footOutA[i] = r4::Vec3(cx + nx * (half + slope), 0.0f, cz + ny * (half + slope));
            footOutB[i] = r4::Vec3(cx - nx * (half + slope), 0.0f, cz - ny * (half + slope));
        }
        for (size_t i = 0; i + 1 < n; i++) {
            wogAddTriangle(mesh, footInA[i], lipA[i], lipA[i + 1], inner);
            wogAddTriangle(mesh, footInA[i], lipA[i + 1], footInA[i + 1], inner);
            wogAddTriangle(mesh, lipA[i], footOutA[i], footOutA[i + 1], crest);
            wogAddTriangle(mesh, lipA[i], footOutA[i + 1], lipA[i + 1], crest);
            wogAddTriangle(mesh, footInB[i], lipB[i], lipB[i + 1], inner);
            wogAddTriangle(mesh, footInB[i], lipB[i + 1], footInB[i + 1], inner);
            wogAddTriangle(mesh, lipB[i], footOutB[i], footOutB[i + 1], crest);
            wogAddTriangle(mesh, lipB[i], footOutB[i + 1], lipB[i + 1], crest);
        }
    }
    mesh.computeBounds();
    model->meshes.push_back(std::move(mesh));
    Node root;
    root.name = name;
    root.meshes.push_back(0);
    model->nodes.push_back(root);
    return model;
}

std::shared_ptr<r4::assets::Model> imageTreeModel(RLEShape *shape, const VGAPalette &palette, float height, float trunkHeightShare, float trunkWidthShare, const std::string &name) {
    using namespace r4::assets;
    auto model = std::make_shared<Model>();
    int width = shape->GetWidth();
    int rows = shape->GetHeight();
    FrameBuffer frame(width, rows);
    frame.fillWithColor(kWOGClear);
    Point2D position;
    // RLEShape::Expand copie l'image décompactée avec position pour coin haut-gauche
    position.x = 0;
    position.y = 0;
    shape->SetPosition(&position);
    frame.drawShape(shape);
    // l'image n'occupe qu'une partie du cadre de sa forme : recadrée sur ses pixels opaques, la base du feuillage au sol
    int minX = width;
    int minY = rows;
    int maxX = -1;
    int maxY = -1;
    for (int y = 0; y < rows; y++) {
        for (int x = 0; x < width; x++) {
            if (frame.framebuffer[(size_t)y * width + x] != kWOGClear) {
                minX = std::min(minX, x);
                maxX = std::max(maxX, x);
                minY = std::min(minY, y);
                maxY = std::max(maxY, y);
            }
        }
    }
    if (maxX < minX || maxY < minY) {
        minX = 0;
        minY = 0;
        maxX = 0;
        maxY = 0;
    }
    const int cropW = maxX - minX + 1;
    const int cropH = maxY - minY + 1;
    Image image;
    image.name = name;
    image.width = cropW;
    image.height = cropH;
    image.channels = 4;
    image.clampS = true;
    image.clampT = true;
    image.pixels.resize((size_t)cropW * cropH * 4);
    for (int y = 0; y < cropH; y++) {
        for (int x = 0; x < cropW; x++) {
            uint8_t index = frame.framebuffer[(size_t)(y + minY) * width + x + minX];
            const Texel &t = palette.colors[index];
            uint8_t *p = &image.pixels[((size_t)(cropH - 1 - y) * cropW + x) * 4];
            p[0] = t.r;
            p[1] = t.g;
            p[2] = t.b;
            p[3] = index == kWOGClear ? 0 : 255;
        }
    }
    size_t opaque = 0;
    for (size_t i = 3; i < image.pixels.size(); i += 4) {
        if (image.pixels[i] != 0) {
            opaque++;
        }
    }
    std::printf("imageTreeModel: %s, cadre %d x %d, image %d x %d, %zu pixels opaques, hauteur %.1f m\n", name.c_str(), width, rows, cropW, cropH, opaque, height);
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
    // un tronc (les images n'en ont pas), le feuillage remonté de 80 % du tronc pour le recouvrir
    const float trunkHeight = height * trunkHeightShare;
    const float trunkHalf = height * trunkWidthShare / 2.0f;
    const float lift = trunkHeight * 0.8f;
    float half = height * (float)cropW / (float)std::max(1, cropH) / 2.0f;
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
                lift + up * height,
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
    Material bark;
    bark.name = name + " trunk";
    bark.shading = Shading::UNLIT;
    bark.vertexColors = true;
    bark.doubleSided = true;
    model->materials.push_back(bark);
    Mesh trunk;
    trunk.name = name + " trunk";
    trunk.material = 1;
    // une colonne à quatre faces, deux faces opposées plus sombres pour le volume
    const uint32_t brown = 74u | (50u << 8) | (30u << 16) | 0xff000000u;
    const uint32_t darkBrown = 50u | (34u << 8) | (20u << 16) | 0xff000000u;
    for (int face = 0; face < 4; face++) {
        float ax = 0.0f;
        float az = 0.0f;
        float ox = 0.0f;
        float oz = 0.0f;
        if (face == 0) {
            ax = 1.0f;
            oz = trunkHalf;
        } else if (face == 1) {
            ax = -1.0f;
            oz = -trunkHalf;
        } else if (face == 2) {
            az = -1.0f;
            ox = trunkHalf;
        } else {
            az = 1.0f;
            ox = -trunkHalf;
        }
        uint32_t base = (uint32_t)trunk.vertices.size();
        for (int corner = 0; corner < 4; corner++) {
            float side = (corner == 0 || corner == 3) ? -1.0f : 1.0f;
            float up = corner >= 2 ? 1.0f : 0.0f;
            Vertex v;
            v.position = r4::Vec3(ox + ax * side * trunkHalf, up * trunkHeight, oz + az * side * trunkHalf);
            v.normal = r4::Vec3(oz / trunkHalf, 0.0f, ox / trunkHalf);
            v.color = face < 2 ? brown : darkBrown;
            trunk.vertices.push_back(v);
        }
        trunk.indices.push_back(base + 0);
        trunk.indices.push_back(base + 1);
        trunk.indices.push_back(base + 2);
        trunk.indices.push_back(base + 0);
        trunk.indices.push_back(base + 2);
        trunk.indices.push_back(base + 3);
    }
    trunk.computeBounds();
    model->meshes.push_back(std::move(trunk));
    Node root;
    root.name = name;
    root.meshes.push_back(0);
    root.meshes.push_back(1);
    model->nodes.push_back(root);
    return model;
}

} // namespace r4bridge
