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

private:
    void loadTexts();
};
