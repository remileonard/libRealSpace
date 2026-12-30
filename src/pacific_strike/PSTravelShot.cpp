#include "PSTravelShot.h"

std::vector<int> PSPaletteFade::readComponents(const VGAPalette &palette) {
    std::vector<int> components;
    components.reserve(COMPONENT_COUNT);
    for (const Texel &color : palette.colors) {
        components.push_back(color.r >> 2);
        components.push_back(color.g >> 2);
        components.push_back(color.b >> 2);
    }
    return components;
}

void PSPaletteFade::start(const VGAPalette &from, const VGAPalette &to) {
    std::vector<int> targets = PSPaletteFade::readComponents(to);
    this->values = PSPaletteFade::readComponents(from);
    this->gaps.assign(COMPONENT_COUNT, 0);
    this->directions.assign(COMPONENT_COUNT, 0);
    this->step_count = 0;
    for (int i = 0; i < COMPONENT_COUNT; i++) {
        this->gaps[i] = abs(targets[i] - this->values[i]);
        this->directions[i] = targets[i] > this->values[i] ? 1 : -1;
        this->step_count = (std::max)(this->step_count, this->gaps[i]);
    }
    this->accumulators.assign(COMPONENT_COUNT, this->step_count / 2);
    this->steps_left = this->step_count;
}

bool PSPaletteFade::step(void) {
    if (this->steps_left == 0) {
        return false;
    }
    for (int i = 0; i < COMPONENT_COUNT; i++) {
        this->accumulators[i] += this->gaps[i];
        if (this->accumulators[i] > this->step_count) {
            this->accumulators[i] -= this->step_count;
            this->values[i] += this->directions[i];
        }
    }
    this->steps_left--;
    return true;
}

void PSPaletteFade::apply(VGAPalette &palette) const {
    for (int i = 0; i < 256; i++) {
        palette.colors[i].r = convertFrom6To8((uint8_t)this->values[i * 3]);
        palette.colors[i].g = convertFrom6To8((uint8_t)this->values[i * 3 + 1]);
        palette.colors[i].b = convertFrom6To8((uint8_t)this->values[i * 3 + 2]);
        palette.colors[i].a = 255;
    }
}

void PSPaletteFade::fill(VGAPalette &palette, uint8_t red, uint8_t green, uint8_t blue) {
    for (Texel &color : palette.colors) {
        color.r = convertFrom6To8(red);
        color.g = convertFrom6To8(green);
        color.b = convertFrom6To8(blue);
        color.a = 255;
    }
}

void PSTravelShot::setSkipFlag(bool *skip_travel) {
    this->skip_travel = skip_travel;
}

void PSTravelShot::checkKeyboard(void) {
    Keyboard *kb = Game->getKeyboard();
    if (kb->isActionJustPressed(InputAction::KEY_ESCAPE)) {
        printf("PS TRAVEL: Echap, fin du voyage\n");
        *this->skip_travel = true;
        this->skipped = true;
    }
    if (kb->isActionJustPressed(InputAction::KEY_SPACE)) {
        this->skipped = true;
    }
    if (Mouse.buttons[MouseButton::LEFT].event == MouseButton::PRESSED) {
        Mouse.buttons[MouseButton::LEFT].event = MouseButton::NONE;
        this->skipped = true;
    }
}

void PSTravelShot::prepare(void) {
}

void PSTravelShot::openingDone(void) {
}

void PSTravelShot::loadTargetPalette(const std::string &filename, size_t entry) {
    this->loadPalette(filename, entry);
    this->target_palette = this->palette;
}

void PSTravelShot::startTimedFade(const VGAPalette &target) {
    this->fade.start(this->palette, target);
    this->fade_start = SDL_GetTicks();
    this->fade_steps = 0;
}

bool PSTravelShot::runTimedFade(void) {
    uint32_t due = (SDL_GetTicks() - this->fade_start) * FADE_STEPS_PER_SECOND / 1000;
    bool running = true;
    while (running && this->fade_steps < due) {
        running = this->fade.step();
        this->fade_steps++;
    }
    this->fade.apply(this->palette);
    return running;
}

