#pragma once
#include "../strike_commander/SCCockpitSides.h"

// Prolongement des cockpits de Wings of Glory, une vue par objet.
class WOGCockpitSides : public SCCockpitSides {
protected:
    bool extendView(const std::string &cockpit_name, CockpitFace face) override;

private:
    bool extendPup(CockpitFace face);
    bool extendCamel(CockpitFace face);
    bool extendSe5a(CockpitFace face);
    bool extendSpad(CockpitFace face);
    bool extendDr1(CockpitFace face);
    void extendPupFrontLeft();
    void extendPupFrontRight();
    void extendPupWing();
    void extendPupCoaming();
    void extendCamelFrontLeft();
    void extendCamelFrontRight();
    void extendCamelWing();
    void extendSe5aFrontLeft();
    void extendSe5aFrontRight();
    void extendSe5aWing();
    void extendSe5aCoaming();
    void extendSpadFrontLeft();
    void extendSpadFrontRight();
    void extendSpadWing();
    void extendSpadCoaming();
    void extendSpadRear();
    void extendDr1Front();
    void extendDr1Wing();
    void extendDr1Coaming();
    void extendDr1Rear();
};
