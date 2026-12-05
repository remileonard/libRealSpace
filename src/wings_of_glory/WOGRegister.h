//
//  WOGRegister.h
//  libRealSpace
//
//  Formulaire d'engagement du Royal Flying Corps, ouvert par New Game : sub_685E0 de WINGS_OF.EXE (fonction pas
//  encore nommée, nom proposé NewGame_EnlistmentForm_685E0 ; strike_commander_re/analysis/wings/IMPL_WOG_DEROULEMENT.md).
//  Deux champs remplis l'un après l'autre (nom, prénom), puis le grade « 2nd Lt. ».
//
#pragma once
#include "../strike_commander/precomp.h"

class WOGRegister : public SCRegister {
public:
    WOGRegister();
    ~WOGRegister();
    void init() override;
    void runFrame() override;

private:
    // Champs du formulaire, dans l'ordre de saisie.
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
