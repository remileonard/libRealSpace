#include "WOGCockpitSides.h"

// Vues arrière du Pup, du Camel et du S.E.5a : le dessin ne touche pas les bords, il n'y a rien à prolonger.
bool WOGCockpitSides::extendView(const std::string &cockpit_name, CockpitFace face) {
    if (cockpit_name == "PUPCKPT") {
        return this->extendPup(face);
    }
    if (cockpit_name == "CAMLCKPT") {
        return this->extendCamel(face);
    }
    if (cockpit_name == "SE5ACKPT") {
        return this->extendSe5a(face);
    }
    if (cockpit_name == "SPADCKPT") {
        return this->extendSpad(face);
    }
    if (cockpit_name == "DR1CKPT") {
        return this->extendDr1(face);
    }
    return false;
}

bool WOGCockpitSides::extendPup(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendPupFrontLeft();
        this->side = SIDE_RIGHT;
        this->extendPupFrontRight();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendPupWing();
        this->side = SIDE_RIGHT;
        this->extendPupCoaming();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendPupCoaming();
        this->side = SIDE_RIGHT;
        this->extendPupWing();
        return true;
    default:
        return false;
    }
}

bool WOGCockpitSides::extendCamel(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendCamelFrontLeft();
        this->side = SIDE_RIGHT;
        this->extendCamelFrontRight();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendCamelWing();
        this->side = SIDE_RIGHT;
        this->extendPupCoaming();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendPupCoaming();
        this->side = SIDE_RIGHT;
        this->extendCamelWing();
        return true;
    default:
        return false;
    }
}

bool WOGCockpitSides::extendSe5a(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendSe5aFrontLeft();
        this->side = SIDE_RIGHT;
        this->extendSe5aFrontRight();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendSe5aWing();
        this->side = SIDE_RIGHT;
        this->extendSe5aCoaming();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendSe5aCoaming();
        this->side = SIDE_RIGHT;
        this->extendSe5aWing();
        return true;
    default:
        return false;
    }
}

bool WOGCockpitSides::extendSpad(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendSpadFrontLeft();
        this->side = SIDE_RIGHT;
        this->extendSpadFrontRight();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendSpadWing();
        this->side = SIDE_RIGHT;
        this->extendSpadCoaming();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendSpadCoaming();
        this->side = SIDE_RIGHT;
        this->extendSpadWing();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendSpadRear();
        this->side = SIDE_RIGHT;
        this->extendSpadRear();
        return true;
    default:
        return false;
    }
}

bool WOGCockpitSides::extendDr1(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendDr1Front();
        this->side = SIDE_RIGHT;
        this->extendDr1Front();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendDr1Wing();
        this->side = SIDE_RIGHT;
        this->extendDr1Coaming();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendDr1Coaming();
        this->side = SIDE_RIGHT;
        this->extendDr1Wing();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendDr1Rear();
        this->side = SIDE_RIGHT;
        this->extendDr1Rear();
        return true;
    default:
        return false;
    }
}

// Pup, vue avant, côté gauche.
void WOGCockpitSides::extendPupFrontLeft() {
    this->mirrorBand(0, 7, 39, 40, 0.0f, 0.0f);
    this->extendStrut(3, 6, 0, -0.33f);
    this->extendStrut(123, 62, 24, 2.4f);
    this->mirrorBand(185, 199, 0, 20, -0.6f, -0.6f);
}

// Pup, vue avant, côté droit.
void WOGCockpitSides::extendPupFrontRight() {
    this->mirrorBand(0, 7, 39, 40, 0.0f, 0.0f);
    this->extendStrut(2, 6, 0, -0.33f);
    this->extendStrut(135, 48, 30, 2.3f);
    this->mirrorBand(183, 199, 0, 20, -0.65f, -0.65f);
}

// Pup, vue de côté : ailes, mâts et haubans vers l'avant.
void WOGCockpitSides::extendPupWing() {
    this->extendStrut(87, 7, 0, 0.62f);
    this->extendStrut(136, 21, 0, 1.75f);
    this->mirrorBand(0, 38, 0, 60, 0.0f, 0.0f);
    this->mirrorBand(39, 53, 0, 14, 0.0f, 0.0f);
    this->extendStrut(166, 20, 0, -1.15f);
    this->mirrorBox(5, 157, 165);
    this->mirrorBand(186, 199, 0, 45, 0.04f, 0.04f);
}

// Pup et Camel, vue de côté : bourrelet du cockpit vers l'arrière.
void WOGCockpitSides::extendPupCoaming() {
    this->mirrorBand(193, 199, 0, 60, 0.02f, 0.02f);
}

// Camel, vue avant, côté gauche.
void WOGCockpitSides::extendCamelFrontLeft() {
    this->mirrorBand(0, 7, 46, 60, 0.0f, 0.0f);
    this->extendStrut(3, 6, 0, -0.3f);
    this->extendStrut(121, 46, 0, 2.7f);
    this->mirrorBand(168, 199, 0, 6, -0.62f, -0.62f);
}

// Camel, vue avant, côté droit.
void WOGCockpitSides::extendCamelFrontRight() {
    this->mirrorBand(0, 7, 46, 60, 0.0f, 0.0f);
    this->extendStrut(4, 7, 0, -0.3f);
    this->extendStrut(134, 28, 14, 2.7f);
    this->mirrorBand(174, 199, 0, 6, -0.62f, -0.62f);
}

