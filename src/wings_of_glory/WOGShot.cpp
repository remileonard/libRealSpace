//
//  WOGShot.cpp
//  libRealSpace
//

#include "WOGShot.h"

WOGShot::WOGShot() {
}

WOGShot::~WOGShot() {
    SCShot::releaseImages(this->held_image);
    this->archive.release();
    delete this->screen;
}

void WOGShot::init() {
    this->screen = new FrameBuffer(320, 200);
    this->screen->fillWithColor(0);
}

void WOGShot::loadArchive(const std::string &name) {
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\MIDGAMES\\" + name);
    this->archive.InitFromRAM(name.c_str(), file->data, file->size);
    printf("WOGShot: %s, %zu entrees\n", name.c_str(), this->archive.GetNumEntries());
}

void WOGShot::loadPalette(size_t entry) {
    PakEntry *colors = this->archive.GetEntry(entry);
    ByteStream reader(colors->data, colors->size);
    this->palette.ReadPatch(&reader);
    this->black = this->palette;
    for (int i = 0; i < 256; i++) {
        Texel *color = this->black.GetRGBColor(i);
        color->r = 0;
        color->g = 0;
        color->b = 0;
    }
}

void WOGShot::addImages(size_t entry) {
    shotBackground *layer = new shotBackground();
    layer->img = new RSImageSet();
    layer->img->InitFromPakEntry(this->archive.GetEntry(entry));
    this->layers.push_back(layer);
}

void WOGShot::setHeldImage(size_t entry, uint32_t ticks) {
    this->held_image = new RSImageSet();
    this->held_image->InitFromPakEntry(this->archive.GetEntry(entry));
    this->hold_ticks = ticks;
}

void WOGShot::setTicksPerImage(uint32_t ticks) {
    this->ticks_per_image = ticks;
}

void WOGShot::setLastImageTicks(uint32_t ticks) {
    this->hold_ticks = ticks;
}

void WOGShot::setTune(uint8_t tune) {
    this->tune = tune;
}

void WOGShot::setFadeIn(bool fade) {
    this->fade_in = fade;
}

void WOGShot::setFadeOut(bool fade) {
    this->fade_out = fade;
}

void WOGShot::setSweepsPerLevel(uint32_t sweeps) {
    this->sweeps_per_level = sweeps;
}

void WOGShot::setNext(std::function<void()> action) {
    this->next_action = action;
}

void WOGShot::checkKeyboard(void) {
    Keyboard *kb = Game->getKeyboard();
    bool click = Mouse.buttons[MouseButton::LEFT].event == MouseButton::PRESSED;
    if (click) {
        Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
    }
    this->escaped = kb->isActionJustPressed(InputAction::KEY_ESCAPE);
    if (click || this->escaped || kb->isActionJustPressed(InputAction::KEY_SPACE)) {
        printf("WOGShot: passee par le joueur, %d images\n", this->images_shown);
        this->finish();
    }
}

void WOGShot::onImageShown(size_t layer, size_t image) {
}

void WOGShot::finish(void) {
    printf("WOGShot: fin, %d images\n", this->images_shown);
    Mixer.stopMusic();
    Game->stopTopActivity();
    if (this->next_action && !this->escaped) {
        this->next_action();
    }
}

void WOGShot::startTune(void) {
    this->started = true;
    printf("WOGShot: %zu suites, morceau %d, %u tops par image, image tenue %u tops\n", this->layers.size(), this->tune, this->ticks_per_image, this->hold_ticks);
    Mixer.stopMusic();
    if (this->tune == NO_TUNE) {
        return;
    }
    Mixer.switchBank(0);
    Mixer.playMusic(this->tune);
}

