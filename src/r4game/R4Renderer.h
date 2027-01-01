//
//  R4Renderer.h
//  libRealSpace
//
//  The renderer of the game on R4nkine, without any GL call. The calls of the game are kept: the models with the model matrix of
//  the renderer, the effects as triangles, lines and points batched by state, the sky, the graphs of the scenes. A pass of the
//  renderer draws them with the camera of the game before anything that needs the frame: a change of view, the 320 x 200 screen,
//  the end of the frame.
//
#pragma once

#include "engine/SCRenderer.h"

#include "R4World.h"

#include "r4/render/renderer.h"
#include "r4/scene/node.h"

#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// the options of the section [R4nkine] of config.ini; the defaults keep the look of the game
struct R4Settings {
    bool shadows = false;
    int shadowMapSize = 2048;
    // the reach of the last cascade, in units of the game (2 = 1 m), and the maps that share it (1 to 4)
    float shadowDistance = 30000;
    int shadowCascades = 4;
    bool batchShadows = false;
    bool forests = false;
    r4bridge::ForestMode forestMode = r4bridge::ForestMode::TEXTURES;
    float forestDensity = 0.2f;
    // in km, apart from lod_scale: the detailed trees up to treeDetailKm, the simple ones up to treeKm, thinned beyond treeDetailKm
    float treeDetailKm = 1.5f;
    float treeKm = 6;
    bool buildings = true;
    r4::assets::Upscale upscale = r4::assets::Upscale::NONE;
    bool mipmaps = false;
    float anisotropy = 1;
    // the terrain lit by the sun along its ramps, its normals from the relief times terrainRelief, rather than by the light of the data
    bool sunTerrain = false;
    float terrainRelief = 4;
    // the part of their color that the unlit (the terrain of the data, the runways) lose in the shadow
    float shadowStrength = 0.5f;
    // the sun of the settings rather than the light of the objects of the game; degrees, the heading from the north towards the east
    bool sunOverride = false;
    float sunHeading = 0;
    float sunElevation = 45;
    // where the light comes from, in libRealSpace's axes
    Vector3D sunTowards(const Vector3D &game) const;
    // the light of the objects: ambient + direct x max(N.L, 0); without the keys, the one of the game (setObjectLight)
    bool lightOverride = false;
    float ambient = 0.375f;
    float direct = 0.625f;
    // the fog in km, from the eye; without the keys, the one of the game (0.40 and 0.93 x max_view_distance)
    bool fogOverride = false;
    float fogStartKm = 64;
    float fogEndKm = 149;
    bool wireframe = false;
    bool flatShading = false;
    // multiplies the distances of the LODs of the terrain, of the objects and of the trees
    float lodScale = 0.15f;
    // the levels of the terrain: by distance, or one level everywhere
    enum class TerrainLod {
        BY_DISTANCE,
        FINE,
        MEDIUM,
        COARSE
    };
    TerrainLod terrainLod = TerrainLod::BY_DISTANCE;
    bool vsync = true;
    // the models of ./assets/DATA/OBJECTS in place of those of the game, by the name of the entity (F-16DES.IFF: F-16DES.glb, .gltf, .obj...)
    bool replacementModels = false;
    // a replacement model turned, scaled to the length of the entity and moved onto it (r4bridge::fitReplacement); off: as in its file
    bool replacementFit = true;
    // the images of the models from ./assets/hdtex/<8 first characters of the name>_<width>x<height>.png ([Video] hd_textures)
    bool hdTextures = false;
    // [Video] of the enhanced games: a detail on the terrain and waves on the water (strengths 0 to 100), the clouds lit by the sun (the
    // contrast, 0 to 100), the runways in high resolution (the size of a tile, 0 off)
    int terrainDetail = 0;
    int waterWaves = 0;
    int cloudShading = 0;
    int runwayTexture = 0;
    // the panel of the target camera in front of the view of the 3D cockpit
    bool targetOverlay = true;
    // the dome of the game (sky and ground); without it, the frame of the world is cleared to skyColor, also the color of the fog
    bool sky = true;
    r4::Vec3 skyColor{0.30f, 0.42f, 0.60f};
    // reads config.ini
    void load();
    // a key of [R4nkine], fallback when it is not there
    static bool has(const char *key);
    static float number(const char *key, float fallback);
    static bool flag(const char *key, bool fallback);
    static r4::Vec3 color(const char *key, r4::Vec3 fallback);
};

class R4MapDecor;

class R4Renderer : public SCRenderer {
public:
    static constexpr uint32_t kBatchMask = 1u << 31;

    R4Renderer();
    ~R4Renderer() override;

