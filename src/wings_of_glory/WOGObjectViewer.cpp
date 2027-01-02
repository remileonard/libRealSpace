//
//  WOGObjectViewer.cpp
//  libRealSpace
//

#include "WOGObjectViewer.h"
#include <algorithm>
#include <cmath>

static const int BOARD_Y = 142;
static const int TITLE_X = 111;
static const int TITLE_Y = 165;
static const int TITLE_TEXT_CENTER = 172;
static const int TITLE_TEXT_Y = 165;
static const int KNOB_X = 85;
static const int KNOB_Y = BOARD_Y + 20;
static const uint8_t TUNE_VIEWER = 6;

// Caméra de GAMEFLOW\OBJWORLD.IFF : image de 320 x 141 en haut de l'écran, angle de 40 degrés entre l'axe et un coin.
static const float VIEW_HALF_WIDTH = 160.0f;
static const float VIEW_HALF_HEIGHT = 70.0f;
static const float VIEW_CENTER_Y = 70.0f;
static const float VIEW_ANGLE = 40.0f;
static const float SCREEN_HALF_HEIGHT = 100.0f;
static const float PIXEL_RATIO = 1.2f;

WOGObjectViewer::WOGObjectViewer() {
    this->music_bank = 0;
    this->music_track = TUNE_VIEWER;
}

WOGObjectViewer::~WOGObjectViewer() {
    this->releaseObject();
    for (WOGObjectViewerButton *button : this->viewer_buttons) {
        delete button;
    }
    for (RSImageSet *image : this->images) {
        image->releaseShapes();
        delete image;
    }
    this->title_font.releaseLetters();
}

void WOGObjectViewer::init(void) {
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "OBJVIEW.IFF");
    this->catalog.InitFromRam(entry->data, entry->size);
    this->loadImages();
    this->loadWorld();
    this->createButtons();
    this->selectObject(0);
    this->last_frame = SDL_GetTicks();
}

void WOGObjectViewer::loadImages(void) {
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "OBJVIEW.PAK");
    PakArchive archive;
    archive.InitFromRAM("OBJVIEW.PAK", entry->data, entry->size);
    for (int i = 0; i < IMAGE_COUNT; i++) {
        PakEntry *pak_entry = archive.GetEntry(i);
        PakArchive shapes;
        shapes.InitFromRAM("OBJVIEW.PAK: images", pak_entry->data, pak_entry->size);
        RSImageSet *image = new RSImageSet();
        if (i == IMAGE_FONT) {
            this->title_font.InitFromPAK(&shapes);
        } else {
            image->InitFromSubPakEntry(&shapes);
        }
        this->images.push_back(image);
        shapes.release();
    }
    archive.release();

    TreEntry *palette_entry = Assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    RSPalette viewer_palette;
    viewer_palette.initFromFileRam(palette_entry->data, palette_entry->size);
    this->palette = *viewer_palette.GetColorPalette();
}

void WOGObjectViewer::loadWorld(void) {
    TreEntry *entry = Assets.GetEntryByName(Assets.gameflow_root_path + "OBJWORLD.IFF");
    RSWorld world;
    world.InitFromRAM(entry->data, entry->size);
    Renderer.setObjectLight(world.light_ambient_weight, world.light_weight, world.light_direction[0], world.light_direction[1], world.light_direction[2]);
}

// Le point (x, y) est l'origine de l'image, comme dans drawShape du jeu.
void WOGObjectViewer::placeImage(RLEShape *shape, int x, int y) {
    Point2D position;
    position.x = x - shape->GetLeft();
    position.y = y - shape->GetTop();
    shape->SetPosition(&position);
}

void WOGObjectViewer::drawImage(ViewerImage image, size_t index, int x, int y) {
    RLEShape *shape = this->images[image]->GetShape(index);
    this->placeImage(shape, x, y);
    VGA.getFrameBuffer()->drawShape(shape);
}