void WOGShot::beginFade(Step fade) {
    int levels = 0;
    for (int i = 0; i < 256; i++) {
        const Texel *color = this->palette.GetRGBColor(i);
        levels = (std::max)(levels, color->r >> 2);
        levels = (std::max)(levels, color->g >> 2);
        levels = (std::max)(levels, color->b >> 2);
    }
    this->step = fade;
    this->fade_start = SDL_GetTicks();
    this->fade_duration = (uint32_t)levels * this->sweeps_per_level * 1000 / SWEEPS_PER_SECOND;
}

float WOGShot::fadeProgress(void) {
    uint32_t elapsed = SDL_GetTicks() - this->fade_start;
    if (elapsed >= this->fade_duration) {
        return 1.0f;
    }
    return (float)elapsed / (float)this->fade_duration;
}

void WOGShot::nextImage(uint32_t tick) {
    if (this->images_shown > 0 && tick - this->last_tick < this->ticks_per_image) {
        return;
    }
    this->last_tick = tick;
    if (this->current_layer < this->layers.size()) {
        shotBackground *animation = this->layers[this->current_layer];
        size_t layer = this->current_layer;
        size_t image = animation->frameCounter;
        this->screen->drawShape(animation->img->GetShape(image + 1));
        animation->frameCounter++;
        if (animation->frameCounter >= animation->img->sequence.size()) {
            this->current_layer++;
        }
        this->images_shown++;
        this->onImageShown(layer, image);
        return;
    }
    if (this->held_image == nullptr) {
        if (this->hold_ticks > 0) {
            this->step = Step::HOLD;
        } else {
            this->finish();
        }
        return;
    }
    this->screen->drawShape(this->held_image->GetShape(1));
    this->images_shown++;
    if (this->fade_in) {
        this->beginFade(Step::FADE_IN);
    } else {
        this->step = Step::HOLD;
    }
}

