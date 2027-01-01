#include "SCCockpitSides.h"
#include <algorithm>
#include <cmath>

SCCockpitSides::SCCockpitSides() {
    this->art.clear();
    this->left.clear();
    this->right.clear();
    this->shaken_left.clear();
    this->shaken_right.clear();
}

// Vue `face` du cockpit cockpit_name, dessinée dans art_shape ; false si elle n'a pas de prolongement.
bool SCCockpitSides::build(const std::string &cockpit_name, CockpitFace face, RLEShape *art_shape) {
    std::vector<RLEShape *> art_shapes;
    art_shapes.push_back(art_shape);
    return this->build(cockpit_name, face, art_shapes);
}

// Vue faite de plusieurs images superposées, de la première à la dernière.
bool SCCockpitSides::build(const std::string &cockpit_name, CockpitFace face, const std::vector<RLEShape *> &art_shapes) {
    this->art.clear();
    this->left.clear();
    this->right.clear();
    for (RLEShape *shape : art_shapes) {
        this->art.drawShape(shape);
    }
    this->side = SIDE_LEFT;
    this->shake_x = 0;
    this->shake_y = 0;
    bool extended = this->extendView(cockpit_name, face);
    printf("COCKPIT: %s, vue %d %s\n", cockpit_name.c_str(), (int)face, extended ? "prolongee" : "sans prolongement");
    return extended;
}

// F22BCKPT (Tactical Operations) a les mêmes images que F22-CKPT.
bool SCCockpitSides::extendView(const std::string &cockpit_name, CockpitFace face) {
    if (cockpit_name == "F16-CKPT") {
        return this->extendF16(face);
    }
    if (cockpit_name == "F22-CKPT" || cockpit_name == "F22BCKPT") {
        return this->extendF22(face);
    }
    return false;
}

FrameBuffer *SCCockpitSides::leftImage() {
    return this->shake_x == 0 && this->shake_y == 0 ? &this->left : &this->shaken_left;
}

FrameBuffer *SCCockpitSides::rightImage() {
    return this->shake_x == 0 && this->shake_y == 0 ? &this->right : &this->shaken_right;
}

// Secousse du cockpit touché : les côtés suivent l'image décalée de (x, y), et les colonnes que ce décalage découvre dans
// fb sont reprises des côtés.
void SCCockpitSides::shake(FrameBuffer *fb, int x, int y) {
    this->shake_x = x;
    this->shake_y = y;
    for (int row = 0; row < SIDE_HEIGHT; row++) {
        for (int column = 0; column < SIDE_WIDTH; column++) {
            this->shaken_left.framebuffer[row * SIDE_WIDTH + column] = this->widePixel(column - SIDE_WIDTH - x, row - y);
            this->shaken_right.framebuffer[row * SIDE_WIDTH + column] = this->widePixel(this->art.width + column - x, row - y);
        }
        for (int column = 0; column < x; column++) {
            fb->plot_pixel(column, row, this->widePixel(column - x, row - y));
        }
        for (int column = fb->width + x; column < fb->width; column++) {
            fb->plot_pixel(column, row, this->widePixel(column - x, row - y));
        }
    }
}

// Pixel de la vue prolongée, x compté depuis le bord gauche de l'image d'origine.
uint8_t SCCockpitSides::widePixel(int x, int y) {
    if (y < 0 || y >= SIDE_HEIGHT || x < -SIDE_WIDTH || x >= this->art.width + SIDE_WIDTH) {
        return TRANSPARENT_COLOR;
    }
    if (x < 0) {
        return this->left.framebuffer[y * SIDE_WIDTH + SIDE_WIDTH + x];
    }
    if (x >= this->art.width) {
        return this->right.framebuffer[y * SIDE_WIDTH + x - this->art.width];
    }
    return this->art.framebuffer[y * this->art.width + x];
}

// Pixel de l'image d'origine, colonne comptée depuis le bord du côté en cours ; sous l'image, la dernière ligne.
uint8_t SCCockpitSides::artPixel(int x, int y) {
    if (x < 0 || x >= this->art.width || y < 0) {
        return TRANSPARENT_COLOR;
    }
    int row = std::min(y, this->art.height - 1);
    int column = this->side == SIDE_RIGHT ? this->art.width - 1 - x : x;
    return this->art.framebuffer[row * this->art.width + column];
}