WOGObjectViewerButton *WOGObjectViewer::addButton(ViewerImage image, size_t down_index, Point2D position, Point2D size, std::function<void()> left, std::function<void()> right, bool repeat) {
    WOGObjectViewerButton *button = new WOGObjectViewerButton();
    Point2D screen_position;
    screen_position.x = position.x;
    screen_position.y = position.y + BOARD_Y;
    button->initBehavior(left, screen_position, size);
    button->on_right_click = right;
    button->repeat = repeat;
    button->appearance[SCButton::APR_UP] = *this->images[image]->GetShape(0);
    button->appearance[SCButton::APR_DOWN] = *this->images[image]->GetShape(down_index);
    this->placeImage(&button->appearance[SCButton::APR_UP], screen_position.x, screen_position.y);
    this->placeImage(&button->appearance[SCButton::APR_DOWN], screen_position.x, screen_position.y);
    this->viewer_buttons.push_back(button);
    return button;
}

void WOGObjectViewer::createButtons(void) {
    this->addButton(IMAGE_KNOB, 0, { 85, 20 }, { 155, 16 }, std::bind(&WOGObjectViewer::nextObject, this), std::bind(&WOGObjectViewer::previousObject, this), false);
    this->addButton(IMAGE_PITCH_UP, 1, { 32, 7 }, { 15, 9 }, std::bind(&WOGObjectViewer::stepPitchUp, this), std::bind(&WOGObjectViewer::spinPitchUp, this), true);
    this->addButton(IMAGE_PITCH_DOWN, 1, { 32, 35 }, { 15, 9 }, std::bind(&WOGObjectViewer::stepPitchDown, this), std::bind(&WOGObjectViewer::spinPitchDown, this), true);
    this->addButton(IMAGE_TURN_LEFT, 1, { 6, 18 }, { 10, 15 }, std::bind(&WOGObjectViewer::stepTurnLeft, this), std::bind(&WOGObjectViewer::spinLeft, this), true);
    this->addButton(IMAGE_TURN_RIGHT, 1, { 63, 18 }, { 10, 15 }, std::bind(&WOGObjectViewer::stepTurnRight, this), std::bind(&WOGObjectViewer::spinRight, this), true);
    this->addButton(IMAGE_EXIT, 1, { 126, 45 }, { 73, 12 }, std::bind(&WOGObjectViewer::leave, this), std::bind(&WOGObjectViewer::leave, this), false);
    this->addButton(IMAGE_DISTANCE_MORE, 1, { 275, 7 }, { 15, 9 }, std::bind(&WOGObjectViewer::distanceMore, this), std::bind(&WOGObjectViewer::distanceMore, this), true);
    this->addButton(IMAGE_DISTANCE_LESS, 1, { 275, 35 }, { 15, 9 }, std::bind(&WOGObjectViewer::distanceLess, this), std::bind(&WOGObjectViewer::distanceLess, this), true);
}

void WOGObjectViewer::releaseObject(void) {
    if (this->entity == nullptr) {
        return;
    }
    Renderer.forgetObject(this->entity);
    delete this->entity;
    this->entity = nullptr;
}

void WOGObjectViewer::selectObject(size_t index) {
    this->releaseObject();
    this->current = index;
    const WOGShowCase &show_case = this->catalog.show_cases[index];
    std::string name = show_case.object_name;
    std::transform(name.begin(), name.end(), name.begin(), ::toupper);
    std::string path = Assets.object_root_path + name + ".IFF";
    TreEntry *entry = Assets.GetEntryByName(path);
    this->entity = new WOGEntity();
    this->entity->InitFromRAM(entry->data, entry->size, path);
    this->heading = show_case.heading;
    this->pitch = show_case.pitch;
    this->distance_step = show_case.distance_step;
    this->heading_speed = TURN_SPEED;
    this->pitch_speed = 0.0f;
    printf("WOG VIEWER: objet %zu %s \"%s\", distance %.0f m, rayon %.1f m, %zu triangles, %zu quadrilateres\n", index, name.c_str(), show_case.title.c_str(), this->distance_step * METERS_PER_STEP, this->entity->model_radius, this->entity->triangles.size(), this->entity->quads.size());
}

void WOGObjectViewer::nextObject(void) {
    this->selectObject((this->current + 1) % this->catalog.show_cases.size());
    this->flash_image = 1;
    this->flash_start = SDL_GetTicks();
}

void WOGObjectViewer::previousObject(void) {
    size_t count = this->catalog.show_cases.size();
    this->selectObject((this->current + count - 1) % count);
    this->flash_image = 3;
    this->flash_start = SDL_GetTicks();
}

