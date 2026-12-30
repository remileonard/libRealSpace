#pragma once

#include "../strike_commander/precomp.h"
#include "PSLaunchPlan.h"

class PSShot : public SCShot, public Creatable<PSShot> {
public:
    using Creatable<PSShot>::create;
    using Creatable<PSShot>::registerType;

    PSShot();
    ~PSShot() override;
    void init() override;
    void loadPalette(const std::string &filename, size_t entry);
    void loadImages(const std::string &filename, int y);
    void addVoice(size_t bank, size_t rank);
    void setTicksPerImage(uint32_t ticks);
    void runFrame(void) override;

protected:
    static const int VOICE_CHANNEL = 6;

    FrameBuffer *screen{ nullptr };
    size_t current_layer{ 0 };
    uint32_t ticks_per_image{ 5 };
    uint32_t last_tick{ 0 };
    int images_shown{ 0 };
    PakArchive speech;
    std::vector<PakArchive *> speech_banks;
    std::vector<PakEntry *> voices;
    size_t next_voice{ 0 };

    void checkKeyboard(void) override;
    virtual bool drawNextImage(void);
    void updateVoices(void);
    static void readImages(const std::string &filename, int y, std::vector<shotBackground *> &images);
    static bool drawAndAdvance(std::vector<shotBackground *> &images, size_t &layer, FrameBuffer *target);
};

class PSDeckReturnShot : public PSShot, public Creatable<PSDeckReturnShot> {
public:
    using Creatable<PSDeckReturnShot>::create;
    using Creatable<PSDeckReturnShot>::registerType;

    void setPlane(const std::string &plane);

protected:
    std::vector<std::vector<uint8_t>> recorded;

    bool drawNextImage(void) override;
    void recordAscent(std::vector<shotBackground *> &plane, std::vector<shotBackground *> &elevator);
};

class PSDeckLaunchShot : public PSShot, public Creatable<PSDeckLaunchShot> {
public:
    using Creatable<PSDeckLaunchShot>::create;
    using Creatable<PSDeckLaunchShot>::registerType;

    ~PSDeckLaunchShot() override;
    void setAircraft(PSAircraft aircraft);

protected:
    struct DeckObject {
        size_t entry;
        uint16_t shown_by;
        uint16_t hidden_by;
        bool parked_plane;
        std::vector<PSAircraft> hidden_for;
    };
    static const uint16_t FLAG_PLANES_ON_DECK = 2127;
    static const size_t MECHANIC_ENTRY = 6;
    static const size_t SPEECH_BANK = 4;
    static const int PLANE_IN_FRONT_IMAGE = 14;

    FrameBuffer *deck{ nullptr };
    std::vector<shotBackground *> deck_objects;
    std::vector<shotBackground *> plane_images;
    std::vector<shotBackground *> elevator_images;
    shotBackground *mechanic{ nullptr };
    int mechanic_image{ 5 };
    size_t plane_layer{ 0 };
    size_t elevator_layer{ 0 };
    int deck_images{ 0 };
    bool last_voice_added{ false };

    bool drawNextImage(void) override;
    void loadDeckObjects(PSAircraft aircraft);
    void drawMechanic(void);
    bool imagesFinished(void);
    static shotBackground *readObject(PakArchive &archive, size_t entry);
    static void release(std::vector<shotBackground *> &images);
};