void SCCockpitSides::plot(int x, int y, uint8_t color) {
    if (color == TRANSPARENT_COLOR || x >= 0) {
        return;
    }
    if (this->side == SIDE_RIGHT) {
        this->right.plot_pixel(-1 - x, y, color);
    } else {
        this->left.plot_pixel(x + SIDE_WIDTH, y, color);
    }
}

int SCCockpitSides::roundRow(float row) {
    return (int)std::floor(row + 0.5f);
}

// Bande qui sort de l'image entre les lignes top et bottom (mesurées à la colonne 0) : les columns colonnes à partir de
// first_column sont répétées vers l'extérieur. Par motif, le bord haut monte de top_rise lignes et le bord bas de
// bottom_rise. Avec head_rows, les head_rows premières lignes suivent le bord haut, le reste le bord bas, et la dernière
// ligne du haut remplit l'écart. bottom à 199 : la bande continue sous l'image. La bande commence à la colonne first_x.
void SCCockpitSides::repeatBand(int top, int bottom, int first_column, int columns, float top_rise, float bottom_rise, int head_rows, int first_x) {
    const int search_rows = 3;
    bool leaves_image = bottom >= SIDE_HEIGHT - 1;
    for (int x = first_x; x < 0; x++) {
        int step = (first_column - x + columns - 1) / columns;
        int column = x + step * columns;
        int first_row = this->nearestEdge(column, roundRow(top + column * top_rise / columns), -1, search_rows);
        int last_row = 2 * SIDE_HEIGHT;
        if (!leaves_image) {
            last_row = this->nearestEdge(column, roundRow(bottom + column * bottom_rise / columns), 1, search_rows);
        }
        int split = head_rows > 0 ? first_row + head_rows : last_row + 1;
        int top_shift = roundRow(step * top_rise);
        int bottom_shift = roundRow(step * bottom_rise);
        for (int y = first_row; y < split; y++) {
            this->plot(x, y - top_shift, this->artPixel(column, y));
        }
        if (head_rows > 0) {
            for (int y = split - top_shift; y < split - bottom_shift; y++) {
                this->plot(x, y, this->artPixel(column, split - 1));
            }
            for (int y = split; y <= last_row; y++) {
                this->plot(x, y - bottom_shift, this->artPixel(column, y));
            }
        }
    }
}

bool SCCockpitSides::isEdge(int column, int row, int direction) {
    return this->artPixel(column, row) != TRANSPARENT_COLOR && this->artPixel(column, row + direction) == TRANSPARENT_COLOR;
}

// Ligne la plus proche de row, à search_rows près, où le dessin touche le vide du côté direction (-1 au-dessus, 1 en
// dessous) ; row si aucune ne convient.
int SCCockpitSides::nearestEdge(int column, int row, int direction, int search_rows) {
    for (int distance = 0; distance <= search_rows; distance++) {
        if (this->isEdge(column, row + distance, direction)) {
            return row + distance;
        }
        if (this->isEdge(column, row - distance, direction)) {
            return row - distance;
        }
    }
    return row;
}

// Aplat de la couleur du pixel (column, row), des lignes top à bottom ; les bords montent de top_rise et bottom_rise
// lignes toutes les columns colonnes vers l'extérieur.
void SCCockpitSides::fillColor(int top, int bottom, int column, int row, int columns, float top_rise, float bottom_rise) {
    uint8_t color = this->artPixel(column, row);
    for (int x = -SIDE_WIDTH; x < 0; x++) {
        int last_row = roundRow(bottom + x * bottom_rise / columns);
        for (int y = roundRow(top + x * top_rise / columns); y <= last_row; y++) {
            this->plot(x, y, color);
        }
    }
}

// Copie d'un détail (rivet) de l'image d'origine en (x, y).
void SCCockpitSides::copyBox(int column, int row, int width, int height, int x, int y) {
    for (int j = 0; j < height; j++) {
        for (int i = 0; i < width; i++) {
            this->plot(x + i, y + j, this->artPixel(column + i, row + j));
        }
    }
}

