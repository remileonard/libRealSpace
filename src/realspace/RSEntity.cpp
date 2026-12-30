//
//  RSEntity.cpp
//  libRealSpace
//
//  Created by fabien sanglard on 12/29/2013.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//


#include <cfloat>
#include <algorithm>
#include "RSEntity.h"
#include "RLEShape.h"
#include "RSImageSet.h"
#include "RSPalette.h"
#include "../engine/Config.hpp"
#include "../commons/RLEBuffer.h"
#include "../commons/LZBuffer.h"

namespace {

const int GUESS_NEIGHBOURS = 10;
const int GUESS_SAME_COLOR = 110;

const int guess_neighbour_lines[GUESS_NEIGHBOURS] = {
    0,
    0,
    1,
    1,
    -1,
    2,
    0,
    0,
    1,
    1,
};

const int guess_neighbour_columns[GUESS_NEIGHBOURS] = {
    -1,
    1,
    -1,
    1,
    0,
    0,
    -2,
    2,
    -2,
    2,
};

const uint64_t guess_takes_below[16] = {
    0xe880e88018800000ULL,
    0xfa48eaa2ea80aaa0ULL,
    0xf2c8ecc4e8c0ccc0ULL,
    0xeca8e880e880fac0ULL,
    0xf780ea80f188a888ULL,
    0xff8cea80ea80a2a0ULL,
    0xef88ec04cd80dcc0ULL,
    0xff88fe08fea8eca2ULL,
    0xf870e8c0f818c888ULL,
    0xe8f8e0a2a8b0baa0ULL,
    0xf8fae8c0e8c0cc40ULL,
    0xf8f8f0e8fce8eca4ULL,
    0xfff9e88089900880ULL,
    0xffe0fea8aee4aaacULL,
    0xfef0fce8cee2cccaULL,
    0xfffffee8eff9fee8ULL,
};

VGAPalette *guessPalette(AssetManager &assets) {
    static RSPalette palette;
    static const uint8_t *source = nullptr;
    TreEntry *entry = assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (entry == nullptr) {
        return nullptr;
    }
    if (source != entry->data) {
        source = entry->data;
        palette.initFromFileRam(entry->data, entry->size);
        printf("ENTITY: lignes manquantes des textures devinées avec PALETTE.IFF\n");
    }
    return palette.GetColorPalette();
}

int guessColorDistance(const VGAPalette *palette, uint8_t first, uint8_t second) {
    if ((first == 255) != (second == 255)) {
        return 765;
    }
    const Texel &a = palette->colors[first];
    const Texel &b = palette->colors[second];
    return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b);
}

uint8_t guessPixel(const VGAPalette *palette, const uint8_t *half, int width, int lines, int x, int line) {
    const uint8_t above = half[line * width + x];
    const uint8_t below = half[(line + 1) * width + x];
    if (above == below) {
        return above;
    }
    uint8_t pixels[GUESS_NEIGHBOURS];
    int index = 0;
    for (int i = 0; i < GUESS_NEIGHBOURS; i++) {
        const int neighbour_line = std::clamp(line + guess_neighbour_lines[i], 0, lines - 1);
        const int neighbour_column = std::clamp(x + guess_neighbour_columns[i], 0, width - 1);
        pixels[i] = half[neighbour_line * width + neighbour_column];
        if (guessColorDistance(palette, pixels[i], below) < guessColorDistance(palette, pixels[i], above)) {
            index |= 1 << i;
        }
    }
    const bool left_above = guessColorDistance(palette, pixels[0], above) < GUESS_SAME_COLOR;
    const bool right_above = guessColorDistance(palette, pixels[1], above) < GUESS_SAME_COLOR;
    const bool left_below = guessColorDistance(palette, pixels[2], above) < GUESS_SAME_COLOR;
    const bool right_below = guessColorDistance(palette, pixels[3], above) < GUESS_SAME_COLOR;
    const bool thin = !left_above && !right_above && guessColorDistance(palette, below, above) >= GUESS_SAME_COLOR && left_below != right_below;
    if (thin) {
        return above;
    }
    return ((guess_takes_below[index / 64] >> (index % 64)) & 1) != 0 ? below : above;
}

}


RSEntity::~RSEntity() {
    while (!images.empty()) {
        RSImage *image = images.back();
        images.pop_back();
        delete image;
    }
    for (auto entry : this->qmapuvs) {
        delete entry;
    }
    for (auto &entry : this->attrs) {
        delete entry.second;
    }
    for (auto quad : this->quads) {
        delete quad;
    }
    for (auto weapon : this->owned_weaps) {
        delete weapon;
    }
    for (auto hardpoint : this->hpts) {
        delete hardpoint;
    }
    for (auto child : this->chld) {
        delete child;
    }
    for (auto debr : this->debris) {
        delete debr;
    }
    for (auto texture : this->animations) {
        delete texture;
    }
    for (auto set : this->images_set) {
        set->releaseShapes();
        delete set;
    }
    for (auto data : this->animation_data) {
        free(data);
    }
    delete this->explos;
    delete this->radar_signature;
    delete this->wdat;
    delete this->dynn_miss;
    delete this->swpn_data;
    delete this->tracer_info;
    delete this->jdyn;
    for (auto child : this->children) {
        delete child;
    }
}

void RSEntity::addWeapon(WEAPS *weapon) {
    this->owned_weaps.push_back(weapon);
    this->weaps.push_back(weapon);
}

