//
//  WOGSound.h
//  libRealSpace
//
//  Effets numériques du vol de Wings of Glory : SOUND\DIGITAL.PAK, 25 sons bruts (en-tête de 32 octets, échantillons signés
//  sur 8 bits à 11025 Hz), emballés en VOC pour le mixeur. strike_commander_re/analysis/wings/WOG_SON.md.
//

#pragma once
#include "../realspace/RSSound.h"

class WOGSound : public RSSound {
public:
    // les effets de DIGITAL.PAK (numéro d'effet = numéro de l'entrée)
    enum DigitalEffect {
        GUN_SYNCHRONIZED = 2,
        GUN_LEWIS = 3,
        EXPLOSION_SMALL = 6,
        EXPLOSION_MEDIUM = 7,
        EXPLOSION_LARGE = 8,
        ENGINE_RUNNING = 9,
        WINGS_TEAR = 11,
        STRUCTURE_LOAD = 12,
        TOUCH_DOWN = 13,
        COLLISION = 14,
        CRASH = 15,
        ENGINE_START = 17,
        ENGINE_STOP = 18,
        ENGINE_WINDMILL = 19,
        OBJECT_HIT = 22,
        PLANE_HIT = 24
    };
    ~WOGSound() override;
    void init() override;
    // le son n de DIGITAL.PAK, emballé en VOC ; nullptr s'il n'existe pas
    MemSound *digital(size_t n);
    // la partie du son n à répéter (début et longueur aux octets 8 et 12 de l'en-tête), pour un son tenu
    MemSound *digitalLoop(size_t n);
    // Fonction 40640h de GLORY.EXE : effet de la destruction d'un objet selon la taille de son explosion (valeur y du
    // chunk EXPL) : 200 ou plus = 8, 45 à 199 = 7, moins = 6
    static DigitalEffect explosionEffect(int16_t size);
    MemSound *makeVoc(const uint8_t *entry, size_t size, size_t index) override;

protected:
    void initEffects() override;

private:
    bool wog_initialized{false};
    std::vector<uint8_t *> vocs;
    std::unordered_map<size_t, MemSound *> loops;
    void addLoop(const uint8_t *entry, size_t size, size_t index);
};
