//
//  WOGRegister.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

// Formulaire d'engagement de Wings of Glory, avec les éditeurs de texte du clavier comme SCRegister : un éditeur par champ,
// activé par un clic sur le champ ou par Tab ; Entrée termine quand les deux champs sont remplis.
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
    Keyboard *keyboard{ nullptr };
    std::shared_ptr<Keyboard::TextEditor> editors[FIELD_COUNT];
    SCZone *field_zones[FIELD_COUNT]{};
    std::string fields[FIELD_COUNT];
    int current{ FIELD_LAST_NAME };
    int tab_suppress_frames{ 0 };
    bool finished{ false };

    void onFieldClick(std::vector<EFCT *> *script, uint8_t id);
    void activateEditor(int index);
    void commitActiveEditor(void);
    void checkFieldKeyboard(void);
    void checkFieldZones(void);
    std::string filterText(const std::string &text);
    void finish(void);
    int textWidth(const std::string &text);
};
