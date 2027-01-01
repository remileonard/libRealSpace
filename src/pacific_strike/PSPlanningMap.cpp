#include "PSPlanningMap.h"

static const uint8_t OUTLINE_COLOR = 119;
static const uint8_t NAME_COLOR = 230;
static const uint8_t INK_COLOR = 28;
static const uint8_t TRANSPARENT_COLOR = 255;

void PSPlanningMap::setMission(SCMission *planned) {
    this->init();
    this->mission = planned;
    this->missionObj = planned->mission;
    this->current_nav_point = &this->navigation_point;
    std::string world_name = planned->mission->mission_data.world_filename;
    std::transform(world_name.begin(), world_name.end(), world_name.begin(), ::toupper);
    auto found = this->navMap->maps.find(world_name);
    if (found != this->navMap->maps.end()) {
        this->theatre = found->second;
    }
    printf("PSPlanningMap: carte %s%s\n", world_name.c_str(), this->theatre != nullptr ? "" : " absente de NAVMAP.IFF");
}

bool PSPlanningMap::boxIsFree(int left, int top, int width, int height) {
    if (left < TEXT_LEFT || left + width - 1 > TEXT_RIGHT) {
        return false;
    }
    return SCNavMap::boxIsFree(left, top, width, height);
}

void PSPlanningMap::clampBox(int &left, int &top, int width, int height) {
    if (left + width - 1 > TEXT_RIGHT) {
        left = TEXT_RIGHT - width + 1;
    }
    if (top + height - 1 > TEXT_BOTTOM) {
        top = TEXT_BOTTOM - height + 1;
    }
    left = (std::max)(left, (int)TEXT_LEFT);
    top = (std::max)(top, (int)TEXT_TOP);
}

void PSPlanningMap::printLabel(int left, int top, std::string text, uint8_t label_color) {
    Point2D origin = {
        left,
        top
    };
    this->label_layer.fillWithColor(TRANSPARENT_COLOR);
    this->label_layer.printText(this->navMap->font, &origin, (char *)text.c_str(), 0, 0, (uint32_t)text.size(), 0, 0);
    size_t pixels = (size_t)this->label_layer.width * this->label_layer.height;
    std::replace(this->label_layer.framebuffer, this->label_layer.framebuffer + pixels, INK_COLOR, label_color);
    VGA.getFrameBuffer()->blitWithMask(this->label_layer.framebuffer, 0, 0, this->label_layer.width, this->label_layer.height, TRANSPARENT_COLOR);
}

void PSPlanningMap::drawOutline(AREA *area, Point2D center) {
    FrameBuffer *screen = VGA.getFrameBuffer();
    float half = this->navMap->world_half_size;
    float scale_x = half / (float)(this->navMap->map_width / 2);
    float scale_y = half / (float)(this->navMap->map_height / 2);
    screen->plot_pixel(center.x, center.y, OUTLINE_COLOR);
    if (area->AreaType == 'B') {
        int west = center.x - (int)floorf(area->west / scale_x);
        int east = center.x + (int)floorf(area->east / scale_x);
        int north = center.y - (int)floorf(area->north / scale_y);
        int south = center.y + (int)floorf(area->south / scale_y);
        screen->line(west, north, east, north, OUTLINE_COLOR);
        screen->line(west, south, east, south, OUTLINE_COLOR);
        screen->line(west, north, west, south, OUTLINE_COLOR);
        screen->line(east, north, east, south, OUTLINE_COLOR);
        return;
    }
    int radius_x = (int)floorf(area->radius / scale_x);
    int radius_y = (int)floorf(area->radius / scale_y);
    screen->ellipse(center.x, center.y, radius_x, radius_y, OUTLINE_COLOR);
}

void PSPlanningMap::drawName(AREA *area, Point2D center) {
    std::vector<int> offsets = {
        0,
        10,
        -10
    };
    this->label_first_try_only = true;
    for (int offset : offsets) {
        this->drawLabel(center.x, center.y + offset, area->AreaName, NAME_COLOR);
        if (!this->label_first_try_only) {
            return;
        }
    }
    this->label_first_try_only = false;
    this->drawLabel(center.x, center.y, area->AreaName, NAME_COLOR);
}

void PSPlanningMap::draw(int offset_x, int offset_y) {
    if (this->theatre != nullptr) {
        Point2D position = {
            offset_x,
            offset_y
        };
        this->theatre->SetPosition(&position);
        VGA.getFrameBuffer()->drawShape(this->theatre);
    }
    std::vector<std::pair<AREA *, Point2D>> shown;
    for (auto scene : this->missionObj->mission_data.scenes) {
        AREA *area = this->sceneArea(scene);
        if (area != nullptr) {
            Point2D center = this->worldToMap(area->position.x, area->position.z);
            center.x += offset_x;
            center.y += offset_y;
            shown.push_back(std::make_pair(area, center));
        }
    }
    this->label_boxes.clear();
    for (auto &zone : shown) {
        this->drawOutline(zone.first, zone.second);
    }
    for (auto &zone : shown) {
        this->drawName(zone.first, zone.second);
    }
}
