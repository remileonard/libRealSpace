#include "PSCockpitSides.h"

bool PSCockpitSides::extendView(const std::string &cockpit_name, CockpitFace face) {
    this->join_right_edge = false;
    if (cockpit_name == "WILDCOCK") {
        return this->extendWildcat(face);
    }
    if (cockpit_name == "CORSCOCK") {
        return this->extendCorsair(face);
    }
    if (cockpit_name == "DANTCOCK") {
        return this->extendDauntless(face);
    }
    if (cockpit_name == "VENGCOCK") {
        return this->extendVengeance(face);
    }
    if (cockpit_name == "VENGTAIL") {
        return this->extendVengeanceGunner(face);
    }
    return false;
}

bool PSCockpitSides::extendWildcat(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->extendWildcatFrontView();
        return true;
    case CockpitFace::CP_BIG:
        this->side = SIDE_LEFT;
        this->extendWildcatZoomViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendWildcatZoomViewRightSide();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendWildcatRearViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendWildcatRearViewRightSide();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendWildcatRightViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendWildcatRightViewRightSide();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendWildcatRightViewRightSide();
        this->side = SIDE_RIGHT;
        this->extendWildcatRightViewLeftSide();
        return true;
    default:
        return false;
    }
}

bool PSCockpitSides::extendCorsair(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendCorsairRightViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendCorsairRightViewRightSide();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendCorsairRightViewRightSide();
        this->side = SIDE_RIGHT;
        this->extendCorsairRightViewLeftSide();
        return true;
    default:
        return false;
    }
}

bool PSCockpitSides::extendDauntless(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendDauntlessFrontViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendDauntlessFrontViewRightSide();
        return true;
    case CockpitFace::CP_BIG:
        this->side = SIDE_RIGHT;
        this->extendDauntlessZoomViewRightSide();
        this->side = SIDE_LEFT;
        this->extendDauntlessZoomViewLeftSide();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendDauntlessRearViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendDauntlessRearViewRightSide();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendDauntlessRightViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendDauntlessRightViewRightSide();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendDauntlessRightViewRightSide();
        this->side = SIDE_RIGHT;
        this->extendDauntlessRightViewLeftSide();
        return true;
    default:
        return false;
    }
}

bool PSCockpitSides::extendVengeance(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendVengeanceFrontViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendVengeanceFrontViewRightSide();
        return true;
    case CockpitFace::CP_BIG:
        this->side = SIDE_LEFT;
        this->extendVengeanceZoomViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendVengeanceZoomViewRightSide();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendVengeanceRearViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendVengeanceRearViewRightSide();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendVengeanceRightViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendVengeanceRightViewRightSide();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendVengeanceRightViewRightSide();
        this->side = SIDE_RIGHT;
        this->extendVengeanceRightViewLeftSide();
        return true;
    default:
        return false;
    }
}

bool PSCockpitSides::extendVengeanceGunner(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendVengeanceGunnerLeftSide();
        this->side = SIDE_RIGHT;
        this->extendVengeanceGunnerRightSide();
        return true;
    default:
        return false;
    }
}

void PSCockpitSides::extendWildcatFrontView() {
    this->extendWildcatWing();
    this->extendWildcatSill();
    this->extendWildcatPost();
    this->extendWildcatBeam();
    this->mirrorRight(1);
    this->join_right_edge = true;
}

// Aile : chaque ligne est recopiée en aller-retour ; sous la ligne 191, le rebord du cockpit cache l'aile et les lignes
// 187 à 189 sont reprises.
void PSCockpitSides::extendWildcatWing() {
    const int first_row = 180;
    const int last_full_row = 191;
    const int sample = 8;
    for (int y = first_row; y < SIDE_HEIGHT; y++) {
        int source_row = y;
        if (y > last_full_row) {
            source_row = 187 + (y - last_full_row + 1) % 3;
        }
        for (int x = -SIDE_WIDTH; x < 0; x++) {
            int column = (-1 - x) % (2 * sample);
            if (column >= sample) {
                column = 2 * sample - 1 - column;
            }
            this->plot(x, y, this->artPixel(column, source_row));
        }
    }
}

