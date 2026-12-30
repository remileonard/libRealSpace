#include "PSShot.h"
#include "PSState.h"

PSShot::PSShot() {
}

PSShot::~PSShot() {
    if (this->next_voice > 0) {
        Mixer.stopSound(VOICE_CHANNEL);
    }
    for (auto bank : this->speech_banks) {
        bank->release();
        delete bank;
    }
    this->speech.release();
    delete this->screen;
}

void PSShot::init() {
    this->screen = new FrameBuffer(320, 200);
    this->screen->fillWithColor(0);
}

void PSShot::loadPalette(const std::string &filename, size_t entry) {
    TreEntry *file = Assets.GetEntryByName(filename.c_str());
    PakArchive archive;
    archive.InitFromRAM("", file->data, file->size);
    PakEntry *colors = archive.GetEntry(entry);
    ByteStream reader(colors->data, colors->size);
    this->palette.ReadPatch(&reader);
    archive.release();
}

void PSShot::readImages(const std::string &filename, int y, std::vector<shotBackground *> &images) {
    TreEntry *file = AssetManager::getInstance().GetEntryByName(filename.c_str());
    PakArchive archive;
    archive.InitFromRAM("", file->data, file->size);
    size_t count = 0;
    for (size_t i = 0; i < archive.GetNumEntries(); i++) {
        shotBackground *layer = new shotBackground();
        layer->img = new RSImageSet();
        layer->img->InitFromPakEntry(archive.GetEntry(i));
        Point2D position = {
            0,
            y
        };
        for (auto shape : layer->img->shapes) {
            shape->SetPosition(&position);
        }
        count += layer->img->sequence.size();
        images.push_back(layer);
    }
    printf("PSShot: %s, %zu animations, %zu images\n", filename.c_str(), archive.GetNumEntries(), count);
    archive.release();
}

void PSShot::loadImages(const std::string &filename, int y) {
    PSShot::readImages(filename, y, this->layers);
}

void PSShot::addVoice(size_t bank, size_t rank) {
    if (this->speech.GetNumEntries() == 0) {
        TreEntry *file = Assets.GetEntryByName("..\\..\\DATA\\GAMEFLOW\\STRTSPCH.PAK");
        this->speech.InitFromRAM("STRTSPCH.PAK", file->data, file->size);
    }
    PakEntry *bank_entry = this->speech.GetEntry(bank);
    PakArchive *archive = new PakArchive();
    archive->InitFromRAM("", bank_entry->data, bank_entry->size);
    this->speech_banks.push_back(archive);
    this->voices.push_back(archive->GetEntry(rank));
}

void PSShot::setTicksPerImage(uint32_t ticks) {
    this->ticks_per_image = ticks;
}

void PSShot::checkKeyboard(void) {
    Keyboard *kb = Game->getKeyboard();
    if (kb->isActionJustPressed(InputAction::KEY_SPACE)) {
        Game->stopTopActivity();
        return;
    }
    SCShot::checkKeyboard();
}

bool PSShot::drawAndAdvance(std::vector<shotBackground *> &images, size_t &layer, FrameBuffer *target) {
    if (layer >= images.size()) {
        return false;
    }
    shotBackground *animation = images[layer];
    target->drawShape(animation->img->GetShape(animation->frameCounter + 1));
    animation->frameCounter++;
    if (animation->frameCounter >= animation->img->sequence.size()) {
        layer++;
    }
    return true;
}

bool PSShot::drawNextImage(void) {
    return PSShot::drawAndAdvance(this->layers, this->current_layer, this->screen);
}

void PSShot::updateVoices(void) {
    if (this->next_voice >= this->voices.size()) {
        return;
    }
    if (this->next_voice > 0 && Mixer.isSoundPlaying(VOICE_CHANNEL)) {
        return;
    }
    PakEntry *voice = this->voices[this->next_voice];
    this->next_voice++;
    printf("PSShot: voix %zu sur %zu, image %d\n", this->next_voice, this->voices.size(), this->images_shown);
    Mixer.playSoundVoc(voice->data, voice->size, VOICE_CHANNEL);
}

void PSShot::runFrame(void) {
    uint32_t tick = (uint32_t)((uint64_t)SDL_GetTicks() * 60 / 1000);
    if (this->images_shown == 0 || tick - this->last_tick >= this->ticks_per_image) {
        if (!this->drawNextImage()) {
            printf("PSShot: fin, %d images\n", this->images_shown);
            Game->stopTopActivity();
            return;
        }
        this->images_shown++;
        this->last_tick = tick;
        this->updateVoices();
    }
    VGA.activate();
    VGA.setPalette(&this->palette);
    VGA.getFrameBuffer()->blit(this->screen->framebuffer, 0, 0, 320, 200);
    VGA.vSync();
    this->checkKeyboard();
}

