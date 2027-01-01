//
//  R4Bridge.cpp
//  libRealSpace
//
//  RSEntity as r4::assets::Model.
//
#include "R4Data.h"
#include "R4Bridge.h"

#include "r4/axes.h"

#include "../realspace/RSEntity.h"
#include "../realspace/RSImage.h"
#include "../engine/Texture.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <atomic>
#include <chrono>
#include <functional>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <unordered_map>

namespace r4bridge {

namespace {

// SCRenderer::drawModel shows the next frame every 10 draws of the object: 6 a second at 60 Hz
constexpr float kAnimationFramesPerSecond = 6;

// a palette index as the color of a vertex
uint32_t paletteColor(int index) {
    return (uint32_t)(index & 0xff) | 0xff000000u;
}

// R4nkine's Z up by a turn of 90 degrees about X, which keeps the winding, or libRealSpace's Y up
r4::Vec3 toAxes(const Vector3D &v, Axes axes) {
    return axes == Axes::R4 ? r4::axes::fromYUp({v.x, v.y, v.z}) : r4::Vec3{v.x, v.y, v.z};
}

std::vector<r4::Vec3> cornerNormals(const std::vector<std::vector<r4::Vec3>> &normals, const uint16_t *ids, int count, r4::Vec3 face) {
    std::vector<r4::Vec3> corners;
    for (int k = 0; k < count; k++) {
        r4::Vec3 sum(0.0f, 0.0f, 0.0f);
        for (const r4::Vec3 &normal : normals[ids[k]]) {
            if (r4::dot(normal, face) > 0.0f) {
                sum += normal;
            }
        }
        const float length = r4::length(sum);
        corners.push_back(length > 0.0f ? sum / length : face);
    }
    return corners;
}

} // namespace

r4::assets::Image rampImage(const VGAPalette &palette, const std::vector<PaletteRange> &ranges, RampFirst first) {
    r4::assets::Image img;
    img.name = "palette ramps";
    img.width = 256;
    img.height = 32;
    img.channels = 4;
    img.clampS = img.clampT = true;
    img.pixels.resize(256 * 32 * 4);
    for (int k = 0; k < 32; k++) {
        for (int i = 0; i < 256; i++) {
            uint32_t c = palette.shade(ranges, i, k / 31.0f, first);
            std::memcpy(&img.pixels[((size_t)k * 256 + i) * 4], &c, 4);
        }
    }
    return img;
}

void bleedClearTexels(r4::assets::Image &img) {
    if (img.channels != 4 || img.width <= 0 || img.height <= 0) {
        return;
    }
    const int w = img.width;
    const int h = img.height;
    // 0 clear, 1 known, 2 in the next ring
    std::vector<uint8_t> state((size_t)w * h);
    std::vector<size_t> ring;
    for (size_t i = 0; i < state.size(); i++) {
        if (img.pixels[i * 4 + 3] != 0) {
            state[i] = 1;
            ring.push_back(i);
        }
    }
    if (ring.empty()) {
        return;
    }
    // ring by ring from the known texels: each clear texel takes the mean of its known neighbors of the rings before, once
    std::vector<size_t> next;
    while (!ring.empty()) {
        next.clear();
        for (size_t i : ring) {
            const int x = (int)(i % w);
            const int y = (int)(i / w);
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    const int nx = x + dx;
                    const int ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h) {
                        continue;
                    }
                    const size_t j = (size_t)ny * w + nx;
                    if (state[j] == 0) {
                        state[j] = 2;
                        next.push_back(j);
                    }
                }
            }
        }
        for (size_t i : next) {
            const int x = (int)(i % w);
            const int y = (int)(i / w);
            int sum[3] = {0, 0, 0};
            int n = 0;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    const int nx = x + dx;
                    const int ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= w || ny >= h || state[(size_t)ny * w + nx] != 1) {
                        continue;
                    }
                    const uint8_t *c = &img.pixels[((size_t)ny * w + nx) * 4];
                    sum[0] += c[0];
                    sum[1] += c[1];
                    sum[2] += c[2];
                    n++;
                }
            }
            uint8_t *c = &img.pixels[i * 4];
            c[0] = (uint8_t)(sum[0] / n);
            c[1] = (uint8_t)(sum[1] / n);
            c[2] = (uint8_t)(sum[2] / n);
        }
        for (size_t i : next) {
            state[i] = 1;
        }
        ring.swap(next);
    }
}