    // SCRenderer::instance() when the renderer of the game is a R4Renderer, else null
    static R4Renderer *current();

    bool active() const {
        return renderer_ != nullptr;
    }
    // draws what was kept since the last flush
    void flush();
    // frees the GPU objects, before the device of the screen goes
    void release();

    // a graph drawn by the next pass, in world space (libRealSpace axes)
    void addScene(const r4::scene::NodePtr &root);
    // the camera of the view being drawn: world (libRealSpace axes) to eye, and its projection
    const r4::Mat4 &viewMatrix() const {
        return view_.view;
    }
    const r4::Mat4 &projectionMatrix() const {
        return view_.projection;
    }
    // the models of ./assets/DATA/OBJECTS shown in place of those of the game, or the models of the game
    void showReplacements(bool on);
    // the terrain, the runways and the clouds made again at the next useArea, with the settings of now
    void remakeArea() {
        areaDirty_ = true;
    }
    bool areaDirty() const;
    // changes each time the terrain is made: the graph of a mission takes the new nodes
    uint64_t areaVersion() const {
        return areaVersion_;
    }
    // the flat colored faces of an entity under a brushed metal ([Video] cockpit_metal: the 3D cockpit); its model is made again
    void metalDetail(RSEntity *object, bool on);
    // les cratères de la carte (RSArea::craters), refaits quand la carte en a changé la liste ; nul s'il n'y en a pas
    const r4::scene::NodePtr &cratersOf(RSArea *area);
    // the mask of the camera for the next pass (its nodes without one of these bits are not drawn); every bit after it
    void setCameraMask(uint32_t mask) {
        cameraMask_ = mask;
    }
    // the frame cleared, then the sky and the clouds of the area in the next pass, as the start of renderWorldSolid
    void beginWorld(RSArea *area);
    void showSun(Texture *image, Vector3D direction);
    // the node of an entity, made at its first use
    r4::scene::NodePtr modelOf(RSEntity *object);
    // the models of these entities made now, converted on all the cores: no conversion when they appear in flight
    void preloadModels(const std::vector<RSEntity *> &objects);
    // an entity drawn without shadows, neither cast nor received: the model of the 3D cockpit, about the eye
    void noShadows(RSEntity *object);
    // the terrain, the runways, the clouds, the forests and the buildings of the area, made when the area or keepOut changes; null without them
    // keepOut: x, z, radius in libRealSpace where no tree nor building goes; null keeps the one of the area
    void useArea(RSArea *area, const std::vector<r4::Vec3> *keepOut = nullptr);
    const r4::scene::NodePtr &forests() const {
        return forests_;
    }
    const r4::scene::NodePtr &buildings() const {
        return buildings_;
    }
    R4Settings &settings() {
        return settings_;
    }
    // le décor propre au jeu (forêts et bâtiments de la carte), appelé par useArea ; null pour aucun
    void setMapDecor(R4MapDecor *decor) {
        mapDecor_ = decor;
    }
    R4MapDecor *mapDecor() const {
        return mapDecor_;
    }
    // la palette de la carte, et un modèle envoyé à la carte graphique (pour un R4MapDecor)
    const VGAPalette &areaPalette() const {
        return palette;
    }
    r4::scene::NodePtr uploadModel(const r4::assets::Model &model);
    // the sums of the passes of the renderer since the last call
    struct FrameStats {
        int passes = 0;
        r4::render::RenderStats sum;
    };
    FrameStats takeFrameStats();
    // what useArea made for the area
    struct AreaStats {
        size_t trees = 0;
        size_t buildings = 0;
        size_t clouds = 0;
        double ms = 0;
    };
    const AreaStats &areaStats() const {
        return areaStats_;
    }
    const r4::scene::NodePtr &terrain() const {
        return terrain_;
    }
    const r4::scene::NodePtr &overlay() const {
        return overlay_;
    }

    using SCRenderer::drawLine;
    using SCRenderer::drawModel;

    void init(int width, int height) override;
    void clear(void) override;
    void clearDepth() override;
    void setClearColor(uint8_t red, uint8_t green, uint8_t blue) override;
    void setCockpitModel(RSEntity *object, bool cockpit) override;
    void forgetObjects() override;
    void forgetObject(RSEntity *object) override;
    void setCockpitAmbient(float ambient) override;
    void setObjectLight(int ambient_weight, int light_weight, int c0, int c1, int c2) override;

    void bindCameraProjectionAndViewViewport(int32_t viewportW, int32_t viewportH, float verticalOffset) override;
    void initRenderCameraView() override;
    void pushMatrix() override;
    void popMatrix() override;
    void translateMatrix(float x, float y, float z) override;
    void rotateMatrix(float degrees, float x, float y, float z) override;
    void scaleMatrix(float x, float y, float z) override;

