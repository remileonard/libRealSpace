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
    delete this->page;
    delete this->picture;
}

uint32_t WOGCredit::now(void) {
    return (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
}

void WOGCredit::loadPak(PakArchive &archive, const std::string &name) {
    TreEntry *file = Assets.GetEntryByName(name);
    archive.InitFromRAM(name.c_str(), file->data, file->size);
}

void WOGCredit::init() {
    WOGShot::init();
    this->page = new FrameBuffer(320, 200);
    this->page->fillWithColor(0);
    this->picture = new FrameBuffer(320, 200);
    this->loadArchive("MIDGAM02.PAK");
    this->loadPalette(0);
    for (size_t i = 1; i <= TITLE_SUITES; i++) {
        this->addImages(i);
    }
    this->setTicksPerImage(TITLE_TICKS_PER_IMAGE);
    this->setTune(TITLE_TUNE);
    this->loadPak(this->shapes[0], Assets.conv_pak_filename);
    this->loadPak(this->shapes[1], Assets.optshps_filename);
    this->loadPak(this->palettes[0], Assets.conv_pal_filename);
    this->loadPak(this->palettes[1], Assets.optpals_filename);
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\MIDGAMES\\MYCREDIT.IFF");
    this->credits.InitFromRam(file->data, file->size);
    for (std::string name : this->credits.fonts) {
        std::transform(name.begin(), name.end(), name.begin(), ::toupper);
        std::string font_file = "..\\..\\DATA\\FONTS\\" + name + ".SHP";
        this->fonts.push_back(FontManager.GetFont(font_file.c_str()));
    }
    this->page_palette = this->black;
}

void WOGCredit::setWait(uint32_t ticks) {
    this->wait_start = WOGCredit::now();
    this->wait_ticks = ticks;
}

bool WOGCredit::waitExpired(void) {
    return WOGCredit::now() - this->wait_start >= this->wait_ticks;
}

void WOGCredit::checkKeyboard(void) {
    if (!Game->getKeyboard()->isActionJustPressed(InputAction::KEY_ESCAPE)) {
        return;
    }
    printf("WOG CREDITS: quitte par le joueur, action %zu\n", this->next_action_index);
    this->escaped = true;
    WOGShot::finish();
}

// fin des images du titre : la dernière reste à l'écran, sous la première ligne du générique
void WOGCredit::finish(void) {
    this->step = Step::HOLD;
    this->phase = Phase::TITLE_HOLD;
    this->setWait(TITLE_HOLD_TICKS);
}

void WOGCredit::startPages(void) {
    this->setTune(CREDITS_TUNE);
    this->startTune();
    this->setWait(1);
    this->phase = Phase::ACTIONS;
    printf("WOG CREDITS: pages, morceau %d\n", CREDITS_TUNE);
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
    SCShot::releaseImages(images);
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
    memcpy(this->screen->framebuffer, this->page->framebuffer, (size_t)this->page->width * this->page->height);
    this->page->fillWithColor(0);
    this->palette = this->page_palette;
}

void WOGCredit::runActions(void) {
    while (this->next_action_index < this->credits.actions.size()) {
        const WOGCreditsAction &action = this->credits.actions[this->next_action_index];
        switch (action.kind) {
        case WOGCreditsAction::SHOW_PAGE:
            if (!this->waitExpired()) {
                return;
            }
            this->setSweepsPerLevel(PAGE_SWEEPS);
            this->beginFade(Step::FADE_OUT);
            this->phase = Phase::PAGE_FADE_OUT;
            return;
        case WOGCreditsAction::DRAW_PICTURE:
            this->drawPicture(action);
            break;
        case WOGCreditsAction::PRINT_ON_PAGE:
            this->print(this->page, action);
            break;
        case WOGCreditsAction::PRINT_ON_SCREEN:
            this->print(this->screen, action);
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
    this->phase = Phase::LAST_PAGE;
}

void WOGCredit::updatePages(void) {
    switch (this->phase) {
    case Phase::TITLE:
        this->update();
        break;
    case Phase::TITLE_HOLD:
        if (this->waitExpired()) {
            this->startPages();
        }
        break;
    case Phase::ACTIONS:
        this->runActions();
        break;
    case Phase::PAGE_FADE_OUT:
        if (this->fadeProgress() >= 1.0f) {
            this->setWait(BLACK_TICKS);
            this->phase = Phase::PAGE_BLACK;
        }
        break;
    case Phase::PAGE_BLACK:
        if (this->waitExpired()) {
            this->showPage();
            this->setWait(this->credits.actions[this->next_action_index].ticks);
            this->next_action_index++;
            this->beginFade(Step::FADE_IN);
            this->phase = Phase::PAGE_FADE_IN;
        }
        break;
    case Phase::PAGE_FADE_IN:
        if (this->fadeProgress() >= 1.0f) {
            this->step = Step::HOLD;
            this->phase = Phase::ACTIONS;
        }
        break;
    case Phase::LAST_PAGE:
        if (this->waitExpired()) {
            Mixer.stopMusic(true);
            this->setSweepsPerLevel(END_SWEEPS);
            this->beginFade(Step::FADE_OUT);
            this->phase = Phase::LAST_FADE;
        }
        break;
    case Phase::LAST_FADE:
        if (this->fadeProgress() >= 1.0f) {
            WOGShot::finish();
        }
        break;
    }
}

void WOGCredit::runFrame(void) {
    if (!this->started) {
        this->startTune();
    }
    this->updatePages();
    this->present();
    if (this->isRunning()) {
        this->checkKeyboard();
    }
}