// Rebord du cockpit : sort de l'image par le coin du bas, même motif 9 colonnes plus à gauche et 6 lignes plus bas.
void PSCockpitSides::extendWildcatSill() {
    for (int y = 195; y < SIDE_HEIGHT; y++) {
        for (int x = -9; x < 0; x++) {
            this->plot(x, y, this->artPixel(x + 9, y - 6));
        }
    }
}

// Montant : un rivet toutes les 14 lignes, décalé de 4 colonnes vers la gauche. Les lignes 104 à 117 sont les dernières
// où il est entier dans l'image.
void PSCockpitSides::extendWildcatPost() {
    const int pattern_row = 104;
    const int pattern_rows = 14;
    const int pattern_shift = 4;
    for (int y = pattern_row + pattern_rows; y < SIDE_HEIGHT; y++) {
        int step = (y - pattern_row) / pattern_rows;
        int source_row = y - step * pattern_rows;
        for (int column = 0; column < 24; column++) {
            this->plot(column - step * pattern_shift, y, this->artPixel(column, source_row));
        }
    }
}

// Traverse : un rivet toutes les 16 colonnes ; son bord haut monte de 6 lignes par motif et son bord bas de 5, elle
// s'élargit donc d'une ligne par motif, remplie sous les rivets.
void PSCockpitSides::extendWildcatBeam() {
    const int pattern_columns = 16;
    const int top_rise = 6;
    const int bottom_rise = 5;
    const int bottom_rows = 7;
    for (int x = -SIDE_WIDTH; x < 0; x++) {
        int step = (pattern_columns - 1 - x) / pattern_columns;
        int column = x + step * pattern_columns;
        int top = 0;
        while (this->artPixel(column, top) == TRANSPARENT_COLOR) {
            top++;
        }
        int bottom = top;
        while (this->artPixel(column, bottom + 1) != TRANSPARENT_COLOR) {
            bottom++;
        }
        int split = bottom - bottom_rows + 1;
        for (int y = top; y < split; y++) {
            this->plot(x, y - step * top_rise, this->artPixel(column, y));
        }
        for (int y = split - step * top_rise; y < split - step * bottom_rise; y++) {
            this->plot(x, y, this->artPixel(column, split - 1));
        }
        for (int y = split; y <= bottom; y++) {
            this->plot(x, y - step * bottom_rise, this->artPixel(column, y));
        }
    }
}

// Wildcat : rebord du cockpit au bas de l'image, traverse à rivets en haut.
void PSCockpitSides::extendWildcatZoomViewLeftSide() {
    this->repeatBand(191, 199, 0, 10, -6.0f, -6.0f);
    this->repeatBand(13, 32, 0, 20, 8.0f, 6.0f, 3);
}

void PSCockpitSides::extendWildcatZoomViewRightSide() {
    this->repeatBand(192, 199, 0, 10, -7.0f, -7.0f);
    this->repeatBand(12, 32, 0, 20, 9.0f, 6.0f, 3);
}

// Wildcat, vue arrière : bas de l'arceau, traverse à rivets.
void PSCockpitSides::extendWildcatRearViewLeftSide() {
    this->repeatBand(185, 199, 0, 10, -22.0f, -22.0f);
    this->repeatBand(36, 57, 0, 20, 11.0f, 8.0f, 3);
}

void PSCockpitSides::extendWildcatRearViewRightSide() {
    this->repeatBand(185, 199, 0, 10, -23.0f, -23.0f);
    this->repeatBand(38, 59, 0, 10, 5.0f, 4.0f, 3);
}

// Wildcat, vue de côté : traverse du haut, bas du cockpit.
void PSCockpitSides::extendWildcatRightViewLeftSide() {
    this->repeatBand(11, 22, 2, 16, 1.0f, 1.0f);
    this->repeatBand(165, 199, 0, 8, 0.5f, 0.5f);
}

void PSCockpitSides::extendWildcatRightViewRightSide() {
    this->repeatBand(27, 38, 0, 16, -1.0f, -1.0f);
    this->repeatBand(182, 199, 10, 17, -1.0f, -1.0f);
}

// Corsair, vue de côté : fond sombre sous le bord du cockpit d'un côté, flanc et rebord de l'autre.
void PSCockpitSides::extendCorsairRightViewLeftSide() {
    this->fillColor(134, 199, 1, 180, 8, 2.0f);
    this->repeatBand(123, 135, 0, 8, 2.0f, 2.0f);
}

