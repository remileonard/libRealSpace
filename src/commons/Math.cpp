//
//  Math.cpp
//  libRealSpace
//
//  Created by Fabien Sanglard on 1/13/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "Maths.h"

#include <algorithm>

float tenthOfDegreeToRad(float angle) { return (angle / 10.0f) * (float(M_PI) / 180.0f); };
float degreeToRad(float angle) { return (angle) * (float(M_PI) / 180.0f); };
float radToDegree(float angle) { return (angle) * (180.0f / float(M_PI)); };
// Long life to however came up with this. You rule man.
float InvSqrt(float x) {
    /*float xhalf = 0.5f*x;
    int i = *(int*)&x;        // get bits for floating value
    i = 0x5f3759df - (i>>1); // gives initial guess y0
    x = *(float*)&i;        // convert bits back to float
    x = x*(1.5f-xhalf*x*x); // Newton step, repeating increases accuracy
    return x;*/
    return 1/sqrtf(x);
}
float norm3600(float angle) {
    while (angle >= 3600.0f) {
        angle -= 3600.0f;
    }
    while (angle < 0.0f) {
        angle += 3600.0f;
    }
    return angle;
}
float signed1800(float angle) {
    while (angle > 1800.0f) {
        angle -= 3600.0f;
    }
    while (angle < -1800.0f) {
        angle += 3600.0f;
    }
    return angle;
}
float signed180(float angle) {
    while (angle > 180.0f) {
        angle -= 360.0f;
    }
    while (angle < -180.0f) {
        angle += 360.0f;
    }
    return angle;
}
float Vector2D::Angle() const {
    return radToDegree(atan2f(this->y, this->x));
}
float signedRoll(float roll) {
    roll = norm3600(roll);
    if (roll > 1800.0f) {
        roll -= 3600.0f;
    }
    return roll;
}

bool Point2Df::operator<(const Point2Df &other) const {
    return this->x == other.x ? this->y < other.y : this->x < other.x;
}

float Point2Df::cross(const Point2Df &a, const Point2Df &b) const {
    return (a.x - this->x) * (b.y - this->y) - (a.y - this->y) * (b.x - this->x);
}

std::vector<Point2Df> Point2Df::convexHull(std::vector<Point2Df> points) {
    std::sort(points.begin(), points.end());
    std::vector<Point2Df> hull;
    for (const Point2Df &p : points) {
        while (hull.size() >= 2 && hull[hull.size() - 2].cross(hull.back(), p) <= 0) {
            hull.pop_back();
        }
        hull.push_back(p);
    }
    size_t lower = hull.size() + 1;
    for (int i = (int)points.size() - 2; i >= 0; i--) {
        while (hull.size() >= lower && hull[hull.size() - 2].cross(hull.back(), points[i]) <= 0) {
            hull.pop_back();
        }
        hull.push_back(points[i]);
    }
    if (!hull.empty()) {
        hull.pop_back();
    }
    return hull;
}

bool Vector2D::segmentIntersection(const Vector2D &p1, const Vector2D &p2, const Vector2D &p3, const Vector2D &p4, Vector2D &point) {
    const float r_px = p2.x - p1.x;
    const float r_py = p2.y - p1.y;
    const float s_px = p4.x - p3.x;
    const float s_py = p4.y - p3.y;
    const float denominator = r_px * s_py - r_py * s_px;
    if (fabs(denominator) < 1e-6f) {
        return false;
    }
    const float t = ((p3.x - p1.x) * s_py - (p3.y - p1.y) * s_px) / denominator;
    const float u = ((p3.x - p1.x) * r_py - (p3.y - p1.y) * r_px) / denominator;
    if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f) {
        return false;
    }
    point.x = p1.x + t * r_px;
    point.y = p1.y + t * r_py;
    return true;
}

float latticeHash(int x, int y, int seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2147483647u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float)(h & 0xffff) / 65535.0f;
}
