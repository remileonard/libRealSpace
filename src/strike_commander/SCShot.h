#pragma once
//
//  SCShot.h
//  libRealSpace
//
//  Created by Rémi LEONARD on 23/08/2024.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//
#ifndef __libRealSpace__SCShot__
#define __libRealSpace__SCShot__

#include "precomp.h"


struct shotBackground {
    RSImageSet* img {nullptr};
    uint8_t frameCounter {0};
};

class SCShot : public IActivity, public Creatable<SCShot> {

public:

    SCShot();
    ~SCShot();

    void init();
    void SetShotId(uint8_t shotid);
    virtual void runFrame(void);


protected:
    RSOption optionParser;
    PakArchive optShps;
    PakArchive optPals;
    std::vector<shotBackground *>layers;
    uint8_t* rawPalette;
    std::vector<uint8_t*> palettes;
    uint8_t* forPalette;
    
    RSImageSet* getShape(uint8_t shpid);
    static void releaseImages(RSImageSet *images);
    virtual void checkKeyboard(void);
    int fps;
};

class EndMissionScene : public SCShot, public Creatable<EndMissionScene> {
protected:
    static constexpr int KILL_MARK_SIZE = 16;
    static constexpr int KILL_MARKS_PER_ROW = 8;
    RSImageSet* scoringSprites{nullptr};
    VGAPalette *p2{nullptr};
    int part{0};
    // first_sprite : marque d'une victoire ; les deux suivantes valent 5 et 10 victoires
    void drawKills(int kills, Point2D position, int first_sprite);
public:
    using Creatable<EndMissionScene>::create;
    using Creatable<EndMissionScene>::registerType;
    EndMissionScene() : SCShot() {};
    ~EndMissionScene() override;
    void init() override;
    void runFrame(void) override;
    void checkKeyboard(void) override;
};
class MapShot : public SCShot, public Creatable<MapShot> {
    std::vector<uint8_t*> mapics;
    FrameBuffer *frameBuffer{nullptr};
    FrameBuffer *frameBufferA{nullptr};
    Point2D original_pos{0, 0};
    float move_accumulator{0.0f};
    float cam_x{0.0f};
    float cam_y{0.0f};
    int nb_etapes{0};
    int x{0};
    int y{0};
    int x_max{820};
    int y_max{600};
    int fp_counter{0};
    std::vector<MAP_POINT *> *points{nullptr};
    RSFont *font{nullptr};
    int color{86};
    int point_counter;
    int next_point_counter;
    float point_x_move;
    float point_y_move;
    float current_x;
    float current_y;
    float speed{1.0f};
    int segmentSteps(float dx, float dy);
public:
    using Creatable<MapShot>::create;
    using Creatable<MapShot>::registerType;
    MapShot() : SCShot() {};
    ~MapShot() override;
    void init() override;
    void SetSpeed(float speed);
    void SetPoints(std::vector<MAP_POINT *> *points);
    void runFrame(void) override;
};
#endif