    void drawModel(RSEntity *object, size_t lodLevel, Vector3D position, Vector3D orientation, Vector3D ajustement, float scale) override;
    void drawModel(RSEntity *object, size_t lodLevel, Vector3D position, Vector3D orientation, Vector3D ajustement) override;
    void drawModel(RSEntity *object, size_t lodLevel, Vector3D position, Vector3D orientation) override;
    void drawModel(RSEntity *object, Vector3D position, Vector3D orientation) override;
    void drawModel(RSEntity *object, size_t lodLevel) override;
    void drawModelWithChilds(RSEntity *object, size_t lodLevel, Vector3D position, Vector3D orientation, int wheel_index, int thrust, std::vector<std::tuple<Vector3D, RSEntity *>> weaps_load) override;
    void drawModelColorPass(RSEntity *object, size_t lodLevel, std::vector<Vector3D> &vertexNormals, float ambientLamber, Vector3D lightEye, float *MV) override;
    void drawModelTexturePass(RSEntity *object, size_t lodLevel, std::vector<Vector3D> &vertexNormals, float ambientLamber, Vector3D lightEye, float *MV) override;
    void drawModelTransparentPass(RSEntity *object, size_t lodLevel, std::vector<Vector3D> &vertexNormals, float ambientLamber, Vector3D lightEye, float *MV) override;
    void displayModel(RSEntity *object, size_t lodLevel) override;
    void renderObjects(RSArea *area, size_t blockID) override;
    void renderMissionObjects(RSMission *mission) override;

    void drawParticle(Vector3D pos, float alpha) override;
    void drawLine(Vector3D start, Vector3D end, Vector3D color, Vector3D orientation) override;
    void drawLine(Vector3D start, Vector3D end, Vector3D color, Vector3D orientation, Vector3D position) override;
    void drawLine(Vector3D start, Vector3D end, Vector3D color) override;
    void drawPoint(Vector3D point, Vector3D color, Vector3D pos, Vector3D orientation) override;
    void drawSprite(Vector3D pos, Texture *tex, float zoom) override;
    void drawBillboard(Vector3D pos, Texture *tex, float size, float alpha = 1.0f) override;
    void drawTriangles(const EffectVertex *vertices, size_t count, unsigned int texture, BlendMode blend, bool depthWrite = false) override;
    void drawTracer(Vector3D pos, Vector3D velocityDir, float length, float pixelWidth, Vector3D color, float alpha) override;
    void drawTexturedQuad(Vector3D pos, Vector3D orientation, std::vector<Vector3D> quad, Texture *tex) override;
    void drawLitTexturedQuad(Vector3D pos, Vector3D orientation, Vector3D ajustement, std::vector<Vector3D> quad, Texture *tex) override;
    void renderEllipsoid(float cx, float cy, float cz, float rx, float ry, float rz, int rings, int slices, float r, float g, float b, float baseAlpha) override;
    void renderClouds(RSArea *area) override;
    void renderLineCube(Vector3D position, int32_t size) override;
    void renderBBox(Vector3D position, Vector3D orientation, Point3D min, Point3D max) override;

    unsigned int createTexture(int w, int h, const unsigned char *rgba, bool repeatT) override;
    void createTextureInGPU(Texture *texture) override;
    void uploadTextureContentToGPU(Texture *texture) override;
    void deleteTextureInGPU(Texture *texture) override;
    void applyTextureFilter(const Texture *texture) override;
    void ensureDetailTexture() override;
    void ensureWaveTexture() override;

    void renderWorldSolid(RSArea *area, int LOD, int verticesPerBlock) override;
    void renderWorldByID(RSArea *area, int LOD, int verticesPerBlock, int blockId) override;
    void renderBlock(RSArea *area, int LOD, int i, bool renderTexture, const std::unordered_set<int> *skipRight = nullptr, const std::unordered_set<int> *skipBottom = nullptr) override;
    void renderTexturedTriangle(MapVertex *tri0, MapVertex *tri1, MapVertex *tri2, RSArea *area, int triangleType, RSImage *image, float colors[3][4]) override;
    void renderColoredTriangle(MapVertex *tri0, MapVertex *tri1, MapVertex *tri2, float colors[3][4]) override;
    void renderMapOverlay(RSArea *area) override;
    void renderTerrainDetail(RSArea *area, int LOD, const std::vector<int> &blocks) override;
    void renderWaterWaves(RSArea *area, int LOD, const std::vector<int> &blocks) override;

