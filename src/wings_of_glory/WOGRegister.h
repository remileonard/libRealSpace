//
//  WOGRegister.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGRegister : public SCRegister {
public:
    WOGRegister();
    ~WOGRegister();
    void init() override;
    void runFrame() override;

private:
    enum Field {
        FIELD_LAST_NAME = 0,
        FIELD_FIRST_NAME = 1,
        FIELD_COUNT = 2
    };

    RLEShape form;
    RSFont *form_font{ nullptr };
    std::string fields[FIELD_COUNT];
    int current{ FIELD_LAST_NAME };
    bool finished{ false };

    void onTextInput(const char *text);
    void onSpecialKey(SDL_Keycode key);
    void addLetter(char letter);
    void removeLetter(void);
    void nextField(void);
    void finish(void);
    int textWidth(const std::string &text);
};
