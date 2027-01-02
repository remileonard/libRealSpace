//
//  WOGFileRequester.h
//  libRealSpace
//
//  Fenêtre de sauvegarde et de chargement de Wings of Glory (SaveWindow du jeu), sur l'écran en cours.
//

#pragma once
#include "../strike_commander/precomp.h"
#include <functional>
#include <string>
#include <vector>

class WOGFileRequester : public SCShot, public Creatable<WOGFileRequester> {
public:
    using Creatable<WOGFileRequester>::create;
    using Creatable<WOGFileRequester>::registerType;

    enum class Mode {
        SAVE,
        LOAD,
        LOAD_FROM_MENU
    };

    ~WOGFileRequester() override;
    void init() override;
    void open(Mode mode, std::function<void(std::string)> on_choice);
    void runFrame(void) override;

protected:
    static constexpr int VISIBLE_FILES = 5;
    static constexpr size_t NAME_MAX_LENGTH = 8;
    static constexpr int NO_FILE = -1;

    // Images de la fenêtre, à partir de la première image du mode
    enum WindowImage {
        IMAGE_WINDOW = 0,
        IMAGE_OK = 1,
        IMAGE_CANCEL = 3,
        IMAGE_KNOB = 5,
        IMAGE_UP = 6,
        IMAGE_DOWN = 8,
        IMAGE_QUESTION = 10,
        IMAGE_YES = 11,
        IMAGE_NO = 13
    };

    FrameBuffer *screen{ nullptr };
    Mode mode{ Mode::LOAD };
    std::function<void(std::string)> callback;
    std::vector<std::string> files;
    int first_file{ 0 };
    int last_first_file{ 0 };
    int selected_file{ NO_FILE };
    std::string current_file;
    bool typing{ false };
    bool dragging{ false };

    std::vector<SCButton *> window_buttons;
    std::vector<SCButton *> question_buttons;
    RSImageSet *images{ nullptr };
    size_t first_image{ 0 };
    RSFont *font{ nullptr };
    uint8_t black_color{ 0 };
    uint8_t white_color{ 0 };

    void loadImages(void);
    void createButtons(void);
    SCButton *addImageButton(std::vector<SCButton *> &group, std::function<void()> action, WindowImage image, Point2D position, Point2D size);
    void checkKeyboard(void) override;
    void readTypedName(void);
    void checkSlider(void);
    int knobY(void);
    void scrollTo(int first);
    void fileUp(void);
    void fileDown(void);
    void moveSelection(int step);
    void selectFile(int row);
    void validate(void);
    void accept(void);
    void questionNo(void);
    void close(void);
    void drawImage(WindowImage image, int x, int y);
    void drawWindow(void);
    void drawList(void);
};
