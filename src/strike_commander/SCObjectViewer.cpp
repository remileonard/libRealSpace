//
//  NSObjectViewer.cpp
//  libRealSpace
//
//  Created by fabien sanglard on 1/3/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "precomp.h"

SCObjectViewer::SCObjectViewer() {
    this->rotateUpDownAngle = 0;
    this->zoomFactor = 1;
    this->rotateLeftRightAngle = 0;
    this->music_playing = false;
    if (Game == nullptr) {
        Game = &GameEngine::instance();
    }
}

SCObjectViewer::~SCObjectViewer() {}

void SCObjectViewer::OnExit(void) { Game->stopTopActivity(); }

void SCObjectViewer::OnNext(void) {
    // startTime = SDL_GetTicks();
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->NextObject();
}

void SCObjectViewer::OnZoomOut(void) {
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->zoomFactor += 0.1f;
    if (that->zoomFactor > 2.5f)
        that->zoomFactor = 2.5f;
}

void SCObjectViewer::OnZoomIn(void) {
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->zoomFactor -= 0.1f;
    if (that->zoomFactor < 0.4f)
        that->zoomFactor = 0.4f;
}

void SCObjectViewer::OnRotateLeft(void) {
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->rotateLeftRightAngle -= 10.0f;
}

void SCObjectViewer::OnRotateRight(void) {
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->rotateLeftRightAngle += 10.0f;
}

void SCObjectViewer::OnRotateUp(void) {
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->rotateUpDownAngle += 10.0f;
}

void SCObjectViewer::OnRotateDown(void) {
    SCObjectViewer *that = (SCObjectViewer *)Game->getCurrentActivity();
    that->rotateUpDownAngle -= 10.0f;
}

void SCObjectViewer::NextObject(void) { currentObject = (currentObject + 1) % objs.showCases.size(); }


void SCObjectViewer::focus(void) {
    this->focused = true;
    if (!this->music_playing) {
        Mixer.switchBank(this->music_bank);
        Mixer.playMusic(this->music_track);
        this->music_playing = true;
    }
}
void SCObjectViewer::unFocus(void) {
    this->focused = false;
    if (this->music_playing) {
        Mixer.stopMusic();
        this->music_playing = false;
    }
}