void WOGShot::update(void) {
    uint32_t tick = (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
    switch (this->step) {
    case Step::IMAGES:
        this->nextImage(tick);
        break;
    case Step::FADE_IN:
        if (this->fadeProgress() >= 1.0f) {
            this->step = Step::HOLD;
            this->last_tick = tick;
        }
        break;
    case Step::HOLD:
        if (tick - this->last_tick < this->hold_ticks) {
            break;
        }
        if (this->fade_out) {
            this->beginFade(Step::FADE_OUT);
        } else {
            this->finish();
        }
        break;
    case Step::FADE_OUT:
        if (this->fadeProgress() >= 1.0f) {
            printf("WOGShot: ecran noir, attente de la fin du morceau %d\n", this->tune);
            this->step = Step::TUNE_END;
        }
        break;
    case Step::TUNE_END:
        if (Mixer.getMusicID() == UINT32_MAX) {
            this->finish();
        }
        break;
    }
}

void WOGShot::present(void) {
    VGA.activate();
    VGA.setPalette(&this->palette);
    if (this->step == Step::FADE_IN) {
        VGA.interpolerPalettes(&this->black, &this->palette, this->fadeProgress());
    } else if (this->step == Step::FADE_OUT) {
        VGA.interpolerPalettes(&this->palette, &this->black, this->fadeProgress());
    } else if (this->step == Step::TUNE_END) {
        VGA.setPalette(&this->black);
    }
    VGA.getFrameBuffer()->blit(this->screen->framebuffer, 0, 0, 320, 200);
    VGA.vSync();
}

void WOGShot::runFrame(void) {
    if (!this->started) {
        this->startTune();
    }
    this->update();
    this->present();
    if (this->isRunning()) {
        this->checkKeyboard();
    }
}

void WOGTitleShot::init() {
    WOGShot::init();
    this->loadArchive("MIDGAM02.PAK");
    this->loadPalette(0);
    for (size_t i = 1; i <= TITLE_SUITES; i++) {
        this->addImages(i);
    }
    this->setTicksPerImage(TITLE_TICKS_PER_IMAGE);
    this->setLastImageTicks(TITLE_HOLD_TICKS);
    this->setTune(TITLE_TUNE);
}

FrameBuffer *WOGTitleShot::getScreen(void) {
    return this->screen;
}

void WOGTitleShot::checkKeyboard(void) {
    if (!Game->getKeyboard()->isActionJustPressed(InputAction::KEY_ESCAPE)) {
        return;
    }
    printf("WOGShot: titre quitte par le joueur, %d images\n", this->images_shown);
    this->escaped = true;
    this->finish();
}

WOGDepartureShot::~WOGDepartureShot() {
    SCShot::releaseImages(this->plaques);
    WOGDepartureShot::release(this->start_sound);
    WOGDepartureShot::release(this->loop_sound);
}

void WOGDepartureShot::release(MemSound *sound) {
    if (sound == nullptr) {
        return;
    }
    delete[] sound->data;
    delete sound;
}

void WOGDepartureShot::addSuites(size_t first, size_t count, size_t plaque_number) {
    this->loadPalette(first - 1);
    for (size_t i = 0; i < count; i++) {
        this->addImages(first + i);
    }
    this->plaque = plaque_number;
}

void WOGDepartureShot::setVariant(int variant) {
    this->loadArchive("MIDGAM11.PAK");
    switch (variant) {
    case 0:
        this->addSuites(1, 5, 0);
        break;
    case 1:
        this->addSuites(7, 6, 1);
        break;
    case 2:
        this->addSuites(31, 6, 5);
        break;
    case 3:
        this->addSuites(19, 5, 3);
        break;
    case 4:
        this->addSuites(14, 4, 2);
        break;
    case 5:
        this->addSuites(25, 5, 4);
        break;
    default:
        this->addSuites(1, 5, 6);
        break;
    }
    this->loadSounds();
    this->loadPlaques();
}

void WOGDepartureShot::loadSounds(void) {
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\NOISE\\MIDNOISE.PAK");
    PakArchive noises;
    noises.InitFromRAM("MIDNOISE.PAK", file->data, file->size);
    PakEntry *bank_entry = noises.GetEntry(SOUND_BANK);
    PakArchive bank;
    bank.InitFromRAM("", bank_entry->data, bank_entry->size);
    PakEntry *start_entry = bank.GetEntry(0);
    PakEntry *loop_entry = bank.GetEntry(1);
    this->start_sound = RSSound::instance().makeVoc(start_entry->data, start_entry->size, 0);
    this->loop_sound = RSSound::instance().makeVoc(loop_entry->data, loop_entry->size, 1);
    bank.release();
    noises.release();
}

void WOGDepartureShot::loadPlaques(void) {
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\GAMEFLOW\\LDEPLAK.SHP");
    PakEntry entry;
    entry.data = file->data;
    entry.size = file->size;
    this->plaques = new RSImageSet();
    this->plaques->InitFromPakEntry(&entry);
    printf("WOGShot: LDEPLAK.SHP, %zu plaques, plaque %zu\n", this->plaques->sequence.size(), this->plaque);
}

void WOGDepartureShot::onImageShown(size_t layer, size_t image) {
    if (layer == START_LAYER && image == START_IMAGE) {
        printf("WOGShot: bruit 0, image %d\n", this->images_shown);
        Mixer.playSoundVoc(this->start_sound->data, this->start_sound->size, SOUND_CHANNEL);
    }
    if (layer > START_LAYER && !this->loop_started && !Mixer.isSoundPlaying(SOUND_CHANNEL)) {
        printf("WOGShot: bruit 1 en boucle, image %d\n", this->images_shown);
        Mixer.playSoundVoc(this->loop_sound->data, this->loop_sound->size, SOUND_CHANNEL, -1);
        this->loop_started = true;
    }
}

void WOGDepartureShot::finish(void) {
    Mixer.stopSound(SOUND_CHANNEL);
    Point2D position = {
        PLAQUE_X,
        PLAQUE_Y
    };
    RLEShape *shape = this->plaques->GetShape(this->plaque + 1);
    shape->SetPosition(&position);
    this->screen->drawShape(shape);
    this->present();
    WOGShot::finish();
}
