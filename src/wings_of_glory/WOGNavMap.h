//
//  WOGNavMap.h
//  libRealSpace
//
//  Carte de navigation de Wings of Glory (EGLORY.EXE, 5604Ch à 57FB8h) : passage du monde à la carte, couleurs des zones et des
//  objets, panneau de droite en trois blocs placés par le chunk TEXT de NAVMAP.IFF.

#pragma once
#include "../strike_commander/precomp.h"

class WOGNavMap : public SCNavMap {
public:
    void runFrame(void) override;

protected:
    bool world_palette_loaded{false};
    void loadWorldPalette();
    Point2D wogToMap(float x, float z);
    float scaleX();
    float scaleY();
    bool inPlayerFlight(SCMissionActors *actor);
    std::string pilotName(SCMissionActors *actor);
    int panelLine(int x, int y, std::string text);
    void drawAreas();
    void drawActors();
    void drawAreaLabels();
    void drawPanel();
    void printLabel(int left, int top, std::string text, uint8_t label_color) override;
};