TextureQuality &textureQuality() {
    static TextureQuality quality;
    return quality;
}

uint64_t imageKey(const void *data, size_t size, uint64_t salt) {
    // FNV-1a
    uint64_t h = 14695981039346656037ull ^ salt;
    const uint8_t *bytes = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; i++) {
        h = (h ^ bytes[i]) * 1099511628211ull;
    }
    return h;
}

namespace {

std::mutex cacheLock;
ImageCacheStats cacheStats;

} // namespace

ImageCacheStats imageCacheStats() {
    std::lock_guard<std::mutex> guard(cacheLock);
    return cacheStats;
}

r4::assets::Image cachedImage(uint64_t key, const std::function<r4::assets::Image()> &make) {
    static std::unordered_map<uint64_t, r4::assets::Image> images;
    {
        std::lock_guard<std::mutex> guard(cacheLock);
        auto it = images.find(key);
        if (it != images.end()) {
            cacheStats.hits++;
            return it->second;
        }
    }
    // made out of the lock: two threads can make the same image, the first one is kept
    const auto start = std::chrono::steady_clock::now();
    r4::assets::Image made = make();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
    std::lock_guard<std::mutex> guard(cacheLock);
    cacheStats.made++;
    cacheStats.makeMs += ms;
    return images.emplace(key, std::move(made)).first->second;
}

r4::assets::Image upscaled(const r4::assets::Image &image, r4::assets::Upscale mode) {
    const uint64_t salt = (uint64_t)image.width << 40 ^ (uint64_t)image.height << 20 ^ (uint64_t)image.channels << 8 ^ (uint64_t)mode;
    return cachedImage(imageKey(image.pixels.data(), image.pixels.size(), salt), std::bind(r4::assets::upscale, std::cref(image), mode));
}

namespace {

// the work of a thread: the next index that no other thread has taken, until the last one
void runWork(std::atomic<size_t> &next, size_t count, const std::function<void(size_t)> &work) {
    for (size_t i = next++; i < count; i = next++) {
        work(i);
    }
}

r4::assets::Image bledAndUpscaled(const r4::assets::Image &image, r4::assets::Upscale mode) {
    r4::assets::Image out = image;
    bleedClearTexels(out);
    out = r4::assets::upscale(out, mode);
    bleedClearTexels(out);
    return out;
}

} // namespace

void parallelFor(size_t count, const std::function<void(size_t)> &work) {
    const size_t threads = std::min<size_t>(count, std::max(1u, std::thread::hardware_concurrency()));
    std::atomic<size_t> next{0};
    std::vector<std::thread> pool;
    for (size_t t = 1; t < threads; t++) {
        pool.emplace_back(runWork, std::ref(next), count, std::cref(work));
    }
    runWork(next, count, work);
    for (std::thread &t : pool) {
        t.join();
    }
}

void finishTexture(r4::assets::Image &img) {
    img.clampS = img.clampT = true;
    const TextureQuality &q = textureQuality();
    if (q.upscale == r4::assets::Upscale::NONE) {
        bleedClearTexels(img);
        img.mipmaps = q.mipmaps;
        return;
    }
    // the bleeding and the upscale of a texture, once in the game: the same images come back with each mission and each light
    const std::string name = img.name;
    const uint64_t salt = (uint64_t)img.width << 40 ^ (uint64_t)img.height << 20 ^ (uint64_t)img.channels << 8 ^ (uint64_t)q.upscale ^ 0xf1u << 4;
    img = cachedImage(imageKey(img.pixels.data(), img.pixels.size(), salt), std::bind(bledAndUpscaled, std::cref(img), q.upscale));
    img.name = name;
    img.clampS = img.clampT = true;
    img.mipmaps = q.mipmaps;
}

r4::Mat4 realSpaceToR4() {
    return r4::axes::fromYUpMatrix();
}

