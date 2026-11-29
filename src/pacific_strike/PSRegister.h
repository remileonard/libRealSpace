//
//  PSRegister.h
//  libRealSpace
//
//  Saisie du nom du pilote de Pacific Strike sur la plaque d'identité : NewGame_EnterPilotName_CCC2F de PACIFIC.EXE
//  (strike_commander_re/analysis/pacific/PACIFIC_MENU.md § 6). Trois champs remplis l'un après l'autre (nom,
//  prénom, indicatif), puis le grade LIEUTENANT_JG écrit dans le quatrième.
//

#pragma once
#include "../strike_commander/precomp.h"

class PSRegister : public SCRegister {
public:
    PSRegister();
    ~PSRegister();
    void init() override;
    void runFrame() override;

private:
    // Champs de la plaque, dans l'ordre de saisie.
    enum Field {
        FIELD_LAST_NAME = 0,
        FIELD_FIRST_NAME = 1,
        FIELD_CALLSIGN = 2,
        FIELD_RANK = 3,
        FIELD_COUNT = 4
    };

    RLEShape tag;
    RSFont *tag_font{ nullptr };
    // Texte de chaque champ : les champs validés et le champ en cours de saisie.
    std::string fields[FIELD_COUNT];
    int current{ FIELD_LAST_NAME };
    bool finished{ false };

    void onTextInput(const char *text);
    void onSpecialKey(SDL_Keycode key);
    void addLetter(char letter);
    void removeLetter(void);
    void nextField(bool enter);
    void finish(void);
    int textWidth(const std::string &text);
};