// Reprend en miroir les lignes top à bottom du côté opposé, prolongement compris, décalées de offset colonnes et de
// row_shift lignes.
void SCCockpitSides::copyOtherSide(int offset, int top, int bottom, int row_shift) {
    Side current = this->side;
    Side other = current == SIDE_LEFT ? SIDE_RIGHT : SIDE_LEFT;
    for (int x = -SIDE_WIDTH; x < 0; x++) {
        for (int y = top; y <= bottom; y++) {
            this->side = other;
            uint8_t color = this->sidePixel(x + offset, y);
            this->side = current;
            this->plot(x, y + row_shift, color);
        }
    }
}

uint8_t SCCockpitSides::sidePixel(int x, int y) {
    if (x >= 0) {
        return this->artPixel(x, y);
    }
    if (this->side == SIDE_RIGHT) {
        return this->right.framebuffer[y * SIDE_WIDTH - 1 - x];
    }
    return this->left.framebuffer[y * SIDE_WIDTH + SIDE_WIDTH + x];
}

// Le côté droit de l'image est le miroir du gauche, décalé de offset colonnes.
void SCCockpitSides::mirrorRight(int offset) {
    this->right.clear();
    for (int y = 0; y < SIDE_HEIGHT; y++) {
        for (int column = 0; column < SIDE_WIDTH - offset; column++) {
            this->right.framebuffer[y * SIDE_WIDTH + column] = this->left.framebuffer[y * SIDE_WIDTH + SIDE_WIDTH - 1 - offset - column];
        }
    }
}

// Comme repeatBand, mais les columns colonnes sont reprises en aller et retour : la texture n'a pas de coupure. Les bords
// montent de top_rise et bottom_rise lignes par colonne vers l'extérieur ; avec bend, la pente s'adoucit jusqu'au plat.
void SCCockpitSides::mirrorBand(int top, int bottom, int first_column, int columns, float top_rise, float bottom_rise, float bend) {
    const int search_rows = 3;
    bool leaves_image = bottom >= SIDE_HEIGHT - 1;
    for (int x = -SIDE_WIDTH; x < 0; x++) {
        int step = (-1 - x) % (2 * columns);
        int column = first_column + std::min(step, 2 * columns - 1 - step);
        int first_row = roundRow(top + column * top_rise);
        if (top > 0) {
            first_row = this->nearestEdge(column, first_row, -1, search_rows);
        }
        float bend_rise = 0.0f;
        if (bend > 0.0f) {
            float bend_x = std::max((float)x, -top_rise / (2.0f * bend));
            bend_rise = bend_x * top_rise + bend * bend_x * bend_x - x * top_rise;
        }
        int first_y = roundRow(top + x * top_rise + bend_rise);
        int last_y = SIDE_HEIGHT - 1;
        int rows = 1;
        int art_rows = 1;
        if (!leaves_image) {
            int last_row = this->nearestEdge(column, roundRow(bottom + column * bottom_rise), 1, search_rows);
            last_y = roundRow(bottom + x * bottom_rise + bend_rise);
            rows = std::max(last_y - first_y, 1);
            art_rows = last_row - first_row;
        }
        for (int y = std::max(first_y, 0); y <= last_y; y++) {
            this->plot(x, y, this->artPixel(column, first_row + ((y - first_y) * art_rows + rows / 2) / rows));
        }
    }
}

// Mât ou hauban coupé par le bord : la colonne 0, sur rows lignes à partir de top, monte de rise lignes par colonne vers
// l'extérieur. tail_rows lignes ajoutées dessous reprennent ce profil en miroir, pour la partie cachée du mât.
void SCCockpitSides::extendStrut(int top, int rows, int tail_rows, float rise) {
    for (int x = -SIDE_WIDTH; x < 0; x++) {
        int first_y = roundRow(top + x * rise);
        for (int i = 0; i < rows + tail_rows; i++) {
            int row = i;
            if (i >= rows) {
                row = rows - 1 - (i - rows) * rows / tail_rows;
            }
            this->plot(x, first_y + i, this->artPixel(0, top + row));
        }
    }
}