void PSCockpitSides::extendCorsairRightViewRightSide() {
    this->repeatBand(128, 168, 0, 34, 10.0f, 0.0f, 7);
    this->repeatBand(169, 199, 0, 33, 0.0f, 0.0f);
}

// Dauntless, vue avant : rebord du cockpit, montant avec ses rivets, traverse du haut.
void PSCockpitSides::extendDauntlessFrontViewLeftSide() {
    this->repeatBand(186, 199, 0, 20, -11.0f, -11.0f);
    this->repeatBand(47, 101, 0, 4, -9.0f, -9.0f);
    for (int i = 0; i < 4; i++) {
        this->copyBox(7, 59, 5, 8, -8 - 15 * i, 93 + 34 * i);
    }
    this->repeatBand(8, 31, 0, 11, 6.0f, 5.0f, 3);
    this->copyBox(22, 27, 7, 8, -6, 14);
}

void PSCockpitSides::extendDauntlessFrontViewRightSide() {
    this->repeatBand(188, 199, 0, 20, -11.0f, -11.0f);
    this->repeatBand(59, 113, 4, 4, -9.0f, -9.0f);
    for (int i = 0; i < 3; i++) {
        this->copyBox(12, 59, 6, 8, -16 - 14 * i, 125 + 33 * i);
    }
    this->repeatBand(7, 30, 2, 10, 6.0f, 5.0f, 3);
}

// Dauntless, vue rapprochée : aile, bord du cockpit, montant, traverse. Le côté gauche reprend le haut du côté droit.
void PSCockpitSides::extendDauntlessZoomViewRightSide() {
    this->repeatBand(162, 199, 0, 30, -13.0f, -13.0f);
    this->repeatBand(183, 199, 0, 30, -9.0f, -9.0f);
    this->repeatBand(52, 82, 0, 4, -10.0f, -10.0f);
    this->repeatBand(12, 35, 0, 1, 0.5f, 0.5f);
}

void PSCockpitSides::extendDauntlessZoomViewLeftSide() {
    this->copyOtherSide(6, 0, 199);
    this->repeatBand(159, 199, 0, 30, -11.0f, -11.0f);
    this->repeatBand(182, 199, 0, 30, -10.0f, -10.0f);
}

// Dauntless, vue arrière : bas de l'arceau, traverse à rivets.
void PSCockpitSides::extendDauntlessRearViewLeftSide() {
    this->repeatBand(183, 199, 0, 10, -20.0f, -20.0f);
    this->repeatBand(35, 55, 0, 22, 8.0f, 5.0f, 3);
}

void PSCockpitSides::extendDauntlessRearViewRightSide() {
    this->repeatBand(179, 199, 0, 10, -21.0f, -21.0f);
    this->repeatBand(35, 55, 0, 20, 8.0f, 5.0f, 3);
}

// Dauntless, vue de côté : deux traverses obliques, arceau, flanc et siège d'un côté ; traverse, montant et panneau vert de l'autre.
void PSCockpitSides::extendDauntlessRightViewLeftSide() {
    this->repeatBand(45, 56, 0, 18, 12.0f, 11.0f, 2);
    this->repeatBand(80, 90, 0, 18, -7.0f, -8.0f, 2);
    this->repeatBand(0, 16, 0, 10, 17.0f, 17.0f);
    this->repeatBand(150, 199, 14, 20, 0.0f, 0.0f);
    this->fillColor(145, 159, 0, 150, 1, 0.0f, -1.0f);
    this->repeatBand(132, 145, 0, 8, 0.0f, 0.0f);
}

void PSCockpitSides::extendDauntlessRightViewRightSide() {
    this->repeatBand(62, 72, 2, 18, 0.0f, 0.0f, 0, -6);
    this->repeatBand(73, 150, 0, 4, 12.0f, 12.0f);
    this->repeatBand(155, 199, 0, 16, 30.0f, 0.0f, 20);
}

// Vengeance, vue avant : montant, panneau latéral, bord du cockpit.
void PSCockpitSides::extendVengeanceFrontViewLeftSide() {
    this->repeatBand(44, 101, 0, 13, -30.0f, -30.0f);
    this->fillColor(174, 186, 0, 183, 10, -5.0f, 0.0f);
    this->fillColor(187, 199, 0, 190, 10, -1.0f, 0.0f);
    this->repeatBand(161, 180, 0, 10, -3.0f, -5.0f, 3);
}

