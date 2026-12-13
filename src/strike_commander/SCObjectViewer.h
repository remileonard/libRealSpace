//
//  NSObjectViewer.h
//  libRealSpace
//
//  Created by fabien sanglard on 1/3/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#ifndef __libRealSpace__NSObjectViewer__
#define __libRealSpace__NSObjectViewer__

#include "../realspace/RSObjviewer.h"

class SCObjectViewer : public IActivity, public Creatable<SCObjectViewer> {
    
public:
    SCObjectViewer();
    ~SCObjectViewer();
    
    void init( );
    
    void runFrame(void);
    void focus(void);
    void unFocus(void);
    
    void NextObject(void);
    float rotateUpDownAngle;
    float rotateLeftRightAngle;
    float zoomFactor;
    // Musique jouée au premier focus.
    uint8_t music_bank{ 0 };
    uint8_t music_track{ 25 };

protected:

    RSObjViewer objs;
    
    void ParseAssets(PakArchive* archive);
    
    RLEShape bluePrint;
    RLEShape title;
    RLEShape board;
    int fps{0};
    int current_frame{0};
    uint32_t currentObject;

    //For rotating the object
    uint32_t startTime;
    Point3D light{0, 0, 0};
    void OnExit(void);
    void OnNext(void);
    void OnZoomOut(void);
    void OnZoomIn(void);
    void OnRotateLeft(void);
    void OnRotateRight(void);
    void OnRotateUp(void);
    void OnRotateDown(void);
};

#endif /* defined(__libRealSpace__NSObjectViewer__) */
