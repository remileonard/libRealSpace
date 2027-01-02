//
//  WOGObjViewer.h
//  libRealSpace
//
//  Lecture de GAMEFLOW\OBJVIEW.IFF de Wings of Glory (FORM VIEW, chunk OBJS : fiches de 33 octets).
//

#pragma once
#include "../strike_commander/precomp.h"
#include <string>
#include <vector>

struct WOGShowCase {
    std::string object_name;
    std::string title;
    bool on_ground{ false };
    float heading{ 0.0f };
    float pitch{ 0.0f };
    int distance_step{ 0 };
};

class WOGObjViewer {
public:
    std::vector<WOGShowCase> show_cases;

    void InitFromRam(uint8_t *data, size_t size);

private:
    static constexpr size_t SHOW_CASE_SIZE = 33;

    void parseVIEW(uint8_t *data, size_t size);
    void parseVIEW_OBJS(uint8_t *data, size_t size);
};
