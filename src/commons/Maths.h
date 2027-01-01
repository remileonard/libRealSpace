//
//  Math.h
//  libRealSpace
//
//  Created by Fabien Sanglard on 1/13/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#pragma once
#define _USE_MATH_DEFINES
#include <cmath>
#include <math.h>
#include <stdint.h>
#include <vector>

class Point2D{
public:
    int32_t x;
    int32_t y;

    Point2D rotateAroundPoint(Point2D center, float angle) {
        float x = (float) (this->x - center.x);
        float y = (float) (this->y - center.y);
        float newx = x * cos(angle) - y * sin(angle) + center.x;
        float newy = x * sin(angle) + y * cos(angle) + center.y;
        return {(int)newx, (int)newy};
    };
    Point2D rotate(float angle) {
        float newx = this->x * cos(angle) - this->y * sin(angle);
        float newy = this->x * sin(angle) + this->y * cos(angle);
        return {(int)newx, (int)newy};
    };
};

class Point2Df {
public:
    float x;
    float y;
    Point2Df(float x, float y) {
        this->x = x;
        this->y = y;
    };
    int operator==(const Point2Df& other) {
        return this->x == other.x && this->y == other.y;
    };
    bool operator<(const Point2Df &other) const;
    // produit vectoriel de (a - this) et (b - this) : positif si this, a, b tournent dans le sens direct
    float cross(const Point2Df &a, const Point2Df &b) const;
    // enveloppe convexe (chaîne monotone d'Andrew)
    static std::vector<Point2Df> convexHull(std::vector<Point2Df> points);
};
//typedef Point2D Vector2D;
class Vector2D {
public:
    float x;
    float y;
    Vector2D(float x, float y) {
        this->x = x;
        this->y = y;
    };
    Vector2D() {
        this->x = 0.0f;
        this->y = 0.0f;
    };
    int operator==(const Vector2D& other) {
        return this->x == other.x && this->y == other.y;
    };
    Vector2D operator-(Vector2D& other) {
        return Vector2D(this->x - other.x, this->y - other.y);
    };
    float Length() {
        return sqrtf((float)(this->x * this->x) + (float)(this->y * this->y));
    };
    void Normalize() {
        float len = this->Length();
        if (len > 0.0f) {
            this->x /= len;
            this->y /= len;
        }
    };
    float Angle() const;
    Vector2D rotateAroundPoint(Vector2D center, float angle) {
        float x = this->x - center.x;
        float y = this->y - center.y;
        float newx = x * cos(angle) - y * sin(angle) + center.x;
        float newy = x * sin(angle) + y * cos(angle) + center.y;
        return {newx, newy};
    };
    // vrai si les segments p1 p2 et p3 p4 se coupent, en point ; faux s'ils sont parallèles
    static bool segmentIntersection(const Vector2D &p1, const Vector2D &p2, const Vector2D &p3, const Vector2D &p4, Vector2D &point);
};

// Long life to however came up with this. You rule man.
float InvSqrt(float x);
float tenthOfDegreeToRad(float angle);
float degreeToRad(float angle);
float radToDegree(float angle);

float norm3600(float angle);
float signed1800(float angle);
float signed180(float angle);
float signedRoll(float roll);

// bruit de 0 à 1, toujours le même pour un point et une graine donnés
float latticeHash(int x, int y, int seed = 0);
