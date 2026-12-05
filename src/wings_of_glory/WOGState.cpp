//
//  WOGState.cpp
//  libRealSpace
//
//  État de la partie de Wings of Glory (IMPL_WOG_DEROULEMENT.md).
//
#include "WOGState.h"

int16_t WOGState::getVariable(uint16_t number) {
    auto found = this->variables.find(number);
    if (found == this->variables.end()) {
        return 0;
    }
    return found->second;
}

void WOGState::setVariable(uint16_t number, int16_t value) {
    if (number < 256) {
        this->variables[number] = value;
    } else {
        this->variables[number] = value != 0 ? 1 : 0;
    }
}

// sub_66770 (ovr186), appelée par New Game : [partie+874] = 0 ; 8 enregistrements de 26 octets à [partie+666] (nom
// copié d'une table, mot +20 d'une autre, mot +24 = 0), puis le mot +24 du premier = 1 ; [partie+658] = 255.
// Les noms et les mots +20 des tables (dseg 827h, unk_5A778) ne sont pas recopiés ici. Les variables (tables
// word_5FD3C et word_5FD40) ne sont pas touchées par sub_66770 ; ce qui les remet à zéro dans le jeu n'est pas établi
// (le script de la mission 0 efface celles qu'il emploie, CLEAR_FLAG). Elles sont vidées ici.
void WOGState::Reset() {
    this->variables.clear();
    this->work_register = 0;
    this->mission_accepted = 0;
    this->byte_658 = 255;
    this->byte_982 = 0;
    this->rank.clear();
    for (int i = 0; i < SLOT_COUNT; i++) {
        this->slots[i] = Slot();
    }
    this->slots[0].flag = 1;
    this->flight_from_gameflow = false;
}