void SCObjectViewer::ParseAssets(PakArchive *archive) {

    PakEntry *entry0 = archive->GetEntry(0);
    PakArchive file0;
    file0.InitFromRAM("OBJVIEW.PAK: file 0", entry0->data, entry0->size);
    title.init(file0.GetEntry(0)->data, file0.GetEntry(0)->size);

    PakEntry *objButtonEntry = archive->GetEntry(4);
    PakArchive objButtons;
    objButtons.InitFromRAM("OBJVIEW.PAK: file 4", objButtonEntry->data, objButtonEntry->size);
    objButtons.List(stdout);

    SCButton *button;
    Point2D boardPosition = {4, 155};

    // EXIT BUTTON
    PakEntry *button_pck = nullptr;
    button_pck = objButtons.GetEntry(14);
    if (button_pck != nullptr) {
        button = new SCButton();
        Point2D exitDimension = {30, 15};
        Point2D exitPosition = {boardPosition.x + 268, boardPosition.y + 15};
        button->initBehavior(std::bind(&SCObjectViewer::OnExit, this), exitPosition, exitDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(button_pck->data, button_pck->size,
                                                            &exitPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(button_pck->data,
                                                                button_pck->size, &exitPosition);
        buttons.push_back(button);
    }
    Point2D arrowDimension = {15, 15};

    // ROT RIGHT OBJ BUTTON
    button_pck = objButtons.GetEntry(12);
    if (button_pck != nullptr) {
        button = new SCButton();
        Point2D rotRightButtonPosition = {boardPosition.x + 232, boardPosition.y + 12};
        button->initBehavior(std::bind(&SCObjectViewer::OnRotateRight, this), rotRightButtonPosition, arrowDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(12)->data, objButtons.GetEntry(12)->size,
                                                            &rotRightButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(13)->data,
                                                                objButtons.GetEntry(13)->size, &rotRightButtonPosition);
        buttons.push_back(button);
    }

    button_pck = objButtons.GetEntry(10);
    if (button_pck != nullptr) {
    
        // ROT LEFT OBJ BUTTON
        button = new SCButton();
        Point2D rotLeftButtonPosition = {boardPosition.x + 174, boardPosition.y + 12};
        button->initBehavior(std::bind(&SCObjectViewer::OnRotateLeft, this), rotLeftButtonPosition, arrowDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(10)->data, objButtons.GetEntry(10)->size,
                                                            &rotLeftButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(11)->data,
                                                                objButtons.GetEntry(11)->size, &rotLeftButtonPosition);
        buttons.push_back(button);
    }
    // ROT DOWN OBJ BUTTON
    button_pck = objButtons.GetEntry(8);
    if (button_pck != nullptr) {
        button = new SCButton();
        Point2D rotDownButtonPosition = {boardPosition.x + 198, boardPosition.y + 24};
        button->initBehavior(std::bind(&SCObjectViewer::OnRotateDown, this), rotDownButtonPosition, arrowDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(8)->data, objButtons.GetEntry(8)->size,
                                                            &rotDownButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(9)->data, objButtons.GetEntry(9)->size,
                                                                &rotDownButtonPosition);
        buttons.push_back(button);
    }

    // ROT UP OBJ BUTTON
    button_pck = objButtons.GetEntry(6);
    if (button_pck != nullptr) {
        button = new SCButton();
        Point2D rotUpButtonPosition = {boardPosition.x + 198, boardPosition.y + 6};
        button->initBehavior(std::bind(&SCObjectViewer::OnRotateUp, this), rotUpButtonPosition, arrowDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(6)->data, objButtons.GetEntry(6)->size,
                                                            &rotUpButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(7)->data, objButtons.GetEntry(7)->size,
                                                                &rotUpButtonPosition);
        buttons.push_back(button);
    }

    button_pck = objButtons.GetEntry(4);
    if (button_pck != nullptr) {
        // ZOOM OUT OBJ BUTTON  
        button = new SCButton();
        Point2D zoomOutButtonPosition = {boardPosition.x + 122, boardPosition.y + 25};
        button->initBehavior(std::bind(&SCObjectViewer::OnZoomOut, this), zoomOutButtonPosition, arrowDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(4)->data, objButtons.GetEntry(4)->size,
                                                            &zoomOutButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(5)->data, objButtons.GetEntry(5)->size,
                                                                &zoomOutButtonPosition);
        buttons.push_back(button);
    }
    button_pck = objButtons.GetEntry(2);
    if (button_pck != nullptr) {
        // ZOOM IN OBJ BUTTON
        button = new SCButton();
        Point2D zoomInButtonPosition = {boardPosition.x + 121, boardPosition.y + 7};
        button->initBehavior(std::bind(&SCObjectViewer::OnZoomIn, this), zoomInButtonPosition, arrowDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(2)->data, objButtons.GetEntry(2)->size,
                                                            &zoomInButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(3)->data, objButtons.GetEntry(3)->size,
                                                                &zoomInButtonPosition);
        buttons.push_back(button);
    }
    // NEXT OBJ BUTTON
    Point2D nextDimension = {75, 15};
    button_pck = objButtons.GetEntry(0);
    if (button_pck != nullptr) {
        
        button = new SCButton();
        Point2D nextButtonPosition = {boardPosition.x + 10, boardPosition.y + 15};
        button->initBehavior(std::bind(&SCObjectViewer::OnNext, this), nextButtonPosition, nextDimension);
        button->appearance[SCButton::APR_UP].InitWithPosition(objButtons.GetEntry(0)->data, objButtons.GetEntry(0)->size,
                                                            &nextButtonPosition);
        button->appearance[SCButton::APR_DOWN].InitWithPosition(objButtons.GetEntry(1)->data, objButtons.GetEntry(1)->size,
                                                                &nextButtonPosition);
        buttons.push_back(button);
    }
    PakEntry *entry8 = archive->GetEntry(8);
    PakArchive file8;
    file8.InitFromRAM("OBJVIEW.PAK: file 8", entry8->data, entry8->size);
    bluePrint.init(file8.GetEntry(0)->data, file8.GetEntry(0)->size);

    RSPalette palette;
    TreEntry *entries = (TreEntry *)Assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    
    if (entries != nullptr) {
        palette.initFromFileRam(entries->data, entries->size);
    } else {
        FileData *f = Assets.GetFileData("PALETTE.IFF");
        if (f != nullptr) {
            palette.initFromFileData(f);
        }
    }
    this->palette = *palette.GetColorPalette();
}

void SCObjectViewer::init(void) {

    TreEntry *objViewIFF =
        Assets.GetEntryByName("..\\..\\DATA\\GAMEFLOW\\OBJVIEW.IFF");
    TreEntry *objViewPAK =
        Assets.GetEntryByName("..\\..\\DATA\\GAMEFLOW\\OBJVIEW.PAK");

    PakArchive assets;
    assets.InitFromRAM("OBJVIEW.PAK", objViewPAK->data, objViewPAK->size);
    ParseAssets(&assets);

    objs.initFromRam(objViewIFF->data, objViewIFF->size);


    currentObject = 0;

    startTime = SDL_GetTicks();
}

void SCObjectViewer::runFrame(void) {

    checkButtons();

    VGA.activate();
    VGA.getFrameBuffer()->clear();
    VGA.setPalette(&this->palette);

    VGA.setPalette(&this->palette);

    // Draw static
    VGA.getFrameBuffer()->drawShape(&bluePrint);

    VGA.vSync();

    /**/
    // Ok now time to draw the model
    Renderer.clearDepth();

    uint32_t currentTime = SDL_GetTicks();
    uint32_t totalTime = currentTime - startTime;

    RSShowCase showCase = objs.showCases[currentObject];

    Point3D newPosition;
    newPosition.x = showCase.cameraDist / 150 * cosf(totalTime / 2000.0f);
    newPosition.y = showCase.cameraDist / 350;
    newPosition.z = showCase.cameraDist / 150 * sinf(totalTime / 2000.0f);

    Renderer.getCamera()->SetPosition(&newPosition);
    Point3D lookAt = {0, 0, 0};
    Renderer.getCamera()->lookAt(&lookAt);

    light.x = 4 * cosf(-1 * totalTime / 20000.0f);
    light.y = 4;
    light.z = 4 * sinf(-1 * totalTime / 20000.0f);
    Renderer.setLight(&light);

    // the camera matrices without the vertical offset of the flight
    float verticalOffset = Renderer.verticalOffset;
    Renderer.verticalOffset = 0.0f;
    Renderer.initRenderCameraView();
    Renderer.verticalOffset = verticalOffset;
    Renderer.pushMatrix();
    Renderer.rotateMatrix(this->rotateLeftRightAngle, 1, 0, 0);
    Renderer.pushMatrix();
    Renderer.rotateMatrix(this->rotateUpDownAngle, 0, 0, 1);

    Renderer.scaleMatrix(1 / this->zoomFactor, 1 / this->zoomFactor, 1 / this->zoomFactor);
    if (objs.showCases[currentObject].entity->triangles.size() > 0) {
        Renderer.drawModel(objs.showCases[currentObject].entity, Renderer.lodLevel);    
    } else if (objs.showCases[currentObject].entity->animations.size() > 0) {
        this->fps++;
        if (this->fps > 12) {
            this->fps = 0;
            this->current_frame = (this->current_frame + 1) % objs.showCases[currentObject].entity->animations.size();
        }
        Renderer.drawBillboard(
            {0, 0, 0},
            objs.showCases[currentObject].entity->animations[this->current_frame],
            1.0f / this->zoomFactor
        );
    } else {
        printf("No model to draw for %s\n", objs.showCases[currentObject].displayName.c_str());
    }
    
    Renderer.popMatrix();
    Renderer.popMatrix();

    VGA.activate();
    VGA.getFrameBuffer()->clear();
    VGA.setPalette(&this->palette);

    VGA.getFrameBuffer()->drawShape(&title);

    drawButtons();

    // Draw Mouse
    Mouse.draw();

    VGA.vSync();
    /**/
}