// Miroir des columns premières colonnes de l'image, lignes top à bottom : termine un détail coupé par le bord.
void SCCockpitSides::mirrorBox(int columns, int top, int bottom) {
    for (int x = -columns; x < 0; x++) {
        for (int y = top; y <= bottom; y++) {
            this->plot(x, y, this->artPixel(-1 - x, y));
        }
    }
}

// Miroir de toute la vue, à gap colonnes du bord.
void SCCockpitSides::mirrorView(int gap) {
    for (int x = -SIDE_WIDTH; x < -gap; x++) {
        for (int y = 0; y < SIDE_HEIGHT; y++) {
            this->plot(x, y, this->artPixel(-x - gap - 1, y));
        }
    }
}

bool SCCockpitSides::extendF16(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendFrontViewSide(163);
        this->side = SIDE_RIGHT;
        this->extendFrontViewSide(162);
        return true;
    case CockpitFace::CP_BIG:
        this->side = SIDE_LEFT;
        this->extendZoomViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendZoomViewRightSide();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendF16RightViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendF16RightViewRightSide();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendF16LeftViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendF16LeftViewRightSide();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendF16RearViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendF16RearViewRightSide();
        return true;
    default:
        return false;
    }
}

bool SCCockpitSides::extendF22(CockpitFace face) {
    switch (face) {
    case CockpitFace::CP_FRONT:
        this->side = SIDE_LEFT;
        this->extendFrontViewSide(163);
        this->side = SIDE_RIGHT;
        this->extendFrontViewSide(162);
        return true;
    case CockpitFace::CP_BIG:
        this->side = SIDE_LEFT;
        this->extendZoomViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendZoomViewRightSide();
        return true;
    case CockpitFace::CP_RIGHT:
        this->side = SIDE_LEFT;
        this->extendF22RightViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendF22RightViewRightSide();
        return true;
    case CockpitFace::CP_LEFT:
        this->side = SIDE_LEFT;
        this->extendF22LeftViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendF22LeftViewRightSide();
        return true;
    case CockpitFace::CP_REAR:
        this->side = SIDE_LEFT;
        this->extendF22RearViewLeftSide();
        this->side = SIDE_RIGHT;
        this->extendF22RearViewRightSide();
        return true;
    default:
        return false;
    }
}

// Vue avant : fuselage de chaque côté du tableau de bord.
void SCCockpitSides::extendFrontViewSide(int top) {
    this->repeatBand(top, 199, 0, 1, -0.5f, -0.5f);
}

// Vue rapprochée : bord incliné du tableau de bord.
void SCCockpitSides::extendZoomViewLeftSide() {
    this->repeatBand(162, 199, 0, 1, -1.1f, -1.1f);
}

void SCCockpitSides::extendZoomViewRightSide() {
    this->repeatBand(159, 199, 0, 1, -1.05f, -1.05f);
}

// F-16, vue de droite : rebord de la verrière ; cuisse du pilote à gauche, flanc et tuyau à droite.
void SCCockpitSides::extendF16RightViewLeftSide() {
    this->repeatBand(104, 199, 2, 1, 0.0f, 0.0f);
    this->fillColor(173, 199, 0, 176, 1, 0.37f);
    this->copyBox(0, 180, 20, 14, -22, 172);
    this->copyBox(0, 180, 20, 14, -50, 184);
    this->copyBox(0, 180, 20, 14, -43, 165);
    this->copyBox(0, 180, 20, 14, -72, 171);
    this->copyBox(0, 180, 20, 14, -96, 148);
    this->copyBox(0, 180, 20, 14, -90, 186);
    this->copyBox(0, 180, 20, 14, -113, 167);
}

void SCCockpitSides::extendF16RightViewRightSide() {
    this->repeatBand(110, 199, 0, 1, -0.04f, -0.1f, 30);
}

