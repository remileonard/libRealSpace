//
//  WOGAnimationPlayer.h
//  libRealSpace
//

#pragma once
#include "../strike_commander/precomp.h"

class WOGAnimationPlayer : public SCAnimationPlayer, public Creatable<WOGAnimationPlayer> {
public:
    using Creatable<WOGAnimationPlayer>::create;
    using Creatable<WOGAnimationPlayer>::registerType;

    WOGAnimationPlayer();
    ~WOGAnimationPlayer();
    void init() override;
    bool loadFile(const std::string &filename);
    // récit de l'introduction : ses voix et ses textes, selon les options Speech et Text
    void setNarration(bool speech, bool text);

private:
    void loadTexts();
};
