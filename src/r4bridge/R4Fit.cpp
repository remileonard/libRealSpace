//
//  R4Fit.cpp
//  libRealSpace
//
#include "R4Fit.h"

#include "../realspace/RSEntity.h"

#include "r4/axes.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <utility>
#include <vector>

namespace r4bridge {

namespace {

constexpr int kSamples = 800;
// fewer points for the 24 trials, all for the translation
constexpr int kTrialSamples = 200;

struct Triangle3 {
    r4::Vec3 a;
    r4::Vec3 b;
    r4::Vec3 c;
};

// numbers from 0 to 1, not included, the same at each start
class SampleRandom {
public:
    float next() {
        this->seed = this->seed * 1664525u + 1013904223u;
        return (float)(this->seed >> 8) / 16777216.0f;
    }

private:
    uint32_t seed{12345};
};

// points on the triangles, by their area, the same at each load
std::vector<r4::Vec3> samples(const std::vector<Triangle3> &triangles, int count) {
    std::vector<r4::Vec3> out;
    std::vector<double> area;
    double total = 0;
    for (const Triangle3 &t : triangles) {
        total += 0.5 * r4::length(r4::cross(t.b - t.a, t.c - t.a));
        area.push_back(total);
    }
    if (total <= 0) {
        return out;
    }
    SampleRandom random;
    for (int i = 0; i < count; i++) {
        const double at = random.next() * total;
        const size_t k = std::min(area.size() - 1, (size_t)(std::lower_bound(area.begin(), area.end(), at) - area.begin()));
        float u = random.next();
        float v = random.next();
        if (u + v > 1) {
            u = 1 - u;
            v = 1 - v;
        }
        const Triangle3 &t = triangles[k];
        out.push_back(t.a + (t.b - t.a) * u + (t.c - t.a) * v);
    }
    return out;
}

r4::Vec3 entityPoint(const RSEntity &e, uint16_t index) {
    const Point3D &p = e.vertices[index];
    return {p.x, p.y, p.z};
}

std::vector<Triangle3> entityTriangles(const RSEntity &e) {
    std::vector<Triangle3> out;
    for (const Triangle &t : e.triangles) {
        if (t.ids[0] < e.vertices.size() && t.ids[1] < e.vertices.size() && t.ids[2] < e.vertices.size()) {
            out.push_back({entityPoint(e, t.ids[0]), entityPoint(e, t.ids[1]), entityPoint(e, t.ids[2])});
        }
    }
    for (const Quads *q : e.quads) {
        if (q && q->ids[0] < e.vertices.size() && q->ids[1] < e.vertices.size() && q->ids[2] < e.vertices.size() && q->ids[3] < e.vertices.size()) {
            out.push_back({entityPoint(e, q->ids[0]), entityPoint(e, q->ids[1]), entityPoint(e, q->ids[2])});
            out.push_back({entityPoint(e, q->ids[0]), entityPoint(e, q->ids[2]), entityPoint(e, q->ids[3])});
        }
    }
    return out;
}

r4::Vec3 meshPoint(const r4::assets::Mesh &mesh, const r4::Mat4 &world, uint32_t index) {
    return r4::Vec3(world * r4::Vec4(mesh.vertices[index].position, 1.0f));
}

// the triangles of the meshes through the nodes, the finest child of a LOD, in libRealSpace's axes (the root turned back to Y up)
class ModelTriangles {
public:
    explicit ModelTriangles(const r4::assets::Model &model) : model(model) {
    }

    std::vector<Triangle3> collect() {
        this->visit(0, r4::axes::toYUpMatrix());
        return this->triangles;
    }

private:
    void visit(int index, const r4::Mat4 &parent);
    void addMesh(const r4::assets::Mesh &mesh, const r4::Mat4 &world);