void PSCockpitSides::extendVengeanceFrontViewRightSide() {
    this->repeatBand(52, 108, 0, 13, -27.0f, -28.0f, 20);
    this->fillColor(174, 186, 0, 183, 10, -5.0f, 0.0f);
    this->fillColor(187, 199, 0, 190, 10, -1.0f, 0.0f);
    this->repeatBand(161, 180, 0, 10, -3.0f, -5.0f, 3);
}

// Vengeance, vue rapprochée : montant, tableau de bord, bourrelet.
void PSCockpitSides::extendVengeanceZoomViewLeftSide() {
    this->repeatBand(84, 136, 0, 9, -25.0f, -25.0f);
    this->fillColor(172, 199, 10, 178, 12, -6.0f);
    this->repeatBand(149, 174, 0, 12, -6.0f, -6.0f);
}

void PSCockpitSides::extendVengeanceZoomViewRightSide() {
    this->repeatBand(92, 143, 0, 9, -25.0f, -25.0f);
    this->fillColor(172, 199, 10, 180, 12, -6.0f);
    this->repeatBand(149, 174, 0, 12, -6.0f, -6.0f);
}

// Vengeance, vue arrière : montant, traverse. Le montant du côté droit est repris du côté gauche.
void PSCockpitSides::extendVengeanceRearViewLeftSide() {
    this->repeatBand(64, 105, 0, 4, -8.0f, -8.0f);
    this->repeatBand(37, 57, 0, 8, 3.0f, 2.0f, 10);
}

void PSCockpitSides::extendVengeanceRearViewRightSide() {
    this->copyOtherSide(6, 60, 199, -2);
    this->copyOtherSide(7, 198, 199);
    this->repeatBand(37, 56, 0, 3, 1.0f, 1.0f);
}

// Vengeance, vue de côté : traverse du haut, bord du cockpit, flanc.
void PSCockpitSides::extendVengeanceRightViewLeftSide() {
    this->repeatBand(37, 49, 0, 19, 1.0f, 1.0f);
    this->repeatBand(157, 172, 0, 23, 3.0f, 0.0f, 8);
    this->repeatBand(173, 199, 21, 23, 0.0f, 0.0f);
}

void PSCockpitSides::extendVengeanceRightViewRightSide() {
    this->repeatBand(36, 47, 0, 28, 1.0f, 1.0f);
    this->repeatBand(155, 162, 0, 10, -3.0f, -3.0f);
    this->repeatBand(161, 199, 0, 23, 0.0f, 0.0f);
}

// Poste du mitrailleur du Vengeance : arceau et bloc de la mitrailleuse à gauche, arceaux à droite.
void PSCockpitSides::extendVengeanceGunnerLeftSide() {
    this->repeatBand(25, 42, 0, 10, 9.0f, 10.0f, 3);
    this->fillColor(100, 199, 5, 188);
    this->repeatBand(52, 92, 0, 20, 6.0f, 0.0f, 35);
    this->repeatBand(93, 107, 0, 20, 0.0f, 0.0f);
    this->repeatBand(108, 125, 0, 20, 0.0f, -3.0f, 6);
    this->repeatBand(126, 146, 0, 20, -3.0f, -7.0f, 6);
    this->repeatBand(147, 162, 0, 20, -7.0f, -6.0f, 6);
    this->repeatBand(168, 199, 0, 20, 0.0f, 0.0f);
}

void PSCockpitSides::extendVengeanceGunnerRightSide() {
    this->repeatBand(0, 2, 0, 6, 3.0f, 3.0f);
    this->repeatBand(50, 90, 0, 10, -23.0f, -22.0f, 15);
    this->repeatBand(138, 147, 0, 20, -5.0f, -6.0f, 3);
}

// Montant droit du Wildcat, vue avant : la dernière colonne de l'image d'origine porte un trait sombre à la place du
// métal, remplacé par la colonne correspondante du côté gauche.
void PSCockpitSides::joinRightEdge(FrameBuffer *fb) {
    if (!this->join_right_edge) {
        return;
    }
    for (int y = 117; y < 178; y++) {
        fb->plot_pixel(fb->width - 1, y, this->left.framebuffer[y * SIDE_WIDTH + SIDE_WIDTH - 1]);
    }
}
