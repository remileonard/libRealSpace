//
//  WOGCredit.cpp
//  libRealSpace

#include "WOGCredit.h"

WOGCredit::WOGCredit() {
}

WOGCredit::~WOGCredit() {
    for (int i = 0; i < ARCHIVE_COUNT; i++) {
        this->shapes[i].release();
        this->palettes[i].release();
    }
    delete this->canvas;
    delete this->page;
    delete this->picture;
}

void WOGCredit::loadPak(PakArchive &archive, const std::string &name) {
    TreEntry *file = Assets.GetEntryByName(name);
    archive.InitFromRAM(name.c_str(), file->data, file->size);
}

void WOGCredit::init(void) {
    this->canvas = new FrameBuffer(320, 200);
    this->canvas->fillWithColor(0);
    this->page = new FrameBuffer(320, 200);
    this->page->fillWithColor(0);
    this->picture = new FrameBuffer(320, 200);
    this->loadPak(this->shapes[0], Assets.conv_pak_filename);
    this->loadPak(this->shapes[1], Assets.optshps_filename);
    this->loadPak(this->palettes[0], Assets.conv_pal_filename);
    this->loadPak(this->palettes[1], Assets.optpals_filename);
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\MIDGAMES\\MYCREDIT.IFF");
    this->pages.InitFromRam(file->data, file->size);
    for (std::string name : this->pages.fonts) {
        std::transform(name.begin(), name.end(), name.begin(), ::toupper);
        std::string font_file = "..\\..\\DATA\\FONTS\\" + name + ".SHP";
        this->fonts.push_back(FontManager.GetFont(font_file.c_str()));
    }
    this->credits.frames_per_second = 60;
    this->shown_rgb = std::vector<uint8_t>(768, 0);
}

void WOGCredit::setTitleImage(FrameBuffer *image, const VGAPalette &colors) {
    memcpy(this->canvas->framebuffer, image->framebuffer, (size_t)image->width * image->height);
    this->page_palette = colors;
    this->shown_rgb = WOGCredit::gameColors(colors);
}

std::vector<uint8_t> WOGCredit::gameColors(const VGAPalette &colors) {
    std::vector<uint8_t> rgb;
    for (const Texel &color : colors.colors) {
        rgb.push_back(color.r >> 2);
        rgb.push_back(color.g >> 2);
        rgb.push_back(color.b >> 2);
    }
    return rgb;
}

void WOGCredit::begin(void) {
    this->started = true;
    Mixer.stopMusic();
    Mixer.switchBank(0);
    Mixer.playMusic(CREDITS_TUNE);
    this->setShownPalette(this->shown_rgb);
    this->screen = Screen::SCROLL;
    this->phase = Phase::SCROLL;
    this->frame_tick = this->now();
    this->setWait(1);
    printf("WOG CREDITS: pages, morceau %d\n", CREDITS_TUNE);
}

void WOGCredit::setWait(uint32_t ticks) {
    this->wait_start = this->now();
    this->wait_ticks = ticks;
}

bool WOGCredit::waitExpired(void) {
    return this->now() - this->wait_start >= this->wait_ticks;
}

bool WOGCredit::checkSkip(void) {
    return Game->getKeyboard()->isActionJustPressed(InputAction::KEY_ESCAPE);
}

// Fondu du jeu : des balayages d'écran par niveau de couleur, toutes les couleurs arrivent ensemble
void WOGCredit::startFade(const std::vector<uint8_t> &target, Phase next) {
    SCCredit::startFade(target, next);
    this->fade_origin = this->shown_rgb;
    int levels = 0;
    for (size_t i = 0; i < target.size(); i++) {
        levels = (std::max)(levels, std::abs((int)target[i] - (int)this->fade_origin[i]));
    }
    this->fade_ticks = (uint64_t)levels * this->sweeps_per_level * 60 / SWEEPS_PER_SECOND;
}

bool WOGCredit::stepFade(void) {
    uint64_t elapsed = this->now() - this->phase_tick;
    if (elapsed >= this->fade_ticks) {
        this->setShownPalette(this->fade_target);
        return true;
    }
    float progress = (float)elapsed / (float)this->fade_ticks;
    std::vector<uint8_t> rgb = this->fade_origin;
    for (size_t i = 0; i < rgb.size(); i++) {
        float change = ((float)this->fade_target[i] - (float)this->fade_origin[i]) * progress;
        rgb[i] = (uint8_t)((float)this->fade_origin[i] + change);
    }
    this->setShownPalette(rgb);
    return false;
}

