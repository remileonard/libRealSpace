#include "GameUI.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include "../strike_commander/precomp.h"

namespace enhanced {

namespace {

const uint8_t TRANSPARENT_INDEX = 255;
const uint8_t TEXT_COLOR = 0;
const int CORNER = 8;
const float SCREEN_FRACTION = 0.85f;
// pixels between two letters
const int LETTER_SPACE = 1;

// source coordinate in the board for a destination coordinate: fixed corners, repeated middle
int sliceAxis(int d, int total, int srcTotal) {
    if (d < CORNER) {
        return d;
    }
    if (d >= total - CORNER) {
        return srcTotal - (total - d);
    }
    return CORNER + (d - CORNER) % (std::max)(1, srcTotal - 2 * CORNER);
}

}  // namespace

bool GameUI::init() {
    if (this->tried) {
        return this->ready;
    }
    this->tried = true;
    AssetManager &assets = AssetManager::getInstance();
    TreEntry *menu = assets.GetEntryByName(MAINMENU_PAK_PATH);
    TreEntry *palettes = assets.GetEntryByName(OPTPALS_PAK_PATH);
    this->font = RSFontManager::getInstance().GetFont("..\\..\\DATA\\FONTS\\OPTFONT.SHP");
    if (menu == nullptr || palettes == nullptr || this->font == nullptr) {
        printf("[enhanced] game UI: menu assets not found\n");
        return false;
    }
    RLEShape *capital = this->font->GetShapeForChar('A');
    if (capital != nullptr) {
        this->capHeight = capital->GetHeight();
    }
    // same recipe as the main menu: game palette plus the mountain, sky and silver board patches
    PakArchive menuPak;
    menuPak.InitFromRAM("MAINMENU.PAK", menu->data, menu->size);
    PakArchive pals;
    pals.InitFromRAM("OPTPALS.PAK", palettes->data, palettes->size);
    this->palette = new VGAPalette(*RSVGA::getInstance().getPalette());
    const int patches[2] = {OPTPALS_PAK_MOUTAIN_PALETTE_PATCH_ID, OPTPALS_PAK_SKY_PALETTE_PATCH_ID};
    for (int id : patches) {
        PakEntry *patch = pals.GetEntry(id);
        if (patch != nullptr) {
            ByteStream reader;
            reader.Set(patch->data, patch->size);
            this->palette->ReadPatch(&reader);
        }
    }
    PakEntry *boardPatch = menuPak.GetEntry(MAINMENU_PAK_BOARD_PALETTE);
    if (boardPatch != nullptr) {
        ByteStream reader;
        reader.Set(boardPatch->data, boardPatch->size);
        this->palette->ReadPatch(&reader);
    }
    PakEntry *boardEntry = menuPak.GetEntry(MAINMENU_PAK_BOARD_INDICE);
    if (boardEntry == nullptr) {
        return false;
    }
    PakArchive boardPak;
    boardPak.InitFromRAM("subPak board", boardEntry->data, boardEntry->size);
    PakEntry *boardShape = boardPak.GetEntry(0);
    if (boardShape == nullptr) {
        return false;
    }
    RLEShape board;
    Point2D origin = {0, 0};
    board.InitWithPosition(boardShape->data, boardShape->size, &origin);
    FrameBuffer source(UI_W, UI_H);
    source.fillWithColor(TRANSPARENT_INDEX);
    source.drawShape(&board);
    this->plateW = (std::min)(board.GetWidth(), UI_W);
    this->plateH = (std::min)(board.GetHeight(), UI_H);
    if (this->plateW < CORNER * 3 || this->plateH < CORNER * 3) {
        return false;
    }
    this->plate.resize((size_t)this->plateW * this->plateH);
    for (int y = 0; y < this->plateH; y++) {
        for (int x = 0; x < this->plateW; x++) {
            this->plate[(size_t)y * this->plateW + x] = source.framebuffer[y * UI_W + x];
        }
    }
    // shades of the board: bright top edge, dark bottom edge, brushed body
    this->light = this->plate[(size_t)1 * this->plateW + this->plateW / 2];
    this->dark = this->plate[(size_t)(this->plateH - 2) * this->plateW + this->plateW / 2];
    this->body = this->plate[(size_t)(this->plateH / 2) * this->plateW + this->plateW / 2];
    this->onBody = this->nearestColor(96, 168, 96);
    this->onHover = this->nearestColor(128, 200, 128);
    this->picture = new FrameBuffer(UI_W, UI_H);
    this->ready = true;
    printf("[enhanced] game UI: board %dx%d, shades light %d body %d dark %d\n", this->plateW, this->plateH, this->light,
           this->body, this->dark);
    return true;
}

void GameUI::begin(float mouseX, float mouseY, float logicalWidth, float logicalHeight, bool down, bool pressed) {
    this->viewW = (std::max)(1.0f, (float)ScreenImage::screenWidth());
    this->viewH = (std::max)(1.0f, (float)ScreenImage::screenHeight());
    this->scale = (std::max)(1.0f, this->viewH * SCREEN_FRACTION / (float)UI_H);
    this->originX = std::floor((this->viewW - (float)UI_W * this->scale) * 0.5f);
    this->originY = std::floor((this->viewH - (float)UI_H * this->scale) * 0.5f);
    this->cursorX = mouseX * (float)ScreenImage::windowWidth() / (std::max)(1.0f, logicalWidth) - (float)ScreenImage::screenX();
    this->cursorY = mouseY * this->viewH / (std::max)(1.0f, logicalHeight);
    this->mouseX = (int)std::floor((this->cursorX - this->originX) / this->scale);
    this->mouseY = (int)std::floor((this->cursorY - this->originY) / this->scale);
    this->mouseDown = down;
    this->mousePressed = pressed;
    this->picture->fillWithColor(TRANSPARENT_INDEX);
}

void GameUI::fillRect(int x, int y, int w, int h, uint8_t color) {
    for (int yy = y; yy < y + h; yy++) {
        for (int xx = x; xx < x + w; xx++) {
            if (xx >= 0 && yy >= 0 && xx < UI_W && yy < UI_H) {
                this->picture->framebuffer[yy * UI_W + xx] = color;
            }
        }
    }
}

// The board carries the recessed button slots (and faint texts) in its middle, so only its clean margins are used:
// corners and edges come from the margins, the inside repeats the brushed metal of the left margin column.
void GameUI::panel(int x, int y, int w, int h) {
    const int innerW = (std::max)(1, this->plateW - 2 * CORNER);
    const int innerH = (std::max)(1, this->plateH - 2 * CORNER);
    for (int dy = 0; dy < h; dy++) {
        for (int dx = 0; dx < w; dx++) {
            const bool left = dx < CORNER;
            const bool right = dx >= w - CORNER;
            const bool top = dy < CORNER;
            const bool bottom = dy >= h - CORNER;
            int sx = 0;
            int sy = 0;
            if ((left || right) && (top || bottom)) {
                sx = left ? dx : this->plateW - (w - dx);
                sy = top ? dy : this->plateH - (h - dy);
            } else if (top || bottom) {
                sx = CORNER + (dx - CORNER) % innerW;
                sy = top ? dy : this->plateH - (h - dy);
            } else if (left || right) {
                sx = left ? dx : this->plateW - (w - dx);
                sy = CORNER + (dy - CORNER) % innerH;
            } else {
                sx = CORNER + 1;
                sy = CORNER + (dy - CORNER) % innerH;
            }
            const int px = x + dx;
            const int py = y + dy;
            if (px >= 0 && py >= 0 && px < UI_W && py < UI_H) {
                this->picture->framebuffer[py * UI_W + px] = this->plate[(size_t)sy * this->plateW + sx];
            }
        }
    }
}

// The width is measured with the same letter space the text is drawn with, so centered texts stay centered.
int GameUI::textWidth(const std::string &text) const {
    return this->picture->getJustifiedTextWidth(this->font, text, LETTER_SPACE);
}

void GameUI::drawText(FrameBuffer *target, int x, int y, const std::string &text) {
    Point2D position = {x, y};
    target->printText(this->font, &position, (char *)text.c_str(), TEXT_COLOR, 0, (uint32_t)text.size(), LETTER_SPACE, 0);
}

void GameUI::label(const char *text, int centerX, int y, int scale) {
    std::string s = text;
    const int width = this->textWidth(s);
    if (scale <= 1) {
        this->drawText(this->picture, centerX - width / 2, y, s);
        return;
    }
    // draw once at font size on a scratch picture, then copy every pixel as a scale x scale block
    FrameBuffer scratch(UI_W, UI_H);
    scratch.fillWithColor(TRANSPARENT_INDEX);
    const int margin = 2;
    this->drawText(&scratch, margin, margin, s);
    const int srcW = (std::min)(UI_W, width + margin * 2 + 2);
    const int srcH = (std::min)(UI_H, this->capHeight + margin * 2 + 4);
    const int destX = centerX - (width * scale) / 2 - margin * scale;
    const int destY = y - margin * scale;
    for (int sy = 0; sy < srcH; sy++) {
        for (int sx = 0; sx < srcW; sx++) {
            const uint8_t color = scratch.framebuffer[sy * UI_W + sx];
            if (color != TRANSPARENT_INDEX) {
                this->fillRect(destX + sx * scale, destY + sy * scale, scale, scale, color);
            }
        }
    }
}

uint8_t GameUI::nearestColor(int r, int g, int b) const {
    int best = 0;
    int bestDistance = 1 << 30;
    for (int i = 0; i < 255; i++) {
        const Texel &c = this->palette->colors[i];
        const int dr = (int)c.r - r;
        const int dg = (int)c.g - g;
        const int db = (int)c.b - b;
        const int distance = dr * dr + dg * dg + db * db;
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    return (uint8_t)best;
}

// raised bevel; pressed = sunken
bool GameUI::drawButton(int x, int y, int w, int h, const char *text, bool pressed, uint8_t fill) {
    this->fillRect(x, y, w, h, fill);
    const uint8_t topLeft = pressed ? this->dark : this->light;
    const uint8_t bottomRight = pressed ? this->light : this->dark;
    this->fillRect(x, y, w, 1, topLeft);
    this->fillRect(x, y, 1, h, topLeft);
    if (pressed) {
        this->fillRect(x + 1, y + 1, w - 2, 1, topLeft);
        this->fillRect(x + 1, y + 1, 1, h - 2, topLeft);
    }
    this->fillRect(x, y + h - 1, w, 1, bottomRight);
    this->fillRect(x + w - 1, y, 1, h, bottomRight);
    if (!pressed) {
        this->fillRect(x + 1, y + h - 2, w - 2, 1, bottomRight);
        this->fillRect(x + w - 2, y + 1, 1, h - 2, bottomRight);
    }
    std::string s = text;
    const int width = this->textWidth(s);
    const int shift = pressed ? 1 : 0;
    // printText puts the top of the capitals one pixel below the given position
    this->drawText(this->picture, x + (w - width) / 2 + shift, y + (h - this->capHeight) / 2 - 1 + shift, s);
    return this->mouseX >= x && this->mouseX < x + w && this->mouseY >= y && this->mouseY < y + h && this->mousePressed;
}

bool GameUI::button(int x, int y, int w, int h, const char *text) {
    const bool hover = this->mouseX >= x && this->mouseX < x + w && this->mouseY >= y && this->mouseY < y + h;
    const bool held = hover && this->mouseDown;
    return this->drawButton(x, y, w, h, text, held, hover && !held ? this->light : this->body);
}

bool GameUI::toggle(int x, int y, int w, int h, const char *text, bool on) {
    const bool hover = this->mouseX >= x && this->mouseX < x + w && this->mouseY >= y && this->mouseY < y + h;
    const bool held = hover && this->mouseDown;
    const uint8_t fill = on ? (hover ? this->onHover : this->onBody) : (hover && !held ? this->light : this->body);
    return this->drawButton(x, y, w, h, text, on || held, fill);
}

void GameUI::sheet(const char *name) {
    std::string path = std::string("..\\..\\DATA\\FONTS\\") + name + ".SHP";
    TreEntry *entry = AssetManager::getInstance().GetEntryByName(path.c_str());
    if (entry == nullptr) {
        printf("[enhanced] game UI sheet: %s not found\n", path.c_str());
        return;
    }
    PakArchive pak;
    pak.InitFromRAM("sheet", entry->data, entry->size);
    RSImageSet images;
    images.InitFromPakArchive(&pak, 0);
    printf("[enhanced] game UI sheet %s: %d images\n", name, (int)images.GetNumImages());
    int x = 2;
    int y = 2;
    int rowHeight = 0;
    for (size_t i = 0; i < images.GetNumImages(); i++) {
        RLEShape *shape = images.GetShape(i);
        if (shape == nullptr) {
            continue;
        }
        const int w = shape->GetWidth();
        const int h = shape->GetHeight();
        if (x + w > UI_W - 2) {
            x = 2;
            y += rowHeight + 2;
            rowHeight = 0;
        }
        Point2D position = {x, y};
        shape->SetPosition(&position);
        this->picture->drawShape(shape);
        x += w + 2;
        rowHeight = (std::max)(rowHeight, h);
    }
}

// arrow: head triangle and a short tail with a black outline, drawn at twice the size in the image to keep its half pixels
void GameUI::drawCursor(float scale) {
    if (this->cursorImage.width() == 0) {
        this->cursorImage = r4::raster::Surface(28, 42, r4::raster::Format::RGBA8);
        this->cursorImage.clear(r4::raster::rgba(0, 0, 0, 0));
        // in half pixels from the top left of the image, the tip at (2, 2)
        const int outlineHead[6] = {0, 0, 0, 35, 26, 23};
        const int outlineTail[8] = {7, 23, 18, 23, 23, 40, 12, 40};
        const int head[6] = {2, 2, 2, 32, 23, 23};
        const int tail[8] = {9, 23, 16, 23, 21, 38, 14, 38};
        this->cursorImage.fillPolygon(outlineHead, 3, r4::raster::rgba(0, 0, 0));
        this->cursorImage.fillPolygon(outlineTail, 4, r4::raster::rgba(0, 0, 0));
        this->cursorImage.fillPolygon(head, 3, r4::raster::rgba(255, 255, 255));
        this->cursorImage.fillPolygon(tail, 4, r4::raster::rgba(255, 255, 255));
    }
    const float s = (std::max)(1.0f, scale * 0.9f);
    this->cursorLayer.show(this->cursorImage, (int)std::lround(this->cursorX - s), (int)std::lround(this->cursorY - s), (int)std::lround(14.0f * s), (int)std::lround(21.0f * s), 1.0f, true);
}

void GameUI::hud(const char *text) {
    if (!this->ready) {
        return;
    }
    this->viewW = (std::max)(1.0f, (float)ScreenImage::screenWidth());
    this->viewH = (std::max)(1.0f, (float)ScreenImage::screenHeight());
    this->scale = (std::max)(1.0f, std::floor(this->viewH / 500.0f));
    this->originX = 8.0f;
    this->originY = 8.0f;
    this->cursorX = -1.0f;
    this->cursorY = -1.0f;
    this->mouseX = -1;
    this->mouseY = -1;
    this->mouseDown = false;
    this->mousePressed = false;
    this->picture->fillWithColor(TRANSPARENT_INDEX);
    const std::string s = text;
    const int width = this->textWidth(s);
    this->fillRect(0, 0, width + 8, this->capHeight + 8, this->body);
    this->drawText(this->picture, 4, 3, s);
    this->end(false);
}

void GameUI::end(bool menu) {
    std::vector<unsigned char> rgba((size_t)UI_W * UI_H * 4);
    Texel *texels = this->picture->getTexture(this->palette);
    const Texel edge = this->palette->colors[this->dark];
    for (int i = 0; i < UI_W * UI_H; i++) {
        const bool clear = this->picture->framebuffer[i] == TRANSPARENT_INDEX;
        rgba[(size_t)i * 4] = clear ? edge.r : texels[i].r;
        rgba[(size_t)i * 4 + 1] = clear ? edge.g : texels[i].g;
        rgba[(size_t)i * 4 + 2] = clear ? edge.b : texels[i].b;
        rgba[(size_t)i * 4 + 3] = clear ? 0 : 255;
    }
    delete[] texels;
    if (this->image.width() != UI_W) {
        this->image = r4::raster::Surface(UI_W, UI_H, r4::raster::Format::RGBA8);
    }
    std::copy(rgba.begin(), rgba.end(), this->image.pixels());
    this->image.touch();
    const int w = (int)this->viewW;
    const int h = (int)this->viewH;
    if (menu) {
        // the game darkened under the panel
        if (this->shadeImage.width() == 0) {
            this->shadeImage = r4::raster::Surface(1, 1, r4::raster::Format::RGBA8);
            this->shadeImage.clear(r4::raster::rgba(0, 0, 0));
        }
        this->shadeLayer.show(this->shadeImage, 0, 0, w, h, 0.55f);
    }
    this->pictureLayer.show(this->image, (int)this->originX, (int)this->originY, (int)std::lround((float)UI_W * this->scale), (int)std::lround((float)UI_H * this->scale));
    if (menu) {
        this->drawCursor(this->scale);
    }
}

}  // namespace enhanced