void PSDeckReturnShot::setPlane(const std::string &plane) {
    const std::string folder = "..\\..\\DATA\\MIDGAMES\\";
    this->loadPalette(folder + "SKYWISE.PAK", 0);
    this->loadImages(folder + "BACKGRND.PAK", 0);
    this->setTicksPerImage(4);
    std::vector<shotBackground *> plane_images;
    std::vector<shotBackground *> elevator_images;
    PSShot::readImages(folder + plane + ".PAK", 0, plane_images);
    PSShot::readImages(folder + "ELEVATOR.PAK", 0, elevator_images);
    this->recordAscent(plane_images, elevator_images);
    for (auto image : plane_images) {
        SCShot::releaseImages(image->img);
        delete image;
    }
    for (auto image : elevator_images) {
        SCShot::releaseImages(image->img);
        delete image;
    }
}

void PSDeckReturnShot::recordAscent(std::vector<shotBackground *> &plane, std::vector<shotBackground *> &elevator) {
    FrameBuffer composed(320, 200);
    size_t plane_layer = 0;
    size_t elevator_layer = 0;
    while (PSShot::drawAndAdvance(this->layers, this->current_layer, this->screen)) {
        composed.blit(this->screen->framebuffer, 0, 0, 320, 200);
        if (plane_layer < plane.size() && elevator_layer < elevator.size()) {
            PSShot::drawAndAdvance(elevator, elevator_layer, &composed);
            PSShot::drawAndAdvance(plane, plane_layer, &composed);
        }
        this->recorded.push_back(std::vector<uint8_t>(composed.framebuffer, composed.framebuffer + 320 * 200));
    }
    printf("PSShot: retour au hangar, %zu images enregistrees\n", this->recorded.size());
}

bool PSDeckReturnShot::drawNextImage(void) {
    if (this->recorded.empty()) {
        return false;
    }
    this->screen->blit(this->recorded.back().data(), 0, 0, 320, 200);
    this->recorded.pop_back();
    return true;
}

PSDeckLaunchShot::~PSDeckLaunchShot() {
    PSDeckLaunchShot::release(this->deck_objects);
    PSDeckLaunchShot::release(this->plane_images);
    PSDeckLaunchShot::release(this->elevator_images);
    delete this->deck;
}

void PSDeckLaunchShot::release(std::vector<shotBackground *> &images) {
    for (auto image : images) {
        SCShot::releaseImages(image->img);
        delete image;
    }
    images.clear();
}

void PSDeckLaunchShot::setAircraft(PSAircraft aircraft) {
    static const std::vector<std::string> PLANE_FILES = {
        "F4F",
        "F4F",
        "HELLCAT",
        "HELLCAT",
        "CORSAIR",
        "TBD",
        "SBD5",
        "TBF",
        "SB2C"
    };
    const std::string folder = "..\\..\\DATA\\MIDGAMES\\";
    const std::string &plane = PLANE_FILES[(size_t)aircraft];
    this->deck = new FrameBuffer(320, 200);
    this->deck->fillWithColor(0);
    this->loadPalette(folder + "SKYWISE.PAK", 0);
    this->loadImages(folder + "BACKGRND.PAK", 0);
    PSShot::readImages(folder + plane + ".PAK", 0, this->plane_images);
    PSShot::readImages(folder + "ELEVATOR.PAK", 0, this->elevator_images);
    this->loadDeckObjects(aircraft);
    this->setTicksPerImage(7);
    this->addVoice(SPEECH_BANK, 0);
    printf("PSShot: depart du pont, avion %s, %zu objets sur le pont\n", plane.c_str(), this->deck_objects.size());
}

shotBackground *PSDeckLaunchShot::readObject(PakArchive &archive, size_t entry) {
    shotBackground *object = new shotBackground();
    object->img = new RSImageSet();
    object->img->InitFromPakEntry(archive.GetEntry(entry));
    for (auto shape : object->img->shapes) {
        Point2D position = {
            -shape->GetLeft(),
            -shape->GetTop()
        };
        shape->SetPosition(&position);
    }
    return object;
}