void PSTravelShot::startOpening(void) {
    if (this->opening_index < this->opening_palettes.size()) {
        this->phase = Phase::OPENING;
        this->startTimedFade(this->opening_palettes[this->opening_index]);
        this->opening_index++;
        return;
    }
    this->phase = Phase::IMAGES;
    this->openingDone();
}

void PSTravelShot::runImages(void) {
    uint32_t tick = (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
    if (!this->skipped && this->images_shown > 0 && tick - this->last_tick < this->ticks_per_image) {
        return;
    }
    if (this->skipped || !this->drawNextImage()) {
        this->startClosing();
        return;
    }
    this->images_shown++;
    this->last_tick = tick;
    if (this->fade_steps_per_image == 0) {
        return;
    }
    for (int i = 0; i < this->fade_steps_per_image; i++) {
        this->fade.step();
    }
    this->fade.apply(this->palette);
}

void PSTravelShot::startClosing(void) {
    printf("PS TRAVEL: %d images%s\n", this->images_shown, this->skipped ? ", interrompu" : "");
    if (!this->has_closing) {
        this->stop();
        return;
    }
    this->phase = Phase::CLOSING;
    this->palette = this->target_palette;
    this->startTimedFade(this->closing_palette);
}

void PSTravelShot::stop(void) {
    Game->stopTopActivity();
}

void PSTravelShot::runFrame(void) {
    if (this->phase == Phase::START) {
        if (*this->skip_travel) {
            this->stop();
            return;
        }
        this->prepare();
        this->startOpening();
    }
    if (this->phase == Phase::OPENING) {
        if (this->skipped) {
            this->startClosing();
        } else if (!this->runTimedFade()) {
            this->startOpening();
        }
    }
    if (this->phase == Phase::IMAGES) {
        this->runImages();
    } else if (this->phase == Phase::CLOSING) {
        if (!this->runTimedFade()) {
            this->stop();
        }
    }
    VGA.activate();
    VGA.setPalette(&this->palette);
    VGA.getFrameBuffer()->blit(this->screen->framebuffer, 0, 0, 320, 200);
    VGA.vSync();
    if (this->phase != Phase::CLOSING) {
        this->checkKeyboard();
    }
}

void PSDepartureShot::init() {
    PSShot::init();
    this->loadTargetPalette("..\\..\\DATA\\MIDGAMES\\MIDGAME.PAL", 2);
    this->loadImages("..\\..\\DATA\\MIDGAMES\\DEPART.PAK", 24);
    PSPaletteFade::fill(this->palette, 0, 0, 0);
    PSPaletteFade::fill(this->closing_palette, 38, 27, 24);
    this->has_closing = true;
    this->fade_steps_per_image = 2;
}

void PSDepartureShot::setTexts(const std::string &place, const std::string &date) {
    this->printCentered("Leaving " + place + ":", 0);
    this->printCentered(date, 2);
}

void PSDepartureShot::printCentered(const std::string &text, int line) {
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\CONVFONT.SHP");
    Point2D position = {
        0,
        TEXT_TOP + line * LINE_HEIGHT
    };
    this->screen->printText(font, &position, (char *)text.c_str(), TEXT_COLOR, 0, (uint32_t)text.size(), 1, 0, TEXT_JUSTIFY_CENTER, TEXT_WIDTH);
}

void PSDepartureShot::prepare(void) {
    this->fade.start(this->palette, this->target_palette);
}

void PSArrivalShot::init() {
    PSShot::init();
    this->loadTargetPalette("..\\..\\DATA\\MIDGAMES\\MIDGAME.PAL", 1);
    this->loadImages("..\\..\\DATA\\MIDGAMES\\ARRIVE.PAK", 24);
    this->fade_steps_per_image = 2;
    VGAPalette sea;
    PSPaletteFade::fill(sea, 15, 33, 45);
    this->opening_palettes.push_back(sea);
    VGAPalette sand;
    PSPaletteFade::fill(sand, 46, 40, 27);
    this->opening_palettes.push_back(sand);
}

void PSArrivalShot::prepare(void) {
    this->palette = *VGA.getPalette();
    this->screen->blit(VGA.getFrameBuffer()->framebuffer, 0, 0, 320, 200);
}

void PSArrivalShot::openingDone(void) {
    this->screen->fillWithColor(0);
    this->fade.start(this->palette, this->target_palette);
}

PSRouteMapShot::~PSRouteMapShot() {
    delete this->map;
    for (auto text : this->label_texts) {
        delete text;
    }
    for (auto text : this->point_texts) {
        delete text;
    }
}

void PSRouteMapShot::init() {
    PSShot::init();
    this->loadMap();
    this->loadTargetPalette("..\\..\\DATA\\MIDGAMES\\MIDMAP.PAK", 6);
    PSPaletteFade::fill(this->palette, 38, 27, 24);
    this->opening_palettes.push_back(this->target_palette);
    this->setTicksPerImage(TICKS_PER_IMAGE);
}

void PSRouteMapShot::loadMap(void) {
    static const Point2D PIECES[] = {
        {
            0,
            0
        },
        {
            320,
            0
        },
        {
            0,
            200
        },
        {
            320,
            200
        },
        {
            0,
            400
        },
        {
            320,
            400
        }
    };
    this->map = new FrameBuffer(MAP_WIDTH, MAP_HEIGHT);
    this->map->fillWithColor(0);
    TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\MIDGAMES\\MIDMAP.PAK");
    PakArchive archive;
    archive.InitFromRAM("", file->data, file->size);
    size_t rank = 0;
    for (Point2D position : PIECES) {
        RSImageSet *piece = new RSImageSet();
        piece->InitFromPakEntry(archive.GetEntry(rank));
        RLEShape *shape = piece->GetShape(1);
        shape->SetPosition(&position);
        this->map->drawShape(shape);
        SCShot::releaseImages(piece);
        rank++;
    }
    archive.release();
}

FrameBuffer *PSRouteMapShot::renderText(const std::string &text) {
    RSFont *font = FontManager.GetFont("..\\..\\DATA\\FONTS\\MAPFONT.SHP");
    FrameBuffer *target = new FrameBuffer(VIEW_WIDTH, LABEL_HEIGHT);
    target->fillWithColor(255);
    Point2D position = {
        0,
        0
    };
    for (char letter : text) {
        if (letter == ' ') {
            position.x += SPACE_WIDTH;
        } else {
            target->printText(font, &position, &letter, 0, 0, 1, 0, 0);
        }
    }
    return target;
}

void PSRouteMapShot::setRoute(const PSMapDataParser::RouteMap &route) {
    this->route = route;
    for (const PSMapDataParser::Point &label : this->route.labels) {
        this->label_texts.push_back(this->renderText(label.text));
    }
    for (const PSMapDataParser::Point &point : this->route.points) {
        this->point_texts.push_back(this->renderText(point.text));
    }
    const PSMapDataParser::Point &first = this->route.points.front();
    this->view.x = (std::clamp)(first.x - VIEW_WIDTH / 2, 0, MAP_WIDTH - VIEW_WIDTH);
    this->view.y = (std::clamp)(first.y - VIEW_HEIGHT / 2, 0, MAP_HEIGHT - VIEW_HEIGHT);
    printf("PS TRAVEL: carte %d, %zu etiquettes, %zu points\n", this->route.id, this->route.labels.size(), this->route.points.size());
}

void PSRouteMapShot::prepare(void) {
    this->drawNextImage();
    this->images_shown++;
}

int PSRouteMapShot::moveAxis(int &position, int wanted, int maximum) {
    int gap = position - wanted;
    int direction = 0;
    if (gap > 1) {
        direction = -1;
    } else if (gap < -1) {
        direction = 1;
    }
    position += direction;
    if (wanted < 0) {
        position = 0;
        direction = 0;
    }
    if (position > maximum) {
        position = maximum;
        direction = 0;
    }
    return direction;
}

bool PSRouteMapShot::moveView(void) {
    int move_x = PSRouteMapShot::moveAxis(this->view.x, this->current.x - VIEW_WIDTH / 2, MAP_WIDTH - VIEW_WIDTH);
    int move_y = PSRouteMapShot::moveAxis(this->view.y, this->current.y - VIEW_HEIGHT / 2, MAP_HEIGHT - VIEW_HEIGHT);
    return move_x != 0 || move_y != 0;
}

void PSRouteMapShot::drawLabel(const PSMapDataParser::Point &point, FrameBuffer *text) {
    int x = point.x - this->view.x;
    int y = point.y - this->view.y;
    if (point.marker) {
        for (int row = -2; row <= 2; row++) {
            int half = abs(row) == 2 ? 1 : 2;
            for (int column = -half; column <= half; column++) {
                this->screen->plot_pixel(x + column, y + row, point.color);
            }
        }
    }
    int length = (int)point.text.size();
    if (point.align == PSMapDataParser::TextAlign::RIGHT) {
        x -= length;
    } else if (point.align == PSMapDataParser::TextAlign::CENTER) {
        x -= length * 5 / 2;
    }
    this->screen->blitLargeBuffer(text->framebuffer, VIEW_WIDTH, LABEL_HEIGHT, 0, 0, x, y + LABEL_OFFSET, VIEW_WIDTH, LABEL_HEIGHT);
}

Point2D PSRouteMapShot::drawSegment(const PSMapDataParser::Point &from, const PSMapDataParser::Point &to, int travelled) {
    int gap_x = to.x - from.x;
    int gap_y = to.y - from.y;
    bool horizontal = abs(gap_x) >= abs(gap_y);
    int step_x = gap_x > 0 ? 1 : -1;
    int step_y = gap_y > 0 ? 1 : -1;
    int major = horizontal ? abs(gap_x) : abs(gap_y);
    int minor = horizontal ? abs(gap_y) : abs(gap_x);
    int count = abs((travelled * (horizontal ? gap_x : gap_y)) >> 12);
    int error = 2 * minor - major;
    Point2D position = {
        from.x,
        from.y
    };
    for (int i = 0; i < count; i++) {
        bool turn = error >= 0;
        error += turn ? 2 * minor - 2 * major : 2 * minor;
        if (horizontal || turn) {
            position.x += step_x;
        }
        if (!horizontal || turn) {
            position.y += step_y;
        }
        for (int side = -1; side <= 1; side++) {
            int x = horizontal ? position.x : position.x + side;
            int y = horizontal ? position.y + side : position.y;
            this->screen->plot_pixel(x - this->view.x, y - this->view.y, from.color);
        }
    }
    return position;
}

void PSRouteMapShot::drawMap(void) {
    this->screen->blitLargeBuffer(this->map->framebuffer, MAP_WIDTH, MAP_HEIGHT, this->view.x, this->view.y, 0, 0, VIEW_WIDTH, VIEW_HEIGHT);
    for (size_t i = 0; i < this->route.labels.size(); i++) {
        this->drawLabel(this->route.labels[i], this->label_texts[i]);
    }
    for (size_t i = 0; i + 1 < this->points_reached; i++) {
        const PSMapDataParser::Point &from = this->route.points[i];
        const PSMapDataParser::Point &to = this->route.points[i + 1];
        this->drawSegment(from, to, FULL_SEGMENT);
        this->drawLabel(from, this->point_texts[i]);
        if (to.marker || from.next_label) {
            this->drawLabel(to, this->point_texts[i + 1]);
        }
    }
}

bool PSRouteMapShot::drawNextImage(void) {
    if (this->finished) {
        return false;
    }
    if (this->segment + 1 >= this->route.points.size()) {
        this->finished = true;
        this->points_reached = this->route.points.size();
        this->drawMap();
        this->drawLabel(this->route.points.back(), this->point_texts.back());
        this->setTicksPerImage(LAST_IMAGE_TICKS);
        return true;
    }
    const PSMapDataParser::Point &from = this->route.points[this->segment];
    if (this->points_reached == this->segment) {
        this->points_reached++;
        this->current.x = from.x;
        this->current.y = from.y;
    }
    bool moved = this->moveView();
    this->drawMap();
    this->current = this->drawSegment(from, this->route.points[this->segment + 1], this->progress);
    this->drawLabel(from, this->point_texts[this->segment]);
    if (this->progress < from.length) {
        this->progress += from.speed;
    }
    if (this->progress >= from.length && !moved) {
        this->segment++;
        this->progress = 0;
    }
    return true;
}