void RSEntity::InitFromRAM(uint8_t *data, size_t size, std::string name) {
    this->name = name;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["REAL"] = std::bind(&RSEntity::parseREAL, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
    CalcBoundingBox();
    calcWingArea();
}

void RSEntity::InitDynamicsFromRAM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

BoudingBox *RSEntity::GetBoudingBpx(void) { return &this->bb; }

void RSEntity::CalcBoundingBox(void) {

    this->bb.min.x = FLT_MAX;
    this->bb.min.y = FLT_MAX;
    this->bb.min.z = FLT_MAX;

    this->bb.max.x = FLT_MIN;
    this->bb.max.y = FLT_MIN;
    this->bb.max.z = FLT_MIN;
    if (this->vertices.size() == 0)
        return;
    for (int i=0; i < this->lods[LOD_LEVEL_MAX].numTriangles; i++) {
        int triangle_id = this->lods[LOD_LEVEL_MAX].triangleIDs[i];
        char attribute = 'T';
        if (this->attrs.size() > 0) {
            if (this->attrs[triangle_id] != nullptr) {
                attribute = this->attrs[triangle_id]->type;
                triangle_id = this->attrs[triangle_id]->id;
            }
        }
        
        if (attribute == 'T') {
            for (int j = 0; j < 3; j++) {
                if (triangle_id >= this->triangles.size()) {
                    continue;
                }
                Point3D vertex = this->vertices[this->triangles[triangle_id].ids[j]];

                if (bb.min.x > vertex.x)
                    bb.min.x = vertex.x;
                if (bb.min.y > vertex.y)
                    bb.min.y = vertex.y;
                if (bb.min.z > vertex.z)
                    bb.min.z = vertex.z;

                if (bb.max.x < vertex.x)
                    bb.max.x = vertex.x;
                if (bb.max.y < vertex.y)
                    bb.max.y = vertex.y;
                if (bb.max.z < vertex.z)
                    bb.max.z = vertex.z;
            }
        } else if (attribute == 'Q') {
            for (int j = 0; j < 4; j++) {
                Point3D vertex = this->vertices[this->quads[triangle_id]->ids[j]];

                if (bb.min.x > vertex.x)
                    bb.min.x = vertex.x;
                if (bb.min.y > vertex.y)
                    bb.min.y = vertex.y;
                if (bb.min.z > vertex.z)
                    bb.min.z = vertex.z;

                if (bb.max.x < vertex.x)
                    bb.max.x = vertex.x;
                if (bb.max.y < vertex.y)
                    bb.max.y = vertex.y;
                if (bb.max.z < vertex.z)
                    bb.max.z = vertex.z;
            }
        }
        
    }
}

void RSEntity::calcWingArea(void) {
    if (this->vertices.size() == 0)
        return;
    if (this->jdyn == NULL)
        return;
    std::vector<int> wing_ids;
    int vert_id = 0;
    for (auto vertex: this->vertices) {
        if (vertex.z == bb.min.z) {
            wing_ids.push_back(vert_id);
        }
        if (vertex.z == bb.max.z) {
            wing_ids.push_back(vert_id);
        }
        vert_id++;
    }

    std::vector<Point2Df> wing_surface_points;
    for (int i=0; i < this->lods[LOD_LEVEL_MAX].numTriangles; i++) {
        int triangle_id = this->lods[LOD_LEVEL_MAX].triangleIDs[i];
        char attribute = 'T';
        
        if (this->attrs.size() > 0) {
            if (this->attrs[triangle_id] != nullptr) {
                attribute = this->attrs[triangle_id]->type;
                triangle_id = this->attrs[triangle_id]->id;

            }
        }
        if (attribute == 'T') {
            if (triangle_id >= this->triangles.size()) {
                continue;
            }
            Triangle triangle = this->triangles[triangle_id];
            for (auto id : triangle.ids) {
                if (std::find(wing_ids.begin(), wing_ids.end(), id) != wing_ids.end()) {
                    for (int j = 0; j < 3; j++) {
                        Vector3D v = this->vertices[triangle.ids[j]];
                        Point2Df p = {v.x*0.5f, v.z * 0.5f};
                        if (std::find(wing_surface_points.begin(), wing_surface_points.end(), p) == wing_surface_points.end()) {
                            wing_surface_points.push_back(p);
                        }
                    }
                }
            }
        } else {
            Quads *quad = this->quads[triangle_id];
            for (auto id : quad->ids) {
                if (std::find(wing_ids.begin(), wing_ids.end(), id) != wing_ids.end()) {
                    for (int j = 0; j < 4; j++) {
                        Vector3D v = this->vertices[quad->ids[j]];
                        Point2Df p = {v.x*0.5f, v.z * 0.5f};
                        if (std::find(wing_surface_points.begin(), wing_surface_points.end(), p) == wing_surface_points.end()) {
                            wing_surface_points.push_back(p);
                        }
                    }
                }
            }
        }
        
    }

    if (!wing_surface_points.empty()) {
        float area = 0.0f;
        
        // Compute the convex hull of wing_surface_points using the monotone chain algorithm.
        auto cross = [](const Point2Df &O, const Point2Df &A, const Point2Df &B) -> float {
            return (A.x - O.x) * (B.y - O.y) - (A.y - O.y) * (B.x - O.x);
        };

        // Tri des points par coordonnées (x, puis y)
        std::sort(wing_surface_points.begin(), wing_surface_points.end(), [](const Point2Df &a, const Point2Df &b) {
            return (a.x == b.x) ? (a.y < b.y) : (a.x < b.x);
        });

        std::vector<Point2Df> hull;
        // Construction de la chaîne inférieure
        for (const auto &p : wing_surface_points) {
            while (hull.size() >= 2 && cross(hull[hull.size()-2], hull.back(), p) <= 0)
                hull.pop_back();
            hull.push_back(p);
        }
        // Construction de la chaîne supérieure
        for (int i = wing_surface_points.size() - 2, t = hull.size() + 1; i >= 0; i--) {
            while (hull.size() >= t && cross(hull[hull.size()-2], hull.back(), wing_surface_points[i]) <= 0)
                hull.pop_back();
            hull.push_back(wing_surface_points[i]);
        }
        // Retirer le dernier point car il est identique au premier
        if (!hull.empty())
            hull.pop_back();
        
        
        wing_surface_points = hull;
        int n = wing_surface_points.size();
        // Calcul de la surface selon la formule du polygone (formule de shoelace)
        for (int i = 0; i < n; i++) {
            Vector3D sp1 = {wing_surface_points[i].x*2, 0.0f , wing_surface_points[i].y*2};
            Vector3D sp2 = {wing_surface_points[(i + 1) % n].x*2, 0.0f , wing_surface_points[(i + 1) % n].y*2};
        }
        for (int i = 0; i < n; i++) {
            int next = (i + 1) % n;
            area += wing_surface_points[i].x * wing_surface_points[next].y - wing_surface_points[i].y * wing_surface_points[next].x;
        }
        area = std::fabs(area) / 2.0f;
        this->wing_area = area;
    }
}
size_t RSEntity::NumImages(void) { return this->images.size(); }

size_t RSEntity::NumVertice(void) { return this->vertices.size(); }

size_t RSEntity::NumUVs(void) { return this->uvs.size(); }

size_t RSEntity::NumLods(void) { return this->lods.size(); }

int RSEntity::gearSteps() const {
    if (this->chld.empty()) {
        return 0;
    }
    return (std::min)(5, (int)this->chld.size() - 1);
}

RSEntity *RSEntity::gearModel(int step) const {
    if (step < 1 || step > this->gearSteps()) {
        return nullptr;
    }
    return this->chld[step]->objct;
}

size_t RSEntity::NumTriangles(void) { return this->triangles.size(); }

void RSEntity::AddImage(RSImage *image) { this->images.push_back(image); }

void RSEntity::AddVertex(Point3D *vertex) { this->vertices.push_back(*vertex); }

void RSEntity::AddUV(uvxyEntry *uv) { this->uvs.push_back(*uv); }

void RSEntity::AddLod(Lod *lod) { this->lods.push_back(*lod); }

void RSEntity::AddTriangle(Triangle *triangle) { this->triangles.push_back(*triangle); }

void RSEntity::parseREAL(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["OBJT"] = std::bind(&RSEntity::parseREAL_OBJT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["APPR"] = std::bind(&RSEntity::parseREAL_APPR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_INFO, this, std::placeholders::_1, std::placeholders::_2);
    
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_INFO(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_OBJT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_OBJT_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AFTB"] = std::bind(&RSEntity::parseREAL_OBJT_AFTB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["JETP"] = std::bind(&RSEntity::parseREAL_OBJT_JETP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GRND"] = std::bind(&RSEntity::parseREAL_OBJT_GRND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ORNT"] = std::bind(&RSEntity::parseREAL_OBJT_ORNT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXTE"] = std::bind(&RSEntity::parseREAL_OBJT_EXTE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["RNWY"] = std::bind(&RSEntity::parseREAL_OBJT_RNWY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MISS"] = std::bind(&RSEntity::parseREAL_OBJT_MISS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["BOMB"] = std::bind(&RSEntity::parseREAL_OBJT_BOMB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRCR"] = std::bind(&RSEntity::parseREAL_OBJT_TRCR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SWPN"] = std::bind(&RSEntity::parseREAL_OBJT_SWPN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMKG"] = std::bind(&RSEntity::parseREAL_OBJT_SMKG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["OMOB"] = std::bind(&RSEntity::parseREAL_OBJT_OMOB, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&RSEntity::parseREAL_OBJT_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["PODR"] = std::bind(&RSEntity::parseREAL_OBJT_PODR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DECY"] = std::bind(&RSEntity::parseREAL_OBJT_DECY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EJEC"] = std::bind(&RSEntity::parseREAL_OBJT_EJEC, this, std::placeholders::_1, std::placeholders::_2);
    handlers["XMIT"] = std::bind(&RSEntity::parseREAL_OBJT_XMIT, this, std::placeholders::_1, std::placeholders::_2);
    
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_AFTB(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::aftb;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXTE"] = std::bind(&RSEntity::parseREAL_OBJT_EXTE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["APPR"] = std::bind(&RSEntity::parseREAL_OBJT_AFTB_APPR, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSEntity::parseREAL_OBJT_AFTB_APPR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["AFTB"] = std::bind(&RSEntity::parseREAL_APPR_POLY, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void RSEntity::parseREAL_OBJT_MISS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::missiles;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);


    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_BOMB(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::bomb;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_BOMB_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);


    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_TRCR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::tracer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_OBJT_TRCR_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);


    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_PODR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::podr;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_SMOK, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WDAT"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_WDAT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_PODR_DATA, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_PODR_DATA(uint8_t *data, size_t size){
    ByteStream bs(data, size);
    std::string podr_subweapon_name = bs.ReadString(8);
    uint8_t podr_subweapon_number = bs.ReadByte();
    WEAPS *podr_data = new WEAPS();
    podr_data->name = podr_subweapon_name;
    podr_data->nb_weap = podr_subweapon_number;
    std::transform(podr_data->name.begin(), podr_data->name.end(), podr_data->name.begin(), ::toupper);
    std::string tmpname = assetsManager.object_root_path + podr_data->name + ".IFF";
    RSEntity *objct = new RSEntity();
    this->children.push_back(objct);
    TreEntry *entry = assetsManager.GetEntryByName(tmpname);
    if (entry != nullptr) {
        objct->InitFromRAM(entry->data, entry->size, tmpname);
        podr_data->objct = objct;
    }
    this->addWeapon(podr_data);
}
void RSEntity::parseREAL_OBJT_JETP_INFO(uint8_t *data, size_t size){}
void RSEntity::parseREAL_OBJT_TRCR_INFO(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    TRCR_INFO *info = new TRCR_INFO();
    info->muzzle_speed = bs.ReadFixedFloatLE();
    info->unknown2 = bs.ReadFixedFloatLE();
    info->start_jitter = bs.ReadFixedFloatLE();
    info->end_jitter = bs.ReadFixedFloatLE();
    info->lifetime = bs.ReadFixedFloatLE();
    info->speed_jitter = bs.ReadFixedFloatLE();
    info->shooter_speed_part = bs.ReadFixedFloatLE();
    info->unknown8 = bs.ReadUShort();
    info->damage_factor = bs.ReadUShort();
    delete this->tracer_info;
    this->tracer_info = info;
}
void RSEntity::parseREAL_OBJT_MISS_EXPL(uint8_t *data, size_t size){}
void RSEntity::parseREAL_OBJT_MISS_SIGN(uint8_t *data, size_t size){}
void RSEntity::parseREAL_OBJT_MISS_TRGT(uint8_t *data, size_t size){}
void RSEntity::parseREAL_OBJT_MISS_SMOK(uint8_t *data, size_t size) {
    this->smoke = readObjectSmoke(data, size);
}
void RSEntity::parseREAL_OBJT_MISS_DAMG(uint8_t *data, size_t size){
    if (size < 2) {
        return;
    }
    ByteStream stream(data, size);
    this->contact_damage = stream.ReadUShort();
}
void RSEntity::parseREAL_OBJT_MISS_WDAT(uint8_t *data, size_t size){
    WDAT *wdat = new WDAT();
    ByteStream bs(data, size);
    wdat->damage = bs.ReadShort();
    wdat->radius = bs.ReadShort();
    wdat->launch_class = bs.ReadByte();
    wdat->weapon_id = bs.ReadByte();
    
    wdat->weapon_category = bs.ReadByte();
    wdat->target_domain = bs.ReadByte();
    wdat->weapon_aspec = bs.ReadByte();
    wdat->target_range = bs.ReadInt32LE();
    wdat->tracking_cone = bs.ReadByte();
    wdat->effective_range = bs.ReadInt32LE();
    wdat->fire_interval = (float) bs.ReadInt32LE() / 256.0f;
    delete this->wdat;
    this->wdat = wdat;
}
void RSEntity::parseREAL_OBJT_MISS_DATA(uint8_t *data, size_t size){
    ByteStream bs(data, size);
    this->missile_flight_time = bs.ReadInt32LE();
    this->missile_data_unknown = bs.ReadByte();
    this->missile_fuse_radius = bs.ReadUShort();
}
void RSEntity::parseREAL_OBJT_BOMB_DATA(uint8_t *data, size_t size) {
    const int16_t lock_cone_rate_after_chunk = 0x4600;
    ByteStream bs(data, size);
    this->bomb_guided = bs.ReadByte();
    this->bomb_arming_delay = bs.ReadByte();
    bs.ReadByte();
    if (size >= 5) {
        this->bomb_lock_cone_rate = bs.ReadShort();
    } else {
        this->bomb_lock_cone_rate = lock_cone_rate_after_chunk;
        printf("BOMB DATA: %s, chunk de %zu octets, vitesse du cone de verrouillage lue apres le chunk comme le jeu : %d deg/s\n", this->name.c_str(), size, this->bomb_lock_cone_rate);
    }
}
void RSEntity::parseREAL_OBJT_DECY(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_DECY_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_DECY_DATA(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    this->decoy_lifetime = (float) bs.ReadInt32LE();
}
void RSEntity::parseREAL_OBJT_MISS_DYNM(uint8_t *data, size_t size){
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MISS"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM_MISS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ATMO"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM_ATMO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GRAV"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM_GRAV, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AGRV"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM_AGRV, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GBMB"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM_GBMB, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_MISS_DYNM_AGRV(uint8_t *data, size_t size){}
void RSEntity::parseREAL_OBJT_MISS_DYNM_GRAV(uint8_t *data, size_t size){}
void RSEntity::parseREAL_OBJT_MISS_DYNM_ATMO(uint8_t *data, size_t size){
    ByteStream bs(data, size);
    this->drag_coefficient = bs.ReadFixedFloatLE();
}
void RSEntity::parseREAL_OBJT_MISS_DYNM_GBMB(uint8_t *data, size_t size){
    ByteStream bs(data, size);
    this->bomb_turn_rate = bs.ReadFixedFloatLE();
}
void RSEntity::parseREAL_OBJT_MISS_DYNM_MISS(uint8_t *data, size_t size){
    ByteStream bs(data, size);
    DYNN_MISS *dynn_miss = new DYNN_MISS();
    dynn_miss->turn_degre_per_sec = bs.ReadFixedFloatLE();
    dynn_miss->velovity_m_per_sec = bs.ReadFixedFloatLE();
    dynn_miss->acceleration = bs.ReadFixedFloatLE();
    dynn_miss->cruise_lateral = bs.ReadFixedFloatLE();
    dynn_miss->cruise_normal = bs.ReadFixedFloatLE();
    delete this->dynn_miss;
    this->dynn_miss = dynn_miss;
}
void RSEntity::parseREAL_OBJT_INFO(uint8_t *data, size_t size) {}
void RSEntity::loadWeaponLoad(uint8_t *data, size_t size) {
    this->parseREAL_OBJT_JETP(data, size);
}
void RSEntity::parseREAL_OBJT_JETP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::jet;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SMOK"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_SMOK, this, std::placeholders::_1, std::placeholders::_2);

    handlers["CHLD"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_CHLD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["JINF"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_JINF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["EJEC"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EJEC, this, std::placeholders::_1, std::placeholders::_2);

    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CTRL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_CTRL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TOFF"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TOFF, this, std::placeholders::_1, std::placeholders::_2);

    handlers["LAND"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_LAND, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WEAP"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["CKPT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_CKPT, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_ORNT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::ornt;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_XMIT(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::xmit;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_GRND(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::ground;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}

void RSEntity::parseREAL_OBJT_SWPN(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    this->entity_type = EntityType::swpn;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["EXPL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_EXPL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEBR"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEBR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DEST"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DEST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SIGN"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_SIGN, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_SWPN_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_SWPN_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ALGN"] = std::bind(&RSEntity::parseREAL_OBJT_SWPN_ALGN, this, std::placeholders::_1, std::placeholders::_2);
        
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_SWPN_DYNM(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_OBJT_SWPN_DATA(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    SWPN_DATA *swpn_data = new SWPN_DATA();
    swpn_data->weapons_round = bs.ReadInt32LE();
    swpn_data->detection_range = bs.ReadInt32LE();
    swpn_data->effective_range = bs.ReadInt32LE();
    swpn_data->dispersion = bs.ReadUShort();
    swpn_data->fire_interval = bs.ReadFixedFloatLE();
    swpn_data->missile_launcher = bs.ReadByte();
    swpn_data->weapon_quantity = bs.ReadUShort();
    swpn_data->weapon_name = bs.ReadString(8);
    std::transform(swpn_data->weapon_name.begin(), swpn_data->weapon_name.end(), swpn_data->weapon_name.begin(), ::toupper);
    swpn_data->weapon_name = assetsManager.object_root_path + swpn_data->weapon_name + ".IFF";
    TreEntry *entry = assetsManager.GetEntryByName(swpn_data->weapon_name);
    if (entry != nullptr) {
        RSEntity *objct = new RSEntity();
        this->children.push_back(objct);
        objct->InitFromRAM(entry->data, entry->size, swpn_data->weapon_name);
        swpn_data->weapon_entity = objct;
    } else {
        swpn_data->weapon_entity = nullptr;
    }
    swpn_data->launch_offset = bs.ReadInt32LE();
    delete this->swpn_data;
    this->swpn_data = swpn_data;
}
void RSEntity::parseREAL_OBJT_SWPN_ALGN(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_OBJT_JETP_EXPL(uint8_t *data, size_t size) {
    EXPL *expl = new EXPL();
    
    std::string tmpname;
    ByteStream bs(data, size);
    expl->name = bs.ReadString(8);
    tmpname = assetsManager.object_root_path + expl->name + ".IFF";
    expl->x = bs.ReadShort();
    expl->y = bs.ReadShort();
    std::transform (tmpname.begin(), tmpname.end(), tmpname.begin(), ::toupper);
    expl->objct = new RSEntity();
    this->children.push_back(expl->objct);
    TreEntry *entry = assetsManager.GetEntryByName(tmpname);
    if (entry != nullptr) {
        expl->objct->InitFromRAM(entry->data, entry->size, tmpname);
    }
    delete this->explos;
    this->explos = expl;
}
void RSEntity::parseREAL_OBJT_JETP_DEBR(uint8_t *data, size_t size) {
    if (size < 2) {
        return;
    }
    ByteStream bs(data, size);
    this->debris_count = bs.ReadUShort();
    size_t records = (size - 2) / 26;
    for (size_t i = 0; i < records; i++) {
        DEBR *debr = new DEBR();
        debr->name = bs.ReadString(8);
        for (int k = 0; k < 3; k++) {
            debr->position_spread[k] = bs.ReadShort();
        }
        for (int k = 0; k < 3; k++) {
            debr->velocity[k] = bs.ReadShort();
        }
        for (int k = 0; k < 3; k++) {
            debr->velocity_spread[k] = bs.ReadShort();
        }
        std::string tmpname = assetsManager.object_root_path + debr->name + ".IFF";
        std::transform(tmpname.begin(), tmpname.end(), tmpname.begin(), ::toupper);
        TreEntry *entry = assetsManager.GetEntryByName(tmpname);
        if (entry != nullptr) {
            debr->objct = new RSEntity();
            this->children.push_back(debr->objct);
            debr->objct->InitFromRAM(entry->data, entry->size, tmpname);
        }
        printf("DEBRIS: %s, modele %s : %s, %zu images, taille %.0f\n", this->name.c_str(), tmpname.c_str(), entry != nullptr ? "trouve" : "absent", debr->objct != nullptr ? debr->objct->animations.size() : 0, debr->objct != nullptr ? debr->objct->anim_size : 0.0f);
        this->debris.push_back(debr);
    }
}
void RSEntity::parseREAL_OBJT_JETP_DEST(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    std::string tmpname = bs.ReadString(8);
    std::transform(tmpname.begin(), tmpname.end(), tmpname.begin(), ::toupper);
    this->destroyed_object_name = assetsManager.object_root_path + tmpname + ".IFF";
    RSEntity *objct = new RSEntity();
    this->children.push_back(objct);
    TreEntry *entry = assetsManager.GetEntryByName(this->destroyed_object_name);
    if (this->destroyed_object_name == name) {
        entry = nullptr;
    }
    if (entry != nullptr) { 
        objct->InitFromRAM(entry->data, entry->size, this->destroyed_object_name);
        this->destroyed_object = objct;
    } else {
        this->destroyed_object = nullptr;
    }
    
}
void RSEntity::parseREAL_OBJT_JETP_SMOK(uint8_t *data, size_t size) {
    this->smoke = readObjectSmoke(data, size);
}
void RSEntity::parseREAL_OBJT_JETP_CHLD(uint8_t *data, size_t size) {
    size_t nb_child = size /32;
    ByteStream bs(data, size);
    for (size_t i = 0; i < nb_child; i++) {
        CHLD *chld = new CHLD();
        
        std::string tmpname = bs.ReadString(8);
        std::transform(tmpname.begin(), tmpname.end(), tmpname.begin(), ::toupper);
        chld->name = assetsManager.object_root_path+tmpname+".IFF";
        chld->x = bs.ReadFixedFloatLE();
        chld->z = bs.ReadFixedFloatLE();
        chld->y = bs.ReadFixedFloatLE();
        chld->pitch = bs.ReadFixedFloatLE();
        chld->roll = bs.ReadFixedFloatLE();
        chld->yaw = bs.ReadFixedFloatLE();
        RSEntity *objct = new RSEntity();
        this->children.push_back(objct);
        
        TreEntry *entry = assetsManager.GetEntryByName(chld->name);
        if (entry != nullptr) {
            objct->InitFromRAM(entry->data, entry->size, chld->name);
            chld->objct = objct;
            this->chld.push_back(chld);
        }
    }
}
void RSEntity::parseREAL_OBJT_JETP_JINF(uint8_t *data, size_t size) {
    // MissionRecord_LoadStringFields_9D4F0 : octet +0x53, mot +0x54, mot +0x56, octet +0x52
    ByteStream bs(data, size);
    bs.ReadByte();
    bs.ReadShort();
    bs.ReadShort();
    this->combat_class = bs.ReadByte();
    this->fall_smoke = readJinfFallSmoke(data, size);
    if (size >= 14) {
        bs.ReadShort();
        bs.ReadByte();
        bs.ReadShort();
        bs.ReadByte();
        this->damage_loss_percent = bs.ReadUShort();
    }
}
void RSEntity::parseREAL_OBJT_JETP_DAMG(uint8_t *data, size_t size) {
    if (size > 2) {
        IFFSaxLexer lexer;

        std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
        handlers["SYSM"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_DAMG_SYSM, this, std::placeholders::_1, std::placeholders::_2);

        lexer.InitFromRAM(data, size, handlers);
    } else {
        this->readDamagePoints(data, size);
    }
}
void RSEntity::readDamagePoints(uint8_t *data, size_t size) {
    if (size < 2) {
        return;
    }
    ByteStream stream(data, size);
    this->health = stream.ReadUShort();
    this->indestructible = this->health == 65535;
}
void RSEntity::parseREAL_OBJT_JETP_EJEC(uint8_t *data, size_t size) {
    this->eject_seat.assign((const char *)data, strnlen((const char *)data, size));
}
void RSEntity::parseREAL_OBJT_JETP_SIGN(uint8_t *data, size_t size) {
    if (size < 3)
        return;
    ByteStream bs(data, size);
    RADAR_SIGN *radar_signature = new RADAR_SIGN();
    radar_signature->unknown1 = bs.ReadByte();
    radar_signature->unknown2 = bs.ReadByte();  
    radar_signature->unknown3 = bs.ReadByte();
    delete this->radar_signature;
    this->radar_signature = radar_signature;
}
void RSEntity::parseREAL_OBJT_JETP_TRGT(uint8_t *data, size_t size) {
    if (size >= 1)
        this->target_type = data[0];
}
void RSEntity::parseREAL_OBJT_JETP_CTRL(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_OBJT_JETP_CKPT(uint8_t *data, size_t size) {
    if (size < 26)
        return;
    ByteStream bs(data, size);
    std::string str1 = bs.ReadString(10);
    std::string str2 = bs.ReadString(8);
    std::string str3 = bs.ReadString(8);
    std::transform(str3.begin(), str3.end(), str3.begin(), ::toupper);
    this->cockpit_name = str3;
}
void RSEntity::parseREAL_OBJT_JETP_TOFF(uint8_t *data, size_t size) {
    if (size < 8) {
        return;
    }
    ByteStream bs(data, size);
    this->takeoff_roll_accel = bs.ReadShort();
    this->takeoff_rotate_speed = bs.ReadShort();
    this->takeoff_climb_pitch = bs.ReadShort();
    this->takeoff_pitch_gain = bs.ReadShort();
}
void RSEntity::parseREAL_OBJT_JETP_LAND(uint8_t *data, size_t size) {
    if (size < 10) {
        return;
    }
    ByteStream bs(data, size);
    this->landing_speed = bs.ReadShort();
    this->landing_unused = (int32_t) bs.ReadUInt32LE();
    this->landing_aim_height = bs.ReadShort();
    this->landing_pitch_steps = bs.ReadShort();
}
void RSEntity::parseREAL_OBJT_JETP_DYNM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ORDY"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_ORDY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["STBL"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_STBL, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ATMO"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_ATMO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["GRAV"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_GRAV, this, std::placeholders::_1, std::placeholders::_2);
    handlers["THRS"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_THRS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["JDYN"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_DYNM_JDYN, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_JETP_DYNM_DYNM(uint8_t *data, size_t size) {
    ByteStream bs(data, size);
    if (size >= 4) {
        this->weight_in_kg = (int32_t) bs.ReadFixedFloatLE();
    }
}
void RSEntity::parseREAL_OBJT_JETP_DYNM_ORDY(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_OBJT_JETP_DYNM_STBL(uint8_t *data, size_t size) {
    if (size < 4)
        return;
    ByteStream bs(data, size);
    this->stability_gain = bs.ReadFixedFloatLE();
}
void RSEntity::parseREAL_OBJT_JETP_DYNM_ATMO(uint8_t *data, size_t size) {
    if (size < 2)
        return;
    ByteStream bs(data, size);
    this->drag = bs.ReadUShort();
    if (size >= 4) {
        ByteStream fixed(data, size);
        this->parasite_drag = fixed.ReadFixedFloatLE();
    }
}
void RSEntity::parseREAL_OBJT_JETP_DYNM_GRAV(uint8_t *data, size_t size) {
    this->gravity = true;
}
void RSEntity::parseREAL_OBJT_JETP_DYNM_THRS(uint8_t *data, size_t size) {
    if (size < 6)
        return;
    ByteStream bs(data, size);
    if (size == 6 || size == 7 || size == 8) {
        this->thrust_in_newton = (int32_t) bs.ReadFixedFloatLE();
        /* octets restants (decodes cette session, cf. DATA_MODEL.md §6.2 "Poussee") :
           fraction MIL, fraction a l'altitude de reference, echelle de l'altitude de coupure */
        size_t remaining = size - 4;
        if (remaining >= 1)
            this->thrust_mil_fraction = bs.ReadByte() / 256.0f;
        if (remaining >= 2)
            this->thrust_ref_alt_fraction = bs.ReadByte() / 256.0f;
        if (remaining >= 3)
            this->thrust_cutoff_alt_raw = bs.ReadByte();
    }
    
}
void RSEntity::parseREAL_OBJT_JETP_DYNM_JDYN(uint8_t *data, size_t size) {
    if (size < 73)
        return;
    ByteStream bs(data, size);
    JDYN *dyn = new JDYN();
    dyn->fuel_capacity = (int)bs.ReadFixedFloatLE();
    dyn->sfc = bs.ReadFixedFloatLE();
    dyn->drag_airbrake = bs.ReadFixedFloatLE();
    dyn->drag_gear = bs.ReadFixedFloatLE();
    dyn->ground_moment_1 = bs.ReadFixedFloatLE();
    dyn->ground_moment_2 = bs.ReadFixedFloatLE();
    dyn->rate_limit_dps = bs.ReadFixedFloatLE();
    dyn->max_turn_rate_dps = bs.ReadFixedFloatLE();
    dyn->stall_alpha_deg = bs.ReadByte();
    dyn->wing_incidence_deg = bs.ReadByte();
    dyn->flap_lift_increment_deg = bs.ReadByte();
    dyn->stall_speed_ms = bs.ReadFixedFloatLE();
    dyn->max_speed_ms = bs.ReadFixedFloatLE();
    dyn->max_bank_deg = bs.ReadByte();
    dyn->pitch_rate_limit_dps = bs.ReadByte();
    dyn->pitch_margin_deg = bs.ReadByte();
    dyn->control_speed_ms = bs.ReadFixedFloatLE();
    dyn->induced_drag_k = bs.ReadFixedFloatLE();
    dyn->lift_gain = bs.ReadFixedFloatLE();
    dyn->pitch_stick_gain = bs.ReadByte();
    dyn->yaw_authority = bs.ReadByte();
    dyn->max_g = bs.ReadByte();
    dyn->ai_speed_max = bs.ReadShort();
    dyn->ai_speed_min = bs.ReadShort();
    dyn->ai_speed_cruise = bs.ReadShort();
    dyn->ai_engage_range = bs.ReadFixedFloatLE();
    dyn->ai_unknown_8a = bs.ReadByte();
    dyn->ai_decision_weight = bs.ReadByte();
    delete this->jdyn;
    this->jdyn = dyn;
}
void RSEntity::parseREAL_OBJT_JETP_WEAP(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DCOY"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_DCOY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["WPNS"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_WPNS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["HPTS"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_HPTS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DAMG"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_DAMG, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_JETP_WEAP_INFO(uint8_t *data, size_t size) {
    if (size < 6) {
        return;
    }
    ByteStream stream(data, size);
    this->lock_range = (float)stream.ReadInt32LE();
    this->lock_cone = (float)stream.ReadShort();
}
void RSEntity::parseREAL_OBJT_JETP_WEAP_DCOY(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->chaff_count = stream.ReadUShort();
    this->flare_count = stream.ReadUShort();
    printf("ENTITY: DCOY paillettes %d, fusees %d\n", this->chaff_count, this->flare_count);
}
void RSEntity::parseREAL_OBJT_JETP_WEAP_WPNS(uint8_t *data, size_t size) {
    if (size < 10)
        return;
    size_t nb_weap = 0;
    nb_weap = size / 10;
    ByteStream bs(data, size);  

    for (size_t i = 0; i < nb_weap; i++) {
        WEAPS *htps = new WEAPS();
        htps->nb_weap = bs.ReadShort();
        htps->name = bs.ReadString(8);
        std::transform(htps->name.begin(), htps->name.end(), htps->name.begin(), ::toupper);
        std::string tmpname = assetsManager.object_root_path + htps->name + ".IFF";
        RSEntity *objct = new RSEntity();
        this->children.push_back(objct);
        TreEntry *entry = assetsManager.GetEntryByName(tmpname);
        if (entry != nullptr) {
            objct->InitFromRAM(entry->data, entry->size, tmpname);
            htps->objct = objct;
        }
        this->addWeapon(htps);
    }
}
void RSEntity::parseREAL_OBJT_JETP_WEAP_HPTS(uint8_t *data, size_t size) {
    if (size < 13)
        return;
    size_t nb_hpts = size / 13;
    ByteStream bs(data, size);
    for (size_t i = 0; i < nb_hpts; i++) {
        HPTS *hpts = new HPTS();
        hpts->id = bs.ReadByte();
        hpts->x = bs.ReadFixedFloatLE();
        hpts->z = bs.ReadFixedFloatLE();
        hpts->y = bs.ReadFixedFloatLE();
        this->hpts.push_back(hpts);
    }
}
void RSEntity::parseREAL_OBJT_JETP_WEAP_DAMG(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["SYSM"] =
        std::bind(&RSEntity::parseREAL_OBJT_JETP_WEAP_DAMG_SYSM, this, std::placeholders::_1, std::placeholders::_2);
}
void RSEntity::parseREAL_OBJT_JETP_WEAP_DAMG_SYSM(uint8_t *data, size_t size) {
    if (size < 2)
        return;
    ByteStream bs(data, size);

    this->life = bs.ReadShort();
    size_t nb_sysm = this->life;
    printf("ENTITY: SYSM %zu composants annonces, %zu enregistrements presents\n", nb_sysm, (size - 2) / 18);
    this->health = 0;
    for (size_t i = 0; i < nb_sysm; i++) {
        uint16_t pv = bs.ReadShort();
        std::string sub_system = bs.ReadString(8);
        std::string main_system = bs.ReadString(8);
        this->sysm[main_system][sub_system] = pv;
        this->health += pv;
    }
}
void RSEntity::parseREAL_OBJT_EXTE(uint8_t *data, size_t size) {
    if (size < 7) {
        return;
    }
    ByteStream stream(data, size);
    this->extent_radius = stream.ReadFixedFloatLE();
    int count = stream.ReadUShort();
    stream.ReadByte();
    size_t offset = 7;
    for (int i = 0; i < count && offset + 33 <= size; i++) {
        if (stream.ReadByte() != 'B') {
            return;
        }
        HitBox box;
        std::string name = stream.ReadString(8);
        box.zone = name.c_str();
        for (int axis = 0; axis < 3; axis++) {
            float first = stream.ReadFixedFloatLE();
            float second = stream.ReadFixedFloatLE();
            box.minimum[axis] = (std::min)(first, second);
            box.maximum[axis] = (std::max)(first, second);
        }
        this->hit_boxes.push_back(box);
        offset += 33;
    }
}
void RSEntity::parseREAL_OBJT_RNWY(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    this->entity_type = EntityType::rnwy;
    handlers["TRGT"] = std::bind(&RSEntity::parseREAL_OBJT_JETP_TRGT, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["POLY"] = std::bind(&RSEntity::parseREAL_APPR_POLY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AFTB"] = std::bind(&RSEntity::parseREAL_APPR_POLY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ANIM"] = std::bind(&RSEntity::parseREAL_APPR_ANIM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DIST"] = std::bind(&RSEntity::parseREAL_APPR_DIST, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRCR"] = std::bind(&RSEntity::parseREAL_APPR_TRCR, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_TRCR(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_APPR_TRCR_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_TRCR_INFO(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->tracer_head_color = stream.ReadByte();
    this->tracer_tail_color = stream.ReadByte();
    printf("ENTITY: apparence TRCR, couleurs %d et %d\n", this->tracer_head_color, this->tracer_tail_color);
}
void RSEntity::parseREAL_APPR_POLY(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_APPR_POLY_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["AINF"] = std::bind(&RSEntity::parseREAL_APPR_POLY_AINF, this, std::placeholders::_1, std::placeholders::_2);
    handlers["VERT"] = std::bind(&RSEntity::parseREAL_APPR_POLY_VERT, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DETA"] = std::bind(&RSEntity::parseREAL_APPR_POLY_DETA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TRIS"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["QUAD"] = std::bind(&RSEntity::parseREAL_APPR_POLY_QUAD, this, std::placeholders::_1, std::placeholders::_2);
    handlers["ATTR"] = std::bind(&RSEntity::parseREAL_APPR_POLY_ATTR, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TXMS"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_TXMS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LNTH"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_LNTH, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_POLY_TRIS_LNTH(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_APPR_POLY_INFO(uint8_t *data, size_t size) {}
// readObject (OV4BF5) : int32 rayon de l'objet en 24.8, puis uint16 nombre d'images d'animation
void RSEntity::parseREAL_APPR_POLY_AINF(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    this->model_radius = (float)stream.ReadInt32LE() / 256.0f;
}
void RSEntity::parseREAL_APPR_POLY_VERT(uint8_t *data, size_t size) {
    if (size < 12)
        return;
    ByteStream stream(data, size);
    size_t numVertice = size / 12;
    for (int i = 0; i < numVertice; i++) {
        Point3D vertex;

        vertex.z = stream.ReadFixedFloatLE();
        vertex.x = stream.ReadFixedFloatLE();
        vertex.y = stream.ReadFixedFloatLE();

        AddVertex(&vertex);
    }
}
void RSEntity::parseREAL_APPR_POLY_DETA(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["LVL0"] = std::bind(&RSEntity::parseREAL_APPR_POLY_DETA_LVLX, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LVL1"] = std::bind(&RSEntity::parseREAL_APPR_POLY_DETA_LVLX, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LVL2"] = std::bind(&RSEntity::parseREAL_APPR_POLY_DETA_LVLX, this, std::placeholders::_1, std::placeholders::_2);
    handlers["LVL3"] = std::bind(&RSEntity::parseREAL_APPR_POLY_DETA_LVLX, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_POLY_DETA_LVLX(uint8_t *data, size_t size) {
    if (size < 4)
        return;
    ByteStream stream(data, size);
    Lod lod;

    lod.numTriangles = static_cast<uint16_t>((size - 4) / 2);
    lod.dist = stream.ReadUInt32LE();

    for (int i = 0; i < lod.numTriangles; i++) {
        lod.triangleIDs[i] = stream.ReadUShort();
    }

    AddLod(&lod);
}
void RSEntity::parseREAL_APPR_POLY_ATTR(uint8_t *data, size_t size) {
    if (size < 9)
        return;
    size_t num_attr = size / 9;
    ByteStream stream(data, size);
    std::unordered_map<char, uint16_t> compteurs = {{'L', 0}, {'T', 0}, {'Q', 0}};
    for (size_t i = 0; i < num_attr; i++) {
        Attr *attr = new Attr();
        uint16_t id = stream.ReadUShort();
        attr->type = stream.ReadByte();
        attr->id = compteurs[attr->type]++;
        attr->props1 = stream.ReadByte();
        attr->props2 = stream.ReadByte();
        this->attrs[id] = attr;
        if (attr->type == 'T' && attr->id < this->triangles.size()) {
            this->triangles[attr->id].flags[2] = attr->props2;
        }
        stream.ReadByte();
        stream.ReadByte();
        stream.ReadByte();
        stream.ReadByte();
    }
}
void RSEntity::parseREAL_APPR_POLY_TRIS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["VTRI"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_VTRI, this, std::placeholders::_1, std::placeholders::_2);
    handlers["FACE"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_FACE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TXMS"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_TXMS, this, std::placeholders::_1, std::placeholders::_2);
    handlers["UVXY"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_UVXY, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MAPS"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_MAPS, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}

void RSEntity::parseREAL_APPR_POLY_TRIS_VTRI(uint8_t *data, size_t size) {
    if (size < 8)
        return;
    size_t numTriangle = size / 8;
    ByteStream stream(data, size);

    Triangle triangle;
    for (int i = 0; i < numTriangle; i++) {

        triangle.property = stream.ReadByte();

        triangle.ids[0] = stream.ReadByte();
        triangle.ids[1] = stream.ReadByte();
        triangle.ids[2] = stream.ReadByte();

        triangle.color = stream.ReadByte();

        triangle.flags[0] = stream.ReadByte();
        triangle.flags[1] = stream.ReadByte();
        triangle.flags[2] = stream.ReadByte();

        AddTriangle(&triangle);
    }
}
void RSEntity::parseREAL_APPR_POLY_TRIS_FACE(uint8_t *data, size_t size) {
    if (size < 8)
        return;
    size_t numTriangle = size / 8;
    ByteStream stream(data, size);

    Triangle triangle{};
    for (int i = 0; i < numTriangle; i++) {
        triangle.property = stream.ReadByte();
        triangle.color = stream.ReadByte();
        triangle.ids[0] = stream.ReadUShort();
        triangle.ids[1] = stream.ReadUShort();
        triangle.ids[2] = stream.ReadUShort();

        AddTriangle(&triangle);
    }
}
void RSEntity::parseREAL_APPR_POLY_TRIS_TXMS(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_TXMS_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TXMP"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_TXMS_TXMP, this, std::placeholders::_1, std::placeholders::_2);
    handlers["TXMA"] = std::bind(&RSEntity::parseREAL_APPR_POLY_TRIS_TXMS_TXMA, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_POLY_TRIS_TXMS_INFO(uint8_t *data, size_t size) {}
void RSEntity::guessTextureLines(const uint8_t *half, uint8_t *pixels, int width, int lines) {
    if (!Config::instance().getBool("Video", "guess_texture_lines", true)) {
        return;
    }
    const VGAPalette *palette = guessPalette(this->assetsManager);
    if (palette == nullptr) {
        return;
    }
    for (int line = 0; line < lines - 1; line++) {
        for (int x = 0; x < width; x++) {
            pixels[(line * 2 + 1) * width + x] = guessPixel(palette, half, width, lines, x, line);
        }
    }
}
void RSEntity::parseREAL_APPR_POLY_TRIS_TXMS_TXMP(uint8_t *data, size_t size) {
    if (size < 14)
        return;
    ByteStream stream(data, size);

    RSImage *image = new RSImage();

    char name[9];

    for (int i = 0; i < 8; i++)
        name[i] = stream.ReadByte();

    uint32_t width = stream.ReadShort();
    uint32_t height = stream.ReadShort();

    image->Create(name, width, height, 0);
    uint8_t *src = stream.GetPosition();
    uint8_t *pic_data = nullptr;
    size_t csize = 0;
    if (src[0]=='L' && src[1]=='Z'){
        LZBuffer lzbuffer;
        pic_data = lzbuffer.DecodeLZW(src+2,size-14,csize);
        src = pic_data;
    } else if (src[0]=='P' && src[1]=='+'){
        PKWareDecompressor pkware;
        size_t remain = size - ((src+2) - data);
        size_t byte_read = 0;
        uint8_t *temp_data = pkware.DecompressPKWare(src+2,remain,csize);
        
        // Doubler chaque ligne
        size_t source_height = csize / width;
        size_t new_size = width * source_height * 2;
        size_t real_size = width * height;
        pic_data = (uint8_t*)malloc(width * height);
        size_t line = 0;
        for (line = 0; line < source_height; line++) {
            size_t src_offset = line * width;
            size_t dst_offset = line * width * 2;
            
            // Copier la ligne deux fois
            memcpy(pic_data + dst_offset, temp_data + src_offset, width);
            memcpy(pic_data + dst_offset + width, temp_data + src_offset, width);
        }
        this->guessTextureLines(temp_data, pic_data, (int)width, (int)source_height);
        if (line*2 < height) {
            // Si la hauteur cible est plus grande, remplir le reste avec des zéros
            memset(pic_data + line*2 * width, 0, (height - line*2) * width);
        }
        free(temp_data);
        csize = real_size;
        src = pic_data;
        image->flags = 1;
    }
    
    if (csize == width * height || pic_data == nullptr) {
        image->UpdateContent(src);
    } else {
        image->UpdateContent(src, csize);
    }
    if (image->flags == 1) {
        free(pic_data);
    }
    
    AddImage(image);
}
void RSEntity::parseREAL_APPR_POLY_TRIS_TXMS_TXMA(uint8_t *data, size_t size) {
    if (size < 14)
        return;
    ByteStream stream(data, size);

    RSImage *image = new RSImage();

    char name[9];

    for (int i = 0; i < 8; i++)
        name[i] = stream.ReadByte();

    uint32_t width = stream.ReadShort();
    uint32_t height = stream.ReadShort();
    uint16_t nbframe = stream.ReadShort();
    
    
    uint8_t *src = stream.GetPosition();
    
    uint8_t *pic_data = nullptr;
    size_t csize = 0;
    if (src[0]=='L' && src[1]=='Z'){
        image->Create(name, width, height*nbframe, 0);
        image->nbframes = nbframe;
        LZBuffer lzbuffer;
        size_t remain = size - ((src+4) - data);
        size_t byte_read = 0;
        pic_data = lzbuffer.DecodeLZW(src+4,remain,csize);
        if (pic_data == nullptr) {
            printf("Error decoding image %s\n", name);
            return;
        }
        src = pic_data;
        image->UpdateContent(src);
        image->width = width;
        image->height = height;
        AddImage(image);
    }  else if (src[0]=='P' && src[1]=='+'){
        stream.ReadByte();
        stream.ReadByte();
        size_t next_frame_offset = 0;
        uint8_t *frame_data = nullptr;
        frame_data = (uint8_t*)malloc(width * height * nbframe);
        size_t remaind_bytes = size - 16;
        int current_frame_index = 0;
        while (remaind_bytes > 0) {
            uint16_t next_frame_offset = stream.ReadShort();
            PKWareDecompressor pkware;
            size_t remain = size - ((src+2) - data);
            std::vector<uint8_t> picture_pkware = stream.ReadBytes(next_frame_offset);
            size_t byte_read = 0;
            uint8_t *temp_data = pkware.DecompressPKWare(picture_pkware.data(),next_frame_offset,csize);
            size_t source_height = csize / width;
            size_t new_size = width * source_height * 2;
            size_t real_size = width * height;
            pic_data = (uint8_t*)malloc(width * height);
            size_t line = 0;
            for (line = 0; line < source_height; line++) {
                size_t src_offset = line * width;
                size_t dst_offset = line * width * 2;
                
                // Copier la ligne deux fois
                memcpy(pic_data + dst_offset, temp_data + src_offset, width);
                memcpy(pic_data + dst_offset + width, temp_data + src_offset, width);
            }
            this->guessTextureLines(temp_data, pic_data, (int)width, (int)source_height);
            if (line*2 < height) {
                // Si la hauteur cible est plus grande, remplir le reste avec des zéros
                memset(pic_data + line*2 * width, 0, (height - line*2) * width);
            }
            memcpy(frame_data + current_frame_index * width * height, pic_data, width * height);
            free(pic_data);
            free(temp_data);
            char a = stream.ReadByte();
            char b = stream.ReadByte();
            remaind_bytes -= (next_frame_offset + 4);
            if (a == 'P' && b == '+') {
                current_frame_index++;
            } else {
                // On a atteint la fin des frames
                remaind_bytes = 0;
            }
            image->flags = 1;
        }
        image->Create(name, width, height*nbframe, 0);
        image->nbframes = nbframe;
        image->UpdateContent(frame_data);
        image->width = width;
        image->height = height;
        AddImage(image);
        free(frame_data);
        
    } else {
        image->Create(name, width, height*nbframe, 0);
        image->nbframes = nbframe;
        image->UpdateContent(src);
        image->width = width;
        image->height = height;
        AddImage(image);
    }
    
    
}
void RSEntity::parseREAL_APPR_POLY_TRIS_UVXY(uint8_t *data, size_t size) {
    if (size < 8)
        return;
    ByteStream stream(data, size);

    size_t numEntries = size / 8;

    uvxyEntry uvEntry;
    for (size_t i = 0; i < numEntries; i++) {

        uvEntry.triangleID = stream.ReadByte();
        uvEntry.textureID = stream.ReadByte();

        uvEntry.uvs[0].u = stream.ReadByte();
        uvEntry.uvs[0].v = stream.ReadByte();

        uvEntry.uvs[1].u = stream.ReadByte();
        uvEntry.uvs[1].v = stream.ReadByte();

        uvEntry.uvs[2].u = stream.ReadByte();
        uvEntry.uvs[2].v = stream.ReadByte();

        AddUV(&uvEntry);
    }
}
void RSEntity::parseREAL_APPR_POLY_TRIS_MAPS(uint8_t *data, size_t size) {
    if (size < 16)
        return;
    ByteStream stream(data, size);

    size_t numEntries = size / 16;

    uvxyEntry uvEntry;
    for (size_t i = 0; i < numEntries; i++) {

        uvEntry.triangleID = stream.ReadUShort();
        uvEntry.textureID = stream.ReadUShort();

        uvEntry.uvs[0].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry.uvs[0].v = stream.ReadByte();
        stream.ReadByte();
        uvEntry.uvs[1].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry.uvs[1].v = stream.ReadByte();
        stream.ReadByte();

        uvEntry.uvs[2].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry.uvs[2].v = stream.ReadByte();
        stream.ReadByte();

        AddUV(&uvEntry);
    }
}
void RSEntity::parseREAL_APPR_POLY_QUAD(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    
    handlers["FACE"] = std::bind(&RSEntity::parseREAL_APPR_POLY_QUAD_FACE, this, std::placeholders::_1, std::placeholders::_2);
    handlers["MAPS"] = std::bind(&RSEntity::parseREAL_APPR_POLY_QUAD_MAPS, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}

void RSEntity::parseREAL_APPR_POLY_QUAD_FACE(uint8_t *data, size_t size) {
    if (size < 10)
        return;
    size_t numQuad = size / 10;
    ByteStream stream(data, size);
    
    Quads *q;
    for (int i = 0; i < numQuad; i++) {
        uint8_t property = stream.ReadByte();
        uint8_t color = stream.ReadByte();
        uint16_t verts[4];
        verts[0] = stream.ReadUShort();
        verts[1] = stream.ReadUShort();
        verts[2] = stream.ReadUShort();
        verts[3] = stream.ReadUShort();

        q = new Quads();
        q->property = property;
        q->color = color;
        q->ids[0] = verts[0];
        q->ids[1] = verts[1];
        q->ids[2] = verts[2];
        q->ids[3] = verts[3];
        quads.push_back(q);
    }
}
void RSEntity::parseREAL_APPR_POLY_QUAD_MAPS(uint8_t *data, size_t size) {
    if (size < 20)
        return;
    ByteStream stream(data, size);

    size_t numEntries = size / 20;

    qmapuvxyEntry *uvEntry;
    for (size_t i = 0; i < numEntries; i++) {
        uvEntry = new qmapuvxyEntry();
        uvEntry->triangleID = stream.ReadUShort();
        uvEntry->textureID = stream.ReadUShort();

        uvEntry->uvs[0].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry->uvs[0].v = stream.ReadByte();
        stream.ReadByte();
        uvEntry->uvs[1].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry->uvs[1].v = stream.ReadByte();
        stream.ReadByte();

        uvEntry->uvs[2].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry->uvs[2].v = stream.ReadByte();
        stream.ReadByte();

        uvEntry->uvs[3].u = stream.ReadByte();
        stream.ReadByte();
        uvEntry->uvs[3].v = stream.ReadByte();
        stream.ReadByte();
        this->qmapuvs.push_back(uvEntry);
    }
}
void RSEntity::parseREAL_APPR_DIST(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["SHAP"] = std::bind(&RSEntity::parseREAL_APPR_ANIM_SHAP, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_ANIM(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;

    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_APPR_ANIM_INFO, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SEQU"] = std::bind(&RSEntity::parseREAL_APPR_ANIM_SEQU, this, std::placeholders::_1, std::placeholders::_2);
    handlers["SHAP"] = std::bind(&RSEntity::parseREAL_APPR_ANIM_SHAP, this, std::placeholders::_1, std::placeholders::_2);

    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_APPR_ANIM_INFO(uint8_t *data, size_t size) {
    if (size < 4) {
        return;
    }
    ByteStream bs(data, size);
    bs.ReadUShort();
    this->anim_size = (float)bs.ReadUShort();
}
void RSEntity::parseREAL_APPR_ANIM_SEQU(uint8_t *data, size_t size) {}
void RSEntity::parseREAL_APPR_ANIM_SHAP(uint8_t *data, size_t size) {
    if (size < 1) {
        return;
    }
    ByteStream bs(data, size);
    std::vector<uint8_t> magic = bs.ReadBytes(2);
    PakEntry entry;
    entry.data = (uint8_t *)malloc(size);
    memcpy(entry.data, data, size);
    entry.size = size;
    entry.type = 0;
    if (magic.size() == 2 && magic[0] == 'L' && magic[1] == 'Z') {
        free(entry.data);
        uint32_t announced = bs.ReadUInt32LE();
        LZBuffer lz;
        size_t csize = 0;
        entry.data = lz.DecodeLZW(bs.GetPosition(), size - bs.GetCurrentPosition(), csize);
        entry.size = csize;
        if (csize != announced) {
            printf("RSEntity: %s, images d'animation : %zu octets decompresses, %u annonces\n", this->name.c_str(), csize, announced);
        }
    } else {
        this->animation_data.push_back(entry.data);
    }
    RSImageSet *img_set = new RSImageSet();
    img_set->InitFromPakEntry(&entry);
    printf("RSEntity: %s, images d'animation : %zu images, %zu palettes\n", this->name.c_str(), img_set->sequence.size(), img_set->palettes.size());
    
    RSPalette palette;
    
    TreEntry *entries = (TreEntry *)assetsManager.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    if (entries != nullptr) {
        palette.initFromFileRam(entries->data, entries->size);
    } else {
        FileData *f = assetsManager.GetFileData("PALETTE.IFF");
        if (f != nullptr) {
            palette.initFromFileData(f);
        }
    }

    for (size_t k = 0; k < img_set->sequence.size(); k++) {
        RLEShape *img = img_set->shapes[k + 1];
        Texture *tex = new Texture();
        tex->width = img->GetWidth();
        tex->height = img->GetHeight();
        img->position.x = 0;
        img->position.y = 0;
        img->buffer_size.x = (int32_t) tex->width;
        img->buffer_size.y = (int32_t) tex->height;
        size_t imgsize = tex->width*tex->height;
        uint8_t *imgdata = (uint8_t *)malloc(imgsize);
        memset(imgdata, 255, imgsize);
        size_t byteRead = 0;
        img->Expand(imgdata, &byteRead);
        if (byteRead > imgsize) {
            printf("RLEShape::Expand failed\n");
        }
        
        tex->data = (uint8_t *)malloc(imgsize*4);
        memset(tex->data, 255, imgsize*4);
        uint8_t *dst = tex->data;
        long checksum = 0;
        for (size_t j = 0; j < imgsize; j++) {
            Texel *rgba = palette.GetColorPalette()->GetRGBColor(imgdata[j]);
            if (imgdata[j] == 255) {
                rgba->a = 0;
            }
            if (rgba->a == 255 && rgba->r == 211 && rgba->g == 211 && rgba->b == 211) {
                rgba->a = 0;
            }
            dst[0] = rgba->r;
            dst[1] = rgba->g;
            dst[2] = rgba->b;
            dst[3] = rgba->a;
            dst += 4;
        }
        free(imgdata);
        tex->initialized = false;
        this->animations.push_back(tex);
    }
    this->images_set.push_back(img_set);
}
void RSEntity::parseREAL_OBJT_EXPL(uint8_t *data, size_t size) {
    this->entity_type = EntityType::explosion;
}
void RSEntity::parseREAL_OBJT_OMOB(uint8_t *data, size_t size) {
    this->entity_type = EntityType::object_mobile;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_EJEC(uint8_t *data, size_t size) {
    this->entity_type = EntityType::object_mobile;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DATA"] = std::bind(&RSEntity::parseREAL_OBJT_EJEC_DATA, this, std::placeholders::_1, std::placeholders::_2);
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_EJEC_DATA(uint8_t *data, size_t size) {
    if (size < 13) {
        return;
    }
    ByteStream stream(data, size);
    this->eject_speed = stream.ReadFixedFloatLE();
    this->release_delay = stream.ReadFixedFloatLE();
    this->release_height = (float)stream.ReadInt32LE();
    this->release_object.assign((const char *)data + 12, strnlen((const char *)data + 12, size - 12));
}
void RSEntity::parseREAL_OBJT_DEBR(uint8_t *data, size_t size) {
    this->entity_type = EntityType::debris;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["DYNM"] = std::bind(&RSEntity::parseREAL_OBJT_MISS_DYNM, this, std::placeholders::_1, std::placeholders::_2);
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_OBJT_DEBR_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_DEBR_INFO(uint8_t *data, size_t size) {
    if (size < 2) {
        return;
    }
    ByteStream bs(data, size);
    this->debris_life_frames = bs.ReadUShort();
}
void RSEntity::parseREAL_OBJT_SMKG(uint8_t *data, size_t size) {
    this->entity_type = EntityType::destroyed_object;
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t *data, size_t size)>> handlers;
    handlers["INFO"] = std::bind(&RSEntity::parseREAL_OBJT_SMKG_INFO, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}
void RSEntity::parseREAL_OBJT_SMKG_INFO(uint8_t *data, size_t size) {
    this->has_smoke_generator = true;
    this->smoke_generator = readSmokeGeneratorInfo(data, size);
}