    const r4::assets::Model &model;
    std::vector<Triangle3> triangles;
};

void ModelTriangles::visit(int index, const r4::Mat4 &parent) {
    if (index < 0 || index >= (int)this->model.nodes.size()) {
        return;
    }
    const r4::assets::Node &node = this->model.nodes[index];
    const r4::Mat4 world = parent * node.local;
    for (int m : node.meshes) {
        if (m >= 0 && m < (int)this->model.meshes.size()) {
            this->addMesh(this->model.meshes[m], world);
        }
    }
    if (node.kind == r4::assets::NodeKind::LOD && !node.children.empty()) {
        this->visit(node.children[0], world);
        return;
    }
    for (int child : node.children) {
        this->visit(child, world);
    }
}

void ModelTriangles::addMesh(const r4::assets::Mesh &mesh, const r4::Mat4 &world) {
    if (mesh.primitive != r4::assets::Primitive::TRIANGLES) {
        return;
    }
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
        this->triangles.push_back({meshPoint(mesh, world, mesh.indices[i]), meshPoint(mesh, world, mesh.indices[i + 1]), meshPoint(mesh, world, mesh.indices[i + 2])});
    }
}

struct Bounds {
    r4::Vec3 lo{std::numeric_limits<float>::max()};
    r4::Vec3 hi{-std::numeric_limits<float>::max()};
    void add(r4::Vec3 p) {
        lo = r4::min(lo, p);
        hi = r4::max(hi, p);
    }
    r4::Vec3 size() const {
        return hi - lo;
    }
    r4::Vec3 center() const {
        return (lo + hi) * 0.5f;
    }
};

float nearest(const std::vector<r4::Vec3> &points, r4::Vec3 p, r4::Vec3 *to = nullptr) {
    float best = std::numeric_limits<float>::max();
    for (const r4::Vec3 &q : points) {
        const r4::Vec3 d = q - p;
        const float d2 = r4::dot(d, d);
        if (d2 < best) {
            best = d2;
            if (to) {
                *to = q;
            }
        }
    }
    return std::sqrt(best);
}

// the mean distance of each set to the other
float distance(const std::vector<r4::Vec3> &a, const std::vector<r4::Vec3> &b, int count) {
    double sum = 0;
    int n = 0;
    for (int i = 0; i < (int)a.size() && i < count; i++, n++) {
        sum += nearest(b, a[i]);
    }
    for (int i = 0; i < (int)b.size() && i < count; i++, n++) {
        sum += nearest(a, b[i]);
    }
    return n ? (float)(sum / n) : std::numeric_limits<float>::max();
}

// the order of the pulls of the points, by distance
bool isNearer(const std::pair<float, r4::Vec3> &a, const std::pair<float, r4::Vec3> &b) {
    return a.first < b.first;
}

const char *axisName(int axis, bool negative) {
    static const char *names[2][3] = {{"+x", "+y", "+z"}, {"-x", "-y", "-z"}};
    return names[negative ? 1 : 0][axis];
}

} // namespace