    void initRenderToTexture() override;
    void renderWorldToTexture(RSArea *area) override;
    void getRenderToTexture() override;
    void readRenderToTexture(std::vector<uint8_t> &rgba) override;

private:
    enum class Blend {
        NONE,
        ALPHA,
        ADDITIVE
    };
    // the state of a batch of effects: one mesh and one material each pass
    struct BatchKey {
        uint32_t texture = 0;
        Blend blend = Blend::NONE;
        bool depthTest = true;
        bool depthWrite = true;
        bool alphaTest = false;
        r4::assets::Primitive primitive = r4::assets::Primitive::TRIANGLES;
        int order = 0;
        bool lit = false;
        using SortKey = std::tuple<int, uint32_t, int, bool, bool, bool, int, bool>;
        SortKey sortKey() const;
        bool operator<(const BatchKey &o) const;
    };
    // the camera, the viewport and the target of a pass
    struct View {
        r4::Mat4 projection{1.0f};
        r4::Mat4 view{1.0f};
        int viewport[4] = {0, 0, 0, 0};
        bool toTexture = false;
    };
    struct Item {
        r4::scene::NodePtr node;
        r4::Mat4 world;
    };
    struct LitQuad {
        BatchKey key;
        std::vector<r4::assets::Vertex> vertices;
        r4::Mat4 world;
    };
    struct TextureEntry {
        r4::gpu::TextureHandle handle;
        size_t width = 0;
        size_t height = 0;
        // the pixels on the GPU: a texture of the game is sent again only when they change
        std::vector<uint8_t> sent;
        // u0, v0, u1, v1 of the texels that are not clear: drawTexturedQuad draws only this part; empty when all are clear
        r4::Vec4 visible{0, 0, 1, 1};
        bool empty = false;
    };

    bool pending() const;
    void setView(const View &v);
    View cameraView(int x, int y, int width, int height, float verticalOffset);
    const r4::Mat4 &model() const {
        return stack_.back();
    }
    void placeModel(RSEntity *object, const r4::Mat4 &matrix);
    std::vector<r4::assets::Vertex> &batch(const BatchKey &key);
    void vertex(std::vector<r4::assets::Vertex> &to, Vector3D p, float u, float v, r4::Vec4 color);
    // rect: u0, v0, u1, v1, the part of the quad that is drawn
    void quad(const BatchKey &key, const Vector3D corners[4], r4::Vec4 color, r4::Vec4 rect = r4::Vec4(0, 0, 1, 1));
    void lines(const Vector3D *ends, size_t count, r4::Vec4 color);
    void cubeLines(const r4::Mat4 &matrix, r4::Vec4 front, r4::Vec4 back, r4::Vec4 sides);
    r4::gpu::TextureHandle textureOf(Texture *tex);
    std::shared_ptr<r4::render::MaterialInstance> materialOf(const BatchKey &key);
    std::shared_ptr<r4::render::GpuMesh> streamMesh(const BatchKey &key, const std::vector<r4::assets::Vertex> &vertices);
    r4::scene::NodePtr sky();
    static BatchKey cloudPlaneKey(r4::gpu::TextureHandle texture);
    void useCloudPlane(RSArea *area);
    void loadCloudPlane(RSImage *tile);
    void makeCloudPlaneMaterial();
    void addCloudPlane(r4::Vec3 eye);
    void findSeaMaterial();
    void applySeaTexture(float eyeHeight);
    void clearFrame(bool color, bool depth, r4::Vec3 rgb);
    r4::Vec3 clearColor() const;
    r4::scene::NodePtr makeForests(RSArea *area, size_t &trees);
    r4::scene::NodePtr makeClouds(RSArea *area);
    r4::Vec3 cloudShade(r4::Vec3 normal) const;
    void addStats(const r4::render::RenderStats &s);
    std::shared_ptr<r4::assets::Model> convert(RSEntity *object);
    // the model of missing[index] in models[index]: the work of a thread of preloadModels
    void convertMissing(const std::vector<RSEntity *> &missing, std::vector<std::shared_ptr<r4::assets::Model>> &models, size_t index);
    r4::scene::NodePtr upload(RSEntity *object, const std::shared_ptr<r4::assets::Model> &model);
    r4::scene::NodePtr stillModelOf(RSEntity *object);
    r4bridge::Lighting objectLighting() const;
    r4bridge::Lighting cockpitLighting() const;
    void applyTerrainLod();

