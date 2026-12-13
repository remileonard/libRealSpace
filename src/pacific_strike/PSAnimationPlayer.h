#pragma once
//
//  PSAnimationPlayer.h
//  libRealSpace
//
//  Cinématiques de Pacific Strike (introduction, fins) dans le format de SCAnimationArchive : SCAnimationPlayer avec
//  les polices et les textes de Pacific Strike (strike_commander_re/analysis/pacific/PACIFIC_CINEMATIQUES.md § 13).
//

#include "../strike_commander/precomp.h"

// Rôle distinct de SCAnimationPlayer : loadFile est propre à Pacific Strike.
class PSAnimationPlayer : public SCAnimationPlayer, public Creatable<PSAnimationPlayer> {
public:
    using Creatable<PSAnimationPlayer>::create;
    using Creatable<PSAnimationPlayer>::registerType;

    PSAnimationPlayer();
    ~PSAnimationPlayer();
    // Polices et textes de Pacific Strike ; ne charge ni les PAK des cinématiques de Strike Commander ni MID_1.IFF.
    void init() override;
    // Charge un fichier de cinématique (./assets/PS_INTRO_1.IFF…) ; rend false s'il n'est pas lu.
    bool loadFile(const std::string &filename);

private:
    void loadSubtitles(const std::string &key, const std::string &filename);
};