// Le premier appui arrête la rotation en cours, les suivants tournent l'objet d'un pas.
void WOGObjectViewer::stepTurnLeft(void) {
    if (this->heading_speed != 0.0f) {
        this->heading_speed = 0.0f;
    } else {
        this->heading -= TURN_STEP;
    }
}

void WOGObjectViewer::stepTurnRight(void) {
    if (this->heading_speed != 0.0f) {
        this->heading_speed = 0.0f;
    } else {
        this->heading += TURN_STEP;
    }
}

void WOGObjectViewer::stepPitchUp(void) {
    if (this->pitch_speed != 0.0f) {
        this->pitch_speed = 0.0f;
    } else {
        this->pitch -= TURN_STEP;
    }
}

void WOGObjectViewer::stepPitchDown(void) {
    if (this->pitch_speed != 0.0f) {
        this->pitch_speed = 0.0f;
    } else {
        this->pitch += TURN_STEP;
    }
}

void WOGObjectViewer::spinLeft(void) {
    this->heading_speed = -TURN_SPEED;
}

void WOGObjectViewer::spinRight(void) {
    this->heading_speed = TURN_SPEED;
}

void WOGObjectViewer::spinPitchUp(void) {
    if (!this->catalog.show_cases[this->current].on_ground) {
        this->pitch_speed = -TURN_SPEED;
    }
}

void WOGObjectViewer::spinPitchDown(void) {
    if (!this->catalog.show_cases[this->current].on_ground) {
        this->pitch_speed = TURN_SPEED;
    }
}

void WOGObjectViewer::distanceMore(void) {
    this->changeDistance(1);
}

void WOGObjectViewer::distanceLess(void) {
    this->changeDistance(-1);
}

void WOGObjectViewer::changeDistance(int step) {
    int wanted = this->distance_step + step;
    if (step > 0 && wanted > MAX_DISTANCE_STEP) {
        return;
    }
    float distance = wanted * METERS_PER_STEP;
    if (distance > this->entity->model_radius * FAR_RADIUS_RATE || distance < this->entity->model_radius * NEAR_RADIUS_RATE) {
        return;
    }
    this->distance_step = wanted;
}

void WOGObjectViewer::leave(void) {
    Game->stopTopActivity();
}

WOGObjectViewerButton *WOGObjectViewer::buttonUnderMouse(void) {
    Point2D mouse = Mouse.getPosition();
    for (WOGObjectViewerButton *button : this->viewer_buttons) {
        if (mouse.x >= button->position.x && mouse.x < button->position.x + button->dimension.x && mouse.y >= button->position.y && mouse.y < button->position.y + button->dimension.y) {
            return button;
        }
    }
    return nullptr;
}

void WOGObjectViewer::runHeldAction(void) {
    if (this->held_mouse == MouseButton::LEFT) {
        this->held_button->onAction();
    } else {
        this->held_button->on_right_click();
    }
}

void WOGObjectViewer::pressButton(MouseButton::BUTTON_ID mouse_button) {
    WOGObjectViewerButton *button = this->buttonUnderMouse();
    if (button == nullptr || this->held_button != nullptr || Mouse.buttons[mouse_button].event != MouseButton::PRESSED) {
        return;
    }
    this->held_button = button;
    this->held_mouse = mouse_button;
    button->setAppearance(SCButton::APR_DOWN);
    if (button->repeat) {
        this->runHeldAction();
        this->next_repeat = SDL_GetTicks() + REPEAT_MS;
    }
}

void WOGObjectViewer::checkViewerButtons(void) {
    if (this->buttonUnderMouse() != nullptr) {
        Mouse.setMode(SCMouse::VISOR);
    } else {
        Mouse.setMode(SCMouse::CURSOR);
    }
    this->pressButton(MouseButton::LEFT);
    this->pressButton(MouseButton::RIGHT);
    if (this->held_button == nullptr) {
        return;
    }
    if (Mouse.buttons[this->held_mouse].event == MouseButton::RELEASED) {
        Mouse.buttons[this->held_mouse].event = MouseButton::NONE;
        this->held_button->setAppearance(SCButton::APR_UP);
        if (!this->held_button->repeat) {
            this->runHeldAction();
        }
        this->held_button = nullptr;
    } else if (this->held_button->repeat && SDL_GetTicks() >= this->next_repeat) {
        this->runHeldAction();
        this->next_repeat = SDL_GetTicks() + REPEAT_MS;
    }
}