// F-16, vue de gauche : rebord de la verrière et flanc à gauche, console et ses boutons à droite.
void SCCockpitSides::extendF16LeftViewLeftSide() {
    this->repeatBand(115, 199, 0, 1, -0.1f, -0.13f, 30);
}

void SCCockpitSides::extendF16LeftViewRightSide() {
    this->repeatBand(88, 199, 0, 1, 0.045f, 0.06f, 30);
    this->fillColor(130, 199, 5, 132, 1, 0.1f);
    this->fillColor(148, 199, 16, 152, 1, 0.1f);
    this->fillColor(158, 199, 9, 166, 1, 0.1f);
    this->fillColor(173, 199, 0, 174, 1, 0.1f);
    this->fillColor(188, 199, 5, 194, 1, 0.1f);
    this->fillColor(147, 150, 0, 148, 1, -1.0f, -1.0f);
    this->mirrorBox(4, 130, 136);
    this->mirrorBox(3, 151, 162);
    this->mirrorBox(7, 163, 173);
    this->mirrorBox(4, 177, 199);
    this->copyBox(15, 166, 9, 9, -44, 162);
    this->copyBox(5, 148, 14, 13, -64, 142);
    this->copyBox(15, 166, 9, 9, -90, 157);
    this->copyBox(5, 175, 10, 8, -76, 166);
    this->copyBox(5, 148, 14, 13, -112, 138);
}

// F-16, vue arrière : le siège est symétrique, la moitié cachée est le miroir de la moitié visible ; à droite, arceau de la verrière et son rivet.
void SCCockpitSides::extendF16RearViewLeftSide() {
    this->repeatBand(11, 199, 0, 1, 0.0f, 0.0f);
    this->mirrorView(8);
}

void SCCockpitSides::extendF16RearViewRightSide() {
    this->repeatBand(115, 199, 0, 1, -1.1f, -1.5f, 26);
    this->copyBox(2, 112, 9, 7, -44, 161);
}

// F-22, vue de droite : rebord de la verrière, flanc ; fin de l'écran à gauche, fin de la poignée à droite.
void SCCockpitSides::extendF22RightViewLeftSide() {
    this->repeatBand(138, 199, 0, 1, -0.1f, -0.1f);
    this->fillColor(165, 199, 0, 170, 1, -0.1f);
    this->fillColor(179, 188, 0, 185, 1, -1.0f, 0.0f);
    this->repeatBand(189, 199, 0, 1, -1.0f, -1.0f);
}

void SCCockpitSides::extendF22RightViewRightSide() {
    this->repeatBand(122, 199, 0, 1, 0.0f, 0.0f);
    this->repeatBand(122, 152, 14, 1, 0.0f, 0.0f);
    this->fillColor(137, 143, 0, 140, 1, -1.6f, -0.2f);
    this->fillColor(183, 199, 0, 178);
    this->fillColor(185, 199, 0, 190, 1, -1.0f, 0.0f);
}

// F-22, vue de gauche : rebord de la verrière et flanc.
void SCCockpitSides::extendF22LeftViewLeftSide() {
    this->repeatBand(126, 199, 0, 1, 0.0f, 0.0f);
    this->repeatBand(126, 170, 10, 1, 0.0f, 0.0f);
}

void SCCockpitSides::extendF22LeftViewRightSide() {
    this->repeatBand(143, 199, 0, 1, -0.07f, -0.08f, 15);
    this->fillColor(177, 199, 0, 177, 1, -0.08f);
    this->fillColor(183, 199, 0, 184, 1, -0.3f);
    this->repeatBand(193, 199, 0, 1, -0.7f, -0.7f);
}

// F-22, vue arrière : dos de l'avion, aile, rebord de la verrière.
void SCCockpitSides::extendF22RearViewLeftSide() {
    this->repeatBand(116, 199, 0, 1, 0.0f, -0.4f, 17);
    this->repeatBand(161, 199, 0, 1, -0.4f, -0.55f, 12);
}

void SCCockpitSides::extendF22RearViewRightSide() {
    this->repeatBand(116, 199, 0, 1, 0.0f, -0.4f, 17);
    this->repeatBand(163, 199, 0, 1, -0.4f, -0.55f, 12);
}