namespace {

// the model of an entity: its materials, its textures and its levels of detail
class EntityModelBuilder {
public:
    EntityModelBuilder(const RSEntity *entity, const VGAPalette &palette, const std::vector<PaletteRange> &ranges, Lighting lighting, Axes axes, std::vector<std::vector<FaceSource>> *sources);
    std::shared_ptr<r4::assets::Model> build();

private:
    // the two first images of the model
    static constexpr int RAMP_IMAGE = 0;
    static constexpr int PLAIN_IMAGE = 1;

    // a triangle or a quad of the entity
    struct Face {
        const uint16_t *ids;
        int count;
        FaceSource source;
        uint8_t property;
        bool twoSided;
    };

    // the faces of a level by material, and where they come from
    struct Level {
        std::map<int, r4::assets::Mesh> meshes;
        std::map<int, std::vector<FaceSource>> sources;
    };

    struct LevelFaces {
        float distance;
        std::vector<uint16_t> ids;
    };

    static Face triangleFace(const Triangle &triangle, uint16_t id);
    static Face quadFace(const Quads &quad, uint16_t id, bool twoSided);
    static bool isReplacedByTexture(const Face &face);
    bool hasVertices(const uint16_t *ids, int count) const;
    bool hasTexture(uint16_t texture) const;
    bool isQuadTwoSided(uint16_t id) const;
    r4::Vec3 faceNormal(uint16_t a, uint16_t b, uint16_t c) const;
    void computeNormals();

    void addImages();
    int addMaterial(const std::string &key, r4::assets::Material material);
    int colorMaterial(bool twoSided);
    int clearMaterial(bool twoSided);
    int textureMaterial(int texture, bool replaces, bool twoSided);

    void collectLevels();
    void addFace(Level &level, const Face &face, int material, uint32_t color, const UV *uvs = nullptr, float width = 1, float height = 1);
    void addColorFace(Level &level, const Face &face, int color, int clearColor);
    void addTexturedFace(Level &level, const Face &face, uint16_t texture, const UV *uvs);
    void buildLevel(size_t index);
    void addNodes();

