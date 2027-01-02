//
//  WOGObjectViewer.h
//  libRealSpace
//
//  Visionneuse d'objets de Wings of Glory (ObjView du jeu) : décor, bandeau de commandes et objet qui tourne.
//

#pragma once
#include "../strike_commander/precomp.h"
#include "WOGEntity.h"
#include "WOGObjViewer.h"
#include <functional>
#include <vector>

// Bouton de la visionneuse : une action par bouton de la souris, répétée tant qu'il est maintenu si repeat est vrai.
class WOGObjectViewerButton : public SCButton {
public:
    std::function<void()> on_right_click;
    bool repeat{ false };
};

class WOGObjectViewer : public SCObjectViewer, public Creatable<WOGObjectViewer> {
public:
    using Creatable<WOGObjectViewer>::create;
    using Creatable<WOGObjectViewer>::registerType;

    WOGObjectViewer();
    ~WOGObjectViewer() override;
    void init(void) override;
    void runFrame(void) override;

protected:
    // Entrées de GAMEFLOW\OBJVIEW.PAK
    enum ViewerImage {
        IMAGE_BACKGROUND = 0,
        IMAGE_FONT = 1,
        IMAGE_TITLE = 2,
        IMAGE_EXIT = 3,
        IMAGE_PITCH_UP = 4,
        IMAGE_PITCH_DOWN = 5,
        IMAGE_TURN_LEFT = 6,
        IMAGE_TURN_RIGHT = 7,
        IMAGE_DISTANCE_MORE = 8,
        IMAGE_DISTANCE_LESS = 9,
        IMAGE_KNOB = 10,
        IMAGE_BOARD = 11,
        IMAGE_COUNT = 12
    };

    static constexpr float TURN_SPEED = 60.0f;
    static constexpr float TURN_STEP = 10.0f;
    static constexpr float METERS_PER_STEP = 2.0f;
    static constexpr int MAX_DISTANCE_STEP = 100;
    static constexpr float NEAR_RADIUS_RATE = 1.5f;
    static constexpr float FAR_RADIUS_RATE = 24.0f;
    static constexpr uint32_t REPEAT_MS = 83;
    static constexpr float MAX_FRAME_SECONDS = 0.25f;
    static constexpr int KNOB_FLASH_FRAMES = 3;

    WOGObjViewer catalog;
    size_t current{ 0 };
    WOGEntity *entity{ nullptr };
    float heading{ 0.0f };
    float pitch{ 0.0f };
    float heading_speed{ 0.0f };
    float pitch_speed{ 0.0f };
    int distance_step{ 0 };

    std::vector<RSImageSet *> images;
    RSFont title_font;
    std::vector<WOGObjectViewerButton *> viewer_buttons;
    WOGObjectViewerButton *held_button{ nullptr };
    MouseButton::BUTTON_ID held_mouse{ MouseButton::LEFT };
    uint32_t next_repeat{ 0 };
    uint32_t last_frame{ 0 };
    uint32_t flash_start{ 0 };
    size_t flash_image{ 0 };

    void loadImages(void);
    void loadWorld(void);
    void placeImage(RLEShape *shape, int x, int y);
    void drawImage(ViewerImage image, size_t index, int x, int y);
    WOGObjectViewerButton *addButton(ViewerImage image, size_t down_index, Point2D position, Point2D size, std::function<void()> left, std::function<void()> right, bool repeat);
    void createButtons(void);
    void selectObject(size_t index);
    void releaseObject(void);

    void checkViewerButtons(void);
    WOGObjectViewerButton *buttonUnderMouse(void);
    void pressButton(MouseButton::BUTTON_ID mouse_button);
    void runHeldAction(void);

    void nextObject(void);
    void previousObject(void);
    void stepTurnLeft(void);
    void stepTurnRight(void);
    void stepPitchUp(void);
    void stepPitchDown(void);
    void spinLeft(void);
    void spinRight(void);
    void spinPitchUp(void);
    void spinPitchDown(void);
    void distanceMore(void);
    void distanceLess(void);
    void changeDistance(int step);
    void leave(void);

    void updateRotation(void);
    void drawObject(void);
    void drawBoard(void);
    size_t knobImage(void);
};