void WOGObjectViewer::updateRotation(void) {
    uint32_t now = SDL_GetTicks();
    float seconds = (std::min)((now - this->last_frame) / 1000.0f, MAX_FRAME_SECONDS);
    this->last_frame = now;
    this->heading = std::fmod(this->heading + this->heading_speed * seconds + 360.0f, 360.0f);
    this->pitch += this->pitch_speed * seconds;
    if (this->pitch > 180.0f) {
        this->pitch -= 360.0f;
    } else if (this->pitch <= -180.0f) {
        this->pitch += 360.0f;
    }
    if (this->catalog.show_cases[this->current].on_ground && this->pitch > 0.0f) {
        this->pitch = this->pitch < 90.0f ? 0.0f : 180.0f;
    }
}

void WOGObjectViewer::drawObject(void) {
    Camera *camera = Renderer.getCamera();
    float focal = std::hypot(VIEW_HALF_WIDTH, VIEW_HALF_HEIGHT) / std::tan(VIEW_ANGLE * DEG_TO_RAD);
    float previous_fov = camera->fovy;
    float previous_offset = Renderer.verticalOffset;
    camera->resetRotate();
    Point3D eye;
    eye.x = 0.0f;
    eye.y = 0.0f;
    eye.z = this->distance_step * METERS_PER_STEP;
    camera->SetPosition(&eye);
    camera->fovy = 2.0f * radToDegree(std::atan(SCREEN_HALF_HEIGHT * PIXEL_RATIO / focal));
    camera->update();
    Renderer.verticalOffset = (SCREEN_HALF_HEIGHT - VIEW_CENTER_Y) / SCREEN_HALF_HEIGHT;
    Renderer.clearDepth();
    Renderer.initRenderCameraView();
    Renderer.pushMatrix();
    Renderer.rotateMatrix(-this->pitch, 1, 0, 0);
    Renderer.rotateMatrix(90.0f - this->heading, 0, 1, 0);
    Renderer.drawModel(this->entity, Renderer.lodLevel);
    Renderer.popMatrix();
    Renderer.verticalOffset = previous_offset;
    camera->fovy = previous_fov;
    camera->update();
}

// Le bouton rond clignote après un changement d'objet.
size_t WOGObjectViewer::knobImage(void) {
    if (this->flash_image == 0) {
        return 0;
    }
    uint32_t frame = (SDL_GetTicks() - this->flash_start) / REPEAT_MS;
    if (frame >= KNOB_FLASH_FRAMES) {
        this->flash_image = 0;
        return 0;
    }
    return this->flash_image + frame % 2;
}

void WOGObjectViewer::drawBoard(void) {
    FrameBuffer *frame_buffer = VGA.getFrameBuffer();
    this->drawImage(IMAGE_BOARD, 0, 0, BOARD_Y);
    for (WOGObjectViewerButton *button : this->viewer_buttons) {
        frame_buffer->drawShape(&button->appearance[button->getAppearance()]);
    }
    this->drawImage(IMAGE_KNOB, this->knobImage(), KNOB_X, KNOB_Y);
    this->drawImage(IMAGE_TITLE, 0, TITLE_X, TITLE_Y);
    std::string title = this->catalog.show_cases[this->current].title;
    Point2D position;
    position.x = TITLE_TEXT_CENTER - frame_buffer->getJustifiedTextWidth(&this->title_font, title, 1) / 2;
    position.y = TITLE_TEXT_Y;
    frame_buffer->printText(&this->title_font, &position, (char *)title.c_str(), 0, 0, (uint32_t)title.size(), 1, 0);
}

void WOGObjectViewer::runFrame(void) {
    this->checkKeyboard();
    this->checkViewerButtons();
    if (!this->isRunning()) {
        return;
    }
    this->updateRotation();

    VGA.activate();
    VGA.getFrameBuffer()->clear();
    VGA.setPalette(&this->palette);
    this->drawImage(IMAGE_BACKGROUND, 0, 0, 0);
    VGA.vSync();

    this->drawObject();

    VGA.activate();
    VGA.getFrameBuffer()->clear();
    VGA.setPalette(&this->palette);
    this->drawBoard();
    Mouse.draw();
    VGA.vSync();
}