    std::unique_ptr<r4::render::Renderer> renderer_;
    std::unordered_map<RSEntity *, r4::scene::NodePtr> models_;
    std::unordered_map<RSEntity *, r4::scene::NodePtr> stillModels_;
    struct ObjectTexture {
        std::weak_ptr<r4::render::MaterialInstance> material;
        r4::gpu::TextureHandle textured;
        r4::gpu::TextureHandle plain;
    };
    std::vector<ObjectTexture> objectTextures_;
    std::map<uint32_t, r4::gpu::TextureHandle> plainTextures_;
    bool objectsTextured_ = true;
    r4::gpu::TextureHandle plainTexture(uint32_t rgba);
    void registerObjectTextures(r4::scene::Node &node, const r4::assets::Model &model);
    void applyObjectTextures();
    struct ObjectDetail {
        std::weak_ptr<r4::scene::LOD> node;
        std::vector<float> ranges;
    };
    std::vector<ObjectDetail> objectDetails_;
    int objectsDetail_ = 0;
    void registerObjectDetails(const r4::scene::NodePtr &node);
    void applyObjectDetail();
    void limitDetail(const ObjectDetail &entry);
    void dropDeadModels();
    // a Switch for each entity that has a model in ./assets/DATA/OBJECTS: child 0 the model of the game, child 1 the other
    std::vector<std::weak_ptr<r4::scene::Switch>> replacements_;
    std::unordered_set<RSEntity *> unshadowed_;
    std::unordered_set<RSEntity *> metal_;
    bool areaDirty_ = false;
    uint32_t terrainVersion_ = 0;
    uint64_t areaVersion_ = 0;
    // the soft sprites on the puffs of the clouds lit by the sun, drawn facing the camera at each frame up to 70 km
    struct CloudSprite {
        r4::Vec3 position;
        float size = 0;
        r4::Vec4 color;
    };
    std::vector<CloudSprite> cloudSprites_;
    unsigned int cloudSpriteTexture_ = 0;
    RSArea *area_ = nullptr;
    r4::scene::NodePtr terrain_;
    r4::scene::NodePtr overlay_;
    // cratères de RSArea::craters, refaits quand craters_version change
    r4::scene::NodePtr craters_;
    int craters_version_ = -1;
    void rebuildCraters(RSArea *area);
    r4::scene::NodePtr forests_;
    r4::scene::NodePtr buildings_;
    r4::scene::NodePtr clouds_;
    FrameStats frame_;
    uint32_t cameraMask_ = 0xffffffffu;
    AreaStats areaStats_;
    std::vector<r4::Vec3> keepOut_;
    // le décor propre au jeu de la carte (forêts et bâtiments), installé par le jeu ; null sans lui
    R4MapDecor *mapDecor_ = nullptr;
    R4Settings settings_;
    std::vector<r4::Mat4> stack_{r4::Mat4(1.0f)};
    View view_;
    std::vector<Item> items_;
    std::vector<LitQuad> litQuads_;
    std::vector<r4::scene::NodePtr> scenes_;
    std::map<BatchKey, std::vector<r4::assets::Vertex>> batches_;
    std::map<BatchKey, std::shared_ptr<r4::render::MaterialInstance>> materials_;
    // the meshes of the batches, kept by state and filled again at each pass, in turn so that the GPU can still draw the one before
    static constexpr int kStreamMeshes = 4;
    struct Stream {
        std::shared_ptr<r4::render::GpuMesh> meshes[kStreamMeshes];
        size_t capacity[kStreamMeshes] = {};
        int next = 0;
    };
    std::map<BatchKey, Stream> streams_;
    bool skyShown_ = false;
    r4::scene::NodePtr sky_;
    bool skyBehind_ = false;
    bool cloudPlaneShown_ = false;
    r4::gpu::TextureHandle cloudPlaneTexture_;
    std::shared_ptr<r4::render::MaterialInstance> seaMaterial_;
    r4::gpu::TextureHandle seaTexture_;
    r4::gpu::TextureHandle seaPlain_;
    bool seaTextured_ = true;
    bool seaTraced_ = true;
    bool sunShown_ = false;
    r4::scene::NodePtr sun_;
    r4::gpu::TextureHandle sunTexture_;
    Texture *sunImage_ = nullptr;
    Vector3D sunDirection_{0.0f, 1.0f, 0.0f};
    std::shared_ptr<r4::scene::Group> skyPlace_;
    std::shared_ptr<r4::scene::Group> root_;
    std::vector<std::shared_ptr<r4::scene::Group>> places_;
    std::unordered_map<const Texture *, TextureEntry> textures_;
    std::unordered_map<unsigned int, r4::gpu::TextureHandle> effectTextures_;
    unsigned int nextEffectTexture_ = 1;
    r4::gpu::RenderTargetHandle targetView_;
    std::vector<uint8_t> targetPixels_;
    float clearColor_[3] = {0, 0, 0};
};