void PSDeckLaunchShot::loadDeckObjects(PSAircraft aircraft) {
    static const std::vector<DeckObject> OBJECTS = {
        {
            19,
            2121,
            0,
            true,
            {
                PSAircraft::SBD
            }
        },
        {
            40,
            2125,
            0,
            true,
            {
                PSAircraft::HELLDIVER
            }
        },
        {
            39,
            2123,
            0,
            true,
            {
                PSAircraft::HELLCAT,
                PSAircraft::HELLCAT2
            }
        },
        {
            20,
            2120,
            0,
            true,
            {
                PSAircraft::F4F3,
                PSAircraft::F4F4
            }
        },
        {
            41,
            2126,
            0,
            true,
            {
                PSAircraft::TBD
            }
        },
        {
            18,
            2122,
            0,
            true,
            {
                PSAircraft::TBD
            }
        },
        {
            42,
            2124,
            0,
            true,
            {
                PSAircraft::CORSAIR
            }
        },
        {
            24,
            111,
            PSLaunchPlan::FLAG_LOAD_TORPEDO,
            false,
            {}
        },
        {
            25,
            112,
            PSLaunchPlan::FLAG_LOAD_BOMB_100LB,
            false,
            {}
        },
        {
            26,
            116,
            PSLaunchPlan::FLAG_LOAD_ROCKETS,
            false,
            {}
        },
        {
            29,
            115,
            PSLaunchPlan::FLAG_LOAD_NAPALM,
            false,
            {}
        },
        {
            28,
            114,
            PSLaunchPlan::FLAG_LOAD_BOMB_500LB,
            false,
            {}
        },
        {
            27,
            113,
            PSLaunchPlan::FLAG_LOAD_BOMB_1000LB,
            false,
            {}
        }
    };
    PSState &state = PSState::getInstance();
    TreEntry *file = Assets.GetEntryByName(Assets.optshps_filename);
    PakArchive archive;
    archive.InitFromRAM("", file->data, file->size);
    for (const DeckObject &object : OBJECTS) {
        bool shown = state.getFlag(object.shown_by) != 0;
        if (object.parked_plane && state.getFlag(FLAG_PLANES_ON_DECK) == 0) {
            shown = false;
        }
        if (object.hidden_by != 0 && state.getFlag(object.hidden_by) != 0) {
            shown = false;
        }
        if (std::find(object.hidden_for.begin(), object.hidden_for.end(), aircraft) != object.hidden_for.end()) {
            shown = false;
        }
        if (shown) {
            this->deck_objects.push_back(PSDeckLaunchShot::readObject(archive, object.entry));
        }
    }
    this->mechanic = PSDeckLaunchShot::readObject(archive, MECHANIC_ENTRY);
    this->deck_objects.push_back(this->mechanic);
    archive.release();
}

void PSDeckLaunchShot::drawMechanic(void) {
    this->screen->drawShape(this->mechanic->img->GetShape(this->mechanic_image + 1));
    if (std::rand() % 100 > 85) {
        this->mechanic_image = std::rand() % 10 + 1;
    }
}

bool PSDeckLaunchShot::imagesFinished(void) {
    return this->current_layer >= this->layers.size() || this->plane_layer >= this->plane_images.size() || this->elevator_layer >= this->elevator_images.size();
}

bool PSDeckLaunchShot::drawNextImage(void) {
    if (this->imagesFinished()) {
        if (!this->last_voice_added) {
            this->last_voice_added = true;
            this->addVoice(SPEECH_BANK, 1);
            printf("PSShot: depart du pont, %d images montrees\n", this->deck_images);
            return true;
        }
        return this->next_voice < this->voices.size() || Mixer.isSoundPlaying(VOICE_CHANNEL);
    }
    this->deck_images++;
    PSShot::drawAndAdvance(this->layers, this->current_layer, this->deck);
    this->screen->blit(this->deck->framebuffer, 0, 0, 320, 200);
    for (auto object : this->deck_objects) {
        this->screen->drawShape(object->img->GetShape(1));
    }
    this->drawMechanic();
    if (this->deck_images >= PLANE_IN_FRONT_IMAGE) {
        PSShot::drawAndAdvance(this->plane_images, this->plane_layer, this->screen);
        PSShot::drawAndAdvance(this->elevator_images, this->elevator_layer, this->screen);
    } else {
        PSShot::drawAndAdvance(this->elevator_images, this->elevator_layer, this->screen);
        PSShot::drawAndAdvance(this->plane_images, this->plane_layer, this->screen);
    }
    return true;
}