void WOGCredit::drawPicture(const WOGCreditsAction &action) {
    if (action.palette != WOGCreditsParser::NO_PALETTE) {
        PakEntry *colors = this->palettes[action.archive].GetEntry(action.palette);
        ByteStream reader(colors->data, colors->size);
        this->page_palette.ReadPatch(&reader);
    }
    RSImageSet *images = new RSImageSet();
    images->InitFromPakEntry(this->shapes[action.archive].GetEntry(action.shape));
    RLEShape *shape = images->GetShape((size_t)action.image + 1);
    Point2D position = {
        action.x,
        action.y
    };
    shape->SetPosition(&position);
    size_t screen_size = (size_t)this->page->width * this->page->height;
    memcpy(this->picture->framebuffer, this->page->framebuffer, screen_size);
    this->picture->drawShape(shape);
    int width = action.clip_right - action.clip_left + 1;
    for (int y = action.clip_top; y <= action.clip_bottom; y++) {
        int offset = y * this->page->width + action.clip_left;
        memcpy(this->page->framebuffer + offset, this->picture->framebuffer + offset, width);
    }
    images->releaseShapes();
    delete images;
}

// drawShapeText du jeu : y est la ligne de base ; un espace compte pour 6 points dans la largeur du texte centré
void WOGCredit::print(FrameBuffer *target, const WOGCreditsAction &action) {
    RSFont *font = this->fonts[action.font];
    Point2D position = {
        action.x,
        action.y - 1 - font->GetShapeForChar('A')->topDist
    };
    if (action.centered) {
        int width = 0;
        for (char letter : action.text) {
            if (letter == ' ') {
                width += SPACE_WIDTH;
            } else {
                width += font->GetShapeForChar(letter)->rightDist + LETTER_GAP;
            }
        }
        position.x -= width / 2;
    }
    target->printText(font, &position, (char *)action.text.c_str(), 0, 0, (uint32_t)action.text.size(), LETTER_GAP, 0);
}

void WOGCredit::showPage(void) {
    memcpy(this->canvas->framebuffer, this->page->framebuffer, (size_t)this->page->width * this->page->height);
    this->page->fillWithColor(0);
}

void WOGCredit::runActions(void) {
    while (this->next_action_index < this->pages.actions.size()) {
        const WOGCreditsAction &action = this->pages.actions[this->next_action_index];
        switch (action.kind) {
        case WOGCreditsAction::SHOW_PAGE:
            if (!this->waitExpired()) {
                return;
            }
            this->page_step = PageStep::BLACK;
            this->startFade(std::vector<uint8_t>(768, 0), Phase::SCROLL);
            return;
        case WOGCreditsAction::DRAW_PICTURE:
            this->drawPicture(action);
            break;
        case WOGCreditsAction::PRINT_ON_PAGE:
            this->print(this->page, action);
            break;
        case WOGCreditsAction::PRINT_ON_SCREEN:
            this->print(this->canvas, action);
            break;
        case WOGCreditsAction::WAIT:
            if (!this->waitExpired()) {
                return;
            }
            this->setWait(action.ticks);
            break;
        }
        this->next_action_index++;
    }
    this->page_step = PageStep::LAST_PAGE;
}

void WOGCredit::scrollStep(void) {
    switch (this->page_step) {
    case PageStep::ACTIONS:
        this->runActions();
        break;
    case PageStep::BLACK:
        if (this->now() - this->phase_tick >= BLACK_TICKS) {
            this->showPage();
            this->setWait(this->pages.actions[this->next_action_index].ticks);
            this->next_action_index++;
            this->page_step = PageStep::ACTIONS;
            this->startFade(WOGCredit::gameColors(this->page_palette), Phase::SCROLL);
        }
        break;
    case PageStep::LAST_PAGE:
        if (this->waitExpired()) {
            printf("WOG CREDITS: derniere page, fondu\n");
            Mixer.stopMusic(true);
            this->sweeps_per_level = END_SWEEPS;
            this->startFade(std::vector<uint8_t>(768, 0), Phase::DONE);
        }
        break;
    }
}

void WOGCredit::drawScroll(FrameBuffer *fb) {
    fb->blit(this->canvas->framebuffer, 0, 0, 320, 200);
}

void WOGCredit::runFrame(void) {
    if (this->started && this->checkSkip()) {
        printf("WOG CREDITS: quitte par le joueur, action %zu\n", this->next_action_index);
        this->phase = Phase::DONE;
    }
    SCCredit::runFrame();
}