// Camel, vue de côté : ailes, mâts et haubans vers l'avant.
void WOGCockpitSides::extendCamelWing() {
    this->extendStrut(80, 7, 0, 0.72f);
    this->extendStrut(147, 11, 12, 1.6f);
    this->mirrorBand(0, 54, 0, 60, 0.0f, 0.0f);
    this->mirrorBand(55, 64, 0, 17, 0.0f, 0.0f);
    this->extendStrut(169, 17, 0, -1.15f);
    this->mirrorBox(5, 159, 168);
    this->mirrorBand(186, 199, 0, 45, 0.04f, 0.04f);
}

// S.E.5a, vue avant, côté gauche.
void WOGCockpitSides::extendSe5aFrontLeft() {
    this->extendStrut(0, 4, 0, -0.6f);
    this->extendStrut(89, 30, 0, 2.05f);
    this->mirrorBand(181, 199, 0, 30, -0.3f, -0.3f);
}

// S.E.5a, vue avant, côté droit.
void WOGCockpitSides::extendSe5aFrontRight() {
    this->extendStrut(0, 5, 0, -0.6f);
    this->extendStrut(82, 30, 0, 2.15f);
    this->mirrorBand(182, 199, 0, 30, -0.3f, -0.3f);
}

// S.E.5a, vue de côté : ailes, mâts et haubans vers l'avant.
void WOGCockpitSides::extendSe5aWing() {
    this->extendStrut(65, 3, 0, 0.98f);
    this->extendStrut(83, 16, 0, 2.1f);
    this->extendStrut(78, 5, 0, -1.43f);
    this->extendStrut(146, 3, 0, 0.55f);
    this->mirrorBand(0, 38, 0, 30, 0.0f, 0.0f);
    this->mirrorBand(164, 199, 0, 40, 0.4f, 0.4f, 0.002f);
}

// S.E.5a, vue de côté : bourrelet du cockpit vers l'arrière.
void WOGCockpitSides::extendSe5aCoaming() {
    this->mirrorBand(167, 199, 0, 2, 1.6f, 1.6f, 0.02f);
}

// SPAD XIII, vue avant, côté gauche.
void WOGCockpitSides::extendSpadFrontLeft() {
    this->repeatBand(0, 14, 0, 1, 0.0f, 0.0f);
    this->fillColor(157, 199, 0, 190, 1, -0.38f);
    this->extendStrut(150, 14, 0, -0.6f);
    this->mirrorBand(135, 157, 0, 25, -0.33f, -0.38f);
}

// SPAD XIII, vue avant, côté droit.
void WOGCockpitSides::extendSpadFrontRight() {
    this->repeatBand(0, 14, 0, 1, 0.0f, 0.0f);
    this->fillColor(160, 199, 0, 190, 1, -0.4f);
    this->extendStrut(155, 20, 0, -0.75f);
    this->mirrorBand(139, 160, 0, 25, -0.33f, -0.4f);
}

// SPAD XIII, vue de côté : ailes, mâts et haubans vers l'avant.
void WOGCockpitSides::extendSpadWing() {
    this->mirrorBand(141, 181, 9, 2, 0.0f, 0.0f);
    this->mirrorBand(107, 140, 2, 2, -0.2f, 0.0f);
    this->extendStrut(150, 9, 0, -2.5f);
    this->repeatBand(99, 105, 0, 1, 0.0f, 0.0f);
    this->extendStrut(86, 5, 0, 0.5f);
    this->mirrorBand(0, 21, 0, 6, 0.0f, 0.0f);
    this->mirrorBand(181, 199, 0, 45, 0.0f, 0.0f);
}

// SPAD XIII, vue de côté : bourrelet du cockpit vers l'arrière.
void WOGCockpitSides::extendSpadCoaming() {
    this->mirrorBand(173, 199, 0, 60, 0.0f, 0.0f);
}

// SPAD XIII, vue arrière.
void WOGCockpitSides::extendSpadRear() {
    this->repeatBand(123, 128, 0, 1, 0.0f, 0.0f, 0, -7);
    this->mirrorBand(195, 199, 0, 20, -0.2f, -0.2f);
}

// Fokker Dr.I, vue avant.
void WOGCockpitSides::extendDr1Front() {
    this->repeatBand(131, 150, 0, 1, 0.0f, 0.0f);
    this->mirrorBand(110, 130, 24, 20, 0.0f, 0.0f);
    this->extendStrut(171, 29, 0, -0.45f);
    this->mirrorBand(157, 171, 0, 35, -0.45f, -0.45f);
}

// Fokker Dr.I, vue de côté : ailes, mâts et haubans vers l'avant.
void WOGCockpitSides::extendDr1Wing() {
    this->extendStrut(9, 25, 0, 2.5f);
    this->mirrorBand(0, 16, 12, 40, 0.19f, 0.19f);
    this->mirrorBand(79, 160, 0, 50, 0.08f, 0.15f);
    this->mirrorBand(161, 199, 0, 20, 0.0f, 0.0f);
    this->mirrorBand(161, 190, 0, 20, 0.15f, 0.15f);
}

// Fokker Dr.I, vue de côté : bourrelet du cockpit vers l'arrière.
void WOGCockpitSides::extendDr1Coaming() {
    this->mirrorBand(191, 199, 0, 50, 0.0f, 0.0f);
}

// Fokker Dr.I, vue arrière.
void WOGCockpitSides::extendDr1Rear() {
    this->mirrorBand(188, 199, 0, 40, -0.08f, -0.08f);
}