    const RSEntity *entity;
    const VGAPalette &palette;
    const std::vector<PaletteRange> &ranges;
    Lighting lighting;
    Axes axes;
    std::vector<std::vector<FaceSource>> *sources;
    std::shared_ptr<r4::assets::Model> model;
    // the normals of the faces around each vertex
    std::vector<std::vector<r4::Vec3>> normals;
    std::map<std::string, int> materials;
    // the image of the model for each image of the entity, -1 without one
    std::vector<int> textureImage;
    std::vector<LevelFaces> levels;
    std::vector<r4::assets::Node> levelNodes;
};

EntityModelBuilder::EntityModelBuilder(const RSEntity *entity, const VGAPalette &palette, const std::vector<PaletteRange> &ranges, Lighting lighting, Axes axes, std::vector<std::vector<FaceSource>> *sources) : entity(entity), palette(palette), ranges(ranges), lighting(lighting), axes(axes), sources(sources) {
    this->model = std::make_shared<r4::assets::Model>();
    this->model->source = entity->name;
    if (this->sources != nullptr) {
        this->sources->clear();
    }
}

EntityModelBuilder::Face EntityModelBuilder::triangleFace(const Triangle &triangle, uint16_t id) {
    return {triangle.ids, 3, {false, id}, triangle.property, triangle.flags[2] == FACE_TWO_SIDED};
}

EntityModelBuilder::Face EntityModelBuilder::quadFace(const Quads &quad, uint16_t id, bool twoSided) {
    return {quad.ids, 4, {true, id}, quad.property, twoSided};
}

// the texture of the face is drawn without a color under it
bool EntityModelBuilder::isReplacedByTexture(const Face &face) {
    return face.property == FACE_TEXTURE_SOLID || face.property == FACE_TEXTURE_SOLID_ALT;
}

bool EntityModelBuilder::hasVertices(const uint16_t *ids, int count) const {
    for (int k = 0; k < count; k++) {
        if (ids[k] >= this->entity->vertices.size()) {
            return false;
        }
    }
    return true;
}

bool EntityModelBuilder::hasTexture(uint16_t texture) const {
    return texture < this->entity->images.size() && this->textureImage[texture] >= 0;
}

bool EntityModelBuilder::isQuadTwoSided(uint16_t id) const {
    for (const auto &[key, attribute] : this->entity->attrs) {
        if (attribute && attribute->id == id && attribute->type == 'Q') {
            return attribute->props2 == FACE_TWO_SIDED;
        }
    }
    return false;
}

r4::Vec3 EntityModelBuilder::faceNormal(uint16_t a, uint16_t b, uint16_t c) const {
    const r4::Vec3 pa = toAxes(this->entity->vertices[a], this->axes);
    const r4::Vec3 pb = toAxes(this->entity->vertices[b], this->axes);
    const r4::Vec3 pc = toAxes(this->entity->vertices[c], this->axes);
    return r4::normalize(r4::cross(pa - pb, pc - pb));
}

void EntityModelBuilder::computeNormals() {
    this->normals.resize(this->entity->vertices.size());
    for (const Triangle &t : this->entity->triangles) {
        if (this->hasVertices(t.ids, 3)) {
            const r4::Vec3 normal = this->faceNormal(t.ids[0], t.ids[1], t.ids[2]);
            for (int k = 0; k < 3; k++) {
                this->normals[t.ids[k]].push_back(normal);
            }
        }
    }
    for (const Quads *q : this->entity->quads) {
        if (q && this->hasVertices(q->ids, 4)) {
            const r4::Vec3 first = this->faceNormal(q->ids[0], q->ids[1], q->ids[2]);
            const r4::Vec3 second = this->faceNormal(q->ids[0], q->ids[2], q->ids[3]);
            for (int k : {0, 1, 2}) {
                this->normals[q->ids[k]].push_back(first);
            }
            for (int k : {0, 2, 3}) {
                this->normals[q->ids[k]].push_back(second);
            }
        }
    }
}

void EntityModelBuilder::addImages() {
    this->model->images.push_back(rampImage(this->palette, this->ranges));
    this->model->images.push_back(rampImage(this->palette, {}));
    this->model->images[PLAIN_IMAGE].name = "palette, no ramps";
    this->textureImage.assign(this->entity->images.size(), -1);
    for (size_t i = 0; i < this->entity->images.size(); i++) {
        const RSImage *src = this->entity->images[i];
        if (!src || !src->data || src->width == 0 || src->height == 0) {
            continue;
        }
        r4::assets::Image img;
        img.name = src->name;
        img.width = (int)src->width;
        img.height = (int)src->height * std::max<int>(1, src->nbframes);
        img.channels = 4;
        img.pixels.resize((size_t)img.width * img.height * 4);
        for (int y = 0; y < img.height; y++) {
            for (int x = 0; x < img.width; x++) {
                const uint8_t index = src->data[(size_t)y * img.width + x];
                const uint32_t c = this->palette.colors[index].rgba(index == PALETTE_CLEAR ? 0 : 255);
                std::memcpy(&img.pixels[((size_t)(img.height - 1 - y) * img.width + x) * 4], &c, 4);
            }
        }
        finishTexture(img);
        this->model->images.push_back(std::move(img));
        this->textureImage[i] = (int)this->model->images.size() - 1;
    }
}

// the material of this key, added the first time
int EntityModelBuilder::addMaterial(const std::string &key, r4::assets::Material material) {
    auto it = this->materials.find(key);
    if (it != this->materials.end()) {
        return it->second;
    }
    material.shading = r4::assets::Shading::PALETTE_RAMP;
    material.rampAmbient = this->lighting.ambient;
    material.rampLight = this->lighting.light;
    this->model->materials.push_back(material);
    const int index = (int)this->model->materials.size() - 1;
    this->materials[key] = index;
    return index;
}

int EntityModelBuilder::colorMaterial(bool twoSided) {
    r4::assets::Material m;
    m.name = twoSided ? "palette ramp, two-sided" : "palette ramp";
    m.diffuseImage = RAMP_IMAGE;
    m.doubleSided = twoSided;
    return this->addMaterial(twoSided ? "color2" : "color1", m);
}

int EntityModelBuilder::clearMaterial(bool twoSided) {
    r4::assets::Material m;
    m.name = twoSided ? "clear, two-sided" : "clear";
    m.diffuseImage = PLAIN_IMAGE;
    m.doubleSided = twoSided;
    m.alpha = r4::assets::AlphaMode::ADDITIVE;
    return this->addMaterial(twoSided ? "clear2" : "clear1", m);
}

int EntityModelBuilder::textureMaterial(int texture, bool replaces, bool twoSided) {
    const RSImage *src = this->entity->images[texture];
    r4::assets::Material m;
    m.name = std::string(src->name) + (replaces ? "" : " (decal)") + (twoSided ? ", two-sided" : "");
    m.diffuseImage = this->textureImage[texture];
    m.frames = std::max<int>(1, src->nbframes);
    m.framesPerSecond = kAnimationFramesPerSecond;
    m.rampTextured = true;
    m.alpha = r4::assets::AlphaMode::BLEND;
    m.alphaTest = 0.1f;
    m.doubleSided = twoSided;
    if (replaces) {
        m.blendDepthWrite = true;
    } else {
        m.depthEqual = true;
        m.depthWrite = false;
    }
    return this->addMaterial("tex" + std::to_string(texture) + (replaces ? "r" : "d") + (twoSided ? "2" : "1"), m);
}

// the faces of each level; an entity without levels has one, with all its triangles
void EntityModelBuilder::collectLevels() {
    for (const Lod &lod : this->entity->lods) {
        this->levels.push_back({(float)lod.dist, std::vector<uint16_t>(lod.triangleIDs, lod.triangleIDs + lod.numTriangles)});
    }
    if (!this->levels.empty()) {
        return;
    }
    LevelFaces all;
    all.distance = 0.0f;
    for (size_t i = 0; i < this->entity->triangles.size(); i++) {
        all.ids.push_back((uint16_t)i);
    }
    this->levels.push_back(all);
}

// the triangles of a face, from its smallest vertex for a quad
void EntityModelBuilder::addFace(Level &level, const Face &face, int material, uint32_t color, const UV *uvs, float width, float height) {
    const std::vector<r4::Vec3> corners = cornerNormals(this->normals, face.ids, face.count, this->faceNormal(face.ids[0], face.ids[1], face.ids[2]));
    r4::assets::Mesh &mesh = level.meshes[material];
    const int first = face.count == 4 ? (int)(std::min_element(face.ids, face.ids + face.count) - face.ids) : 0;
    for (int k = 1; k + 1 < face.count; k++) {
        level.sources[material].push_back(face.source);
        for (int turn : {0, k + 1, k}) {
            const int j = (first + turn) % face.count;
            r4::assets::Vertex v;
            v.position = toAxes(this->entity->vertices[face.ids[j]], this->axes);
            v.normal = corners[j];
            v.color = color;
            if (uvs) {
                v.uv = {uvs[j].u / width, 1 - uvs[j].v / height};
            }
            mesh.vertices.push_back(v);
            mesh.indices.push_back((uint32_t)mesh.vertices.size() - 1);
        }
    }
}

void EntityModelBuilder::addColorFace(Level &level, const Face &face, int color, int clearColor) {
    if (!this->hasVertices(face.ids, face.count)) {
        return;
    }
    if (face.property == RSEntity::SC_TRANSPARENT) {
        this->addFace(level, face, this->clearMaterial(face.twoSided), paletteColor(clearColor));
    } else if (!isReplacedByTexture(face)) {
        this->addFace(level, face, this->colorMaterial(face.twoSided), paletteColor(color));
    }
}

void EntityModelBuilder::addTexturedFace(Level &level, const Face &face, uint16_t texture, const UV *uvs) {
    if (!this->hasVertices(face.ids, face.count)) {
        return;
    }
    const RSImage *img = this->entity->images[texture];
    this->addFace(level, face, this->textureMaterial(texture, isReplacedByTexture(face), face.twoSided), 0xffffffffu, uvs, (float)img->width, (float)img->height);
}

// a level: the colors of its faces, then the textures of those that are shown
void EntityModelBuilder::buildLevel(size_t index) {
    const RSEntity *e = this->entity;
    Level level;
    std::set<uint16_t> shownTriangles;
    std::set<uint16_t> shownQuads;
    for (uint16_t id : this->levels[index].ids) {
        bool isTriangle = true;
        bool isQuad = true;
        bool quadTwoSided = false;
        uint16_t faceID = id;
        if (!e->attrs.empty()) {
            auto it = e->attrs.find(id);
            if (it == e->attrs.end() || !it->second) {
                continue;
            }
            const Attr *attribute = it->second;
            isTriangle = attribute->type == 'T';
            isQuad = attribute->type == 'Q';
            faceID = attribute->id;
            quadTwoSided = attribute->props2 == FACE_TWO_SIDED;
        }
        if (isTriangle || !isQuad) {
            shownTriangles.insert(faceID);
        }
        if (isQuad) {
            shownQuads.insert(faceID);
        }
        if (isTriangle && faceID < e->triangles.size()) {
            const Triangle &t = e->triangles[faceID];
            this->addColorFace(level, triangleFace(t, faceID), t.color, t.color - 1);
        }
        if (isQuad && faceID < e->quads.size() && e->quads[faceID]) {
            const Quads &q = *e->quads[faceID];
            this->addColorFace(level, quadFace(q, faceID, quadTwoSided), q.color - 1, q.color - 1);
        }
    }
    for (const uvxyEntry &u : e->uvs) {
        if (this->hasTexture(u.textureID) && u.triangleID < e->triangles.size() && shownTriangles.count(u.triangleID)) {
            this->addTexturedFace(level, triangleFace(e->triangles[u.triangleID], u.triangleID), u.textureID, u.uvs);
        }
    }
    for (const qmapuvxyEntry *u : e->qmapuvs) {
        if (u && this->hasTexture(u->textureID) && u->triangleID < e->quads.size() && e->quads[u->triangleID] && shownQuads.count(u->triangleID)) {
            this->addTexturedFace(level, quadFace(*e->quads[u->triangleID], u->triangleID, this->isQuadTwoSided(u->triangleID)), u->textureID, u->uvs);
        }
    }
    r4::assets::Node node;
    node.name = "LVL" + std::to_string(index);
    for (auto &[material, mesh] : level.meshes) {
        mesh.name = this->model->materials[material].name;
        mesh.material = material;
        mesh.computeBounds();
        this->model->meshes.push_back(std::move(mesh));
        if (this->sources != nullptr) {
            this->sources->push_back(level.sources[material]);
        }
        node.meshes.push_back((int)this->model->meshes.size() - 1);
    }
    this->levelNodes.push_back(node);
}

// the root, with the meshes of a single level or a LOD node over the levels
void EntityModelBuilder::addNodes() {
    r4::assets::Node root;
    root.name = this->entity->name;
    this->model->nodes.push_back(root);
    if (this->levelNodes.size() == 1) {
        this->model->nodes[0].meshes = this->levelNodes[0].meshes;
        return;
    }
    r4::assets::Node lod;
    lod.name = "levels of detail";
    lod.kind = r4::assets::NodeKind::LOD;
    for (size_t i = 0; i < this->levels.size(); i++) {
        lod.lodRanges.push_back(i == 0 ? 0.0f : this->levels[i].distance);
    }
    lod.lodRanges.push_back(1e30f);
    this->model->nodes.push_back(lod);
    this->model->nodes[0].children.push_back(1);
    for (const r4::assets::Node &node : this->levelNodes) {
        this->model->nodes.push_back(node);
        this->model->nodes[1].children.push_back((int)this->model->nodes.size() - 1);
    }
}

std::shared_ptr<r4::assets::Model> EntityModelBuilder::build() {
    this->computeNormals();
    this->addImages();
    this->collectLevels();
    for (size_t i = 0; i < this->levels.size(); i++) {
        this->buildLevel(i);
    }
    this->addNodes();
    return this->model;
}

} // namespace

std::shared_ptr<r4::assets::Model> toModel(RSEntity *e, const VGAPalette &palette, const std::vector<PaletteRange> &ranges, Lighting lighting, Axes axes, std::vector<std::vector<FaceSource>> *sources) {
    if (!e || e->vertices.empty()) {
        return nullptr;
    }
    return EntityModelBuilder(e, palette, ranges, lighting, axes, sources).build();
}

} // namespace r4bridge
