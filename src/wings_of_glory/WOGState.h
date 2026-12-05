//
//  WOGState.h
//  libRealSpace
//
//  État de la partie de Wings of Glory que lit et écrit le déroulement (strike_commander_re/analysis/wings/README.md
//  § 4, IMPL_WOG_DEROULEMENT.md).
//
#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>

class WOGState {
public:
    // enregistrements de la partie [partie+666+26×n] (sub_66770 : nom de 20 octets, mot +20, mot +24) ; rôle non établi
    static const int SLOT_COUNT = 8;
    struct Slot {
        std::string name;
        int16_t value{ 0 };
        int16_t flag{ 0 };
    };

    static WOGState &getInstance() {
        static WOGState instance;
        return instance;
    }

    // GameVar_Get_A40C, GameVar_Set_A49C : n < 256 = mot, n ≥ 256 = bit (une valeur non nulle pose le bit)
    int16_t getVariable(uint16_t number);
    void setVariable(uint16_t number, int16_t value);
    // sub_66770 (New Game) : ce qui sert au déroulement
    void Reset();

    // [partie+282] : registre des commandes 50 à 55
    int16_t work_register{ 0 };
    // [partie+874] : lu par IF_MISSION_ACCEPTED / IF_MISSION_REFUSED ; mis à 0 par sub_66770, son adresse est donnée à la
    // conversation (sub_14085) ; ce qui y écrit ensuite n'est pas établi
    uint8_t mission_accepted{ 0 };
    // [partie+658] : lu par IF_AT_MOST_658 ; sub_66770 y met 255 (boucle [292h+2i] = 0FFh, i < 4)
    uint8_t byte_658{ 255 };
    // [partie+982] : lu par IF_BYTE_982 ; non écrit par sub_66770
    uint8_t byte_982{ 0 };
    // [partie+965] : texte du grade (SET_RANK)
    std::string rank;
    Slot slots[SLOT_COUNT];
    // vol lancé par le déroulement (dans le jeu, par OP2MISN.IFF) : l'avion du joueur vient des bits 760 à 766
    bool flight_from_gameflow{ false };

private:
    WOGState() = default;
    std::unordered_map<uint16_t, int16_t> variables;
};