Fit fitReplacement(const RSEntity &entity, const r4::assets::Model &model) {
    Fit fit;
    const std::vector<Triangle3> targetTriangles = entityTriangles(entity);
    const std::vector<Triangle3> sourceTriangles = ModelTriangles(model).collect();
    const std::vector<r4::Vec3> target = samples(targetTriangles, kSamples);
    const std::vector<r4::Vec3> source = samples(sourceTriangles, kSamples);
    if (target.empty() || source.empty()) {
        fit.report = "no surface to fit";
        return fit;
    }
    // the bounds of the corners of the triangles, not of the points: the length is the full one
    Bounds tb;
    for (const Triangle3 &t : targetTriangles) {
        tb.add(t.a);
        tb.add(t.b);
        tb.add(t.c);
    }
    Bounds sourceBounds;
    for (const Triangle3 &t : sourceTriangles) {
        sourceBounds.add(t.a);
        sourceBounds.add(t.b);
        sourceBounds.add(t.c);
    }
    // the length: the longest side of the entity
    const r4::Vec3 ts = tb.size();
    const int lengthAxis = ts.x >= ts.y && ts.x >= ts.z ? 0 : (ts.y >= ts.z ? 1 : 2);
    float bestCost = std::numeric_limits<float>::max();
    r4::Mat4 bestTurn(1.0f);
    float bestScale = 1;
    r4::Vec3 bestShift{0.0f};
    int bestAxes[3] = {0, 1, 2};
    bool bestSigns[3] = {false, false, false};
    const int permutations[6][3] = {{0, 1, 2}, {0, 2, 1}, {1, 0, 2}, {1, 2, 0}, {2, 0, 1}, {2, 1, 0}};
    for (const auto &perm : permutations) {
        for (int signs = 0; signs < 8; signs++) {
            // row i of the turn: the axis of the game i takes the axis perm[i] of the model, with its sign
            r4::Mat4 turn(0.0f);
            turn[3][3] = 1;
            for (int i = 0; i < 3; i++) {
                turn[perm[i]][i] = (signs >> i & 1) ? -1.0f : 1.0f;
            }
            if (glm::determinant(turn) < 0) {
                continue;
            }
            std::vector<r4::Vec3> turned;
            for (const r4::Vec3 &p : source) {
                turned.push_back(r4::Vec3(turn * r4::Vec4(p, 1.0f)));
            }
            // the turn of an axis to an axis: the corners of the bounds are turned bounds
            Bounds sb;
            sb.add(r4::Vec3(turn * r4::Vec4(sourceBounds.lo, 1.0f)));
            sb.add(r4::Vec3(turn * r4::Vec4(sourceBounds.hi, 1.0f)));
            const float sourceLength = sb.size()[lengthAxis];
            if (sourceLength <= 0) {
                continue;
            }
            const float scale = ts[lengthAxis] / sourceLength;
            const r4::Vec3 shift = tb.center() - sb.center() * scale;
            for (r4::Vec3 &p : turned) {
                p = p * scale + shift;
            }
            const float cost = distance(turned, target, kTrialSamples);
            if (cost < bestCost) {
                bestCost = cost;
                bestTurn = turn;
                bestScale = scale;
                bestShift = shift;
                for (int i = 0; i < 3; i++) {
                    bestAxes[i] = perm[i];
                    bestSigns[i] = signs >> i & 1;
                }
            }
        }
    }
    // the translation by steps of closest points, without the farthest fifth (parts that the entity does not have)
    std::vector<r4::Vec3> turned;
    for (const r4::Vec3 &p : source) {
        turned.push_back(r4::Vec3(bestTurn * r4::Vec4(p, 1.0f)) * bestScale);
    }
    for (int step = 0; step < 8; step++) {
        std::vector<std::pair<float, r4::Vec3>> pulls;
        for (const r4::Vec3 &p : turned) {
            r4::Vec3 to;
            const float d = nearest(target, p + bestShift, &to);
            pulls.push_back({d, to - (p + bestShift)});
        }
        std::sort(pulls.begin(), pulls.end(), isNearer);
        const size_t kept = std::max<size_t>(1, pulls.size() * 4 / 5);
        r4::Vec3 mean{0.0f};
        for (size_t i = 0; i < kept; i++) {
            mean += pulls[i].second;
        }
        bestShift += mean / (float)kept;
    }
    const bool turnedAxes = bestAxes[0] != 0 || bestAxes[1] != 1 || bestAxes[2] != 2 || bestSigns[0] || bestSigns[1] || bestSigns[2];
    fit.changed = turnedAxes || std::abs(bestScale - 1.0f) > 0.05f;
    if (fit.changed) {
        fit.matrix = r4::translate(bestShift) * r4::scale(r4::Vec3(bestScale)) * bestTurn;
    }
    for (r4::Vec3 &p : turned) {
        p += bestShift;
    }
    char text[256];
    std::snprintf(text, sizeof text, "nose %s, up %s, side %s of the file; scale %.4f (length %.2f to %.2f); shift %.2f %.2f %.2f; mean distance %.2f%s", axisName(bestAxes[0], bestSigns[0]), axisName(bestAxes[1], bestSigns[1]), axisName(bestAxes[2], bestSigns[2]), bestScale, ts[lengthAxis] / bestScale, ts[lengthAxis], bestShift.x, bestShift.y, bestShift.z, distance(turned, target, kSamples), fit.changed ? "" : " (kept as it is)");
    fit.report = text;
    return fit;
}

} // namespace r4bridge
