#pragma once
//
//  PSFileRequester.h
//  libRealSpace
//
//  Fenêtre « Load Game » / « Save Game » de Pacific Strike (SaveLoad_ChooseFile_DEEAD), sur l'écran en cours passé en gris.
//

#include "PSShot.h"
#include <functional>
#include <string>
#include <vector>

class PSFileRequester : public PSShot, public Creatable<PSFileRequester> {
public:
    using Creatable<PSFileRequester>::create;
    using Creatable<PSFileRequester>::registerType;

    ~PSFileRequester() override;
    void init() override;
    void open(bool save, std::function<void(std::string)> on_choice);
    void runFrame(void) override;

protected:
    static const int VISIBLE_FILES = 5;
    static const size_t NAME_MAX_LENGTH = 8;

    bool save_mode{ false };
    std::function<void(std::string)> callback;
    std::vector<std::string> files;
    int first_file{ 0 };
    std::string current_file;
    bool typing{ false };

    std::vector<SCButton *> window_buttons;
    std::vector<SCButton *> confirm_buttons;
    std::vector<SCButton *> not_found_buttons;
    SCButton *up_button{ nullptr };
    SCButton *down_button{ nullptr };
    RSImageSet *panel{ nullptr };
    RSImageSet *board{ nullptr };
    RSFont *font{ nullptr };

    void grayBackground(void);
    void createButtons(void);
    void updateButtons(void);
    void checkKeyboard(void) override;
    void readTypedName(void);
    void fileUp(void);
    void fileDown(void);
    void selectFile(int row);
    void validate(void);
    void dialogNo(void);
    void dialogYes(void);
    void cancel(void);
    void drawWindow(void);
    void drawDialog(void);
};
