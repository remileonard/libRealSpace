//
//  WOGObjViewer.cpp
//  libRealSpace
//

#include "WOGObjViewer.h"

void WOGObjViewer::InitFromRam(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["VIEW"] = std::bind(&WOGObjViewer::parseVIEW, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGObjViewer::parseVIEW(uint8_t *data, size_t size) {
    IFFSaxLexer lexer;
    std::unordered_map<std::string, std::function<void(uint8_t * data, size_t size)>> handlers;
    handlers["OBJS"] = std::bind(&WOGObjViewer::parseVIEW_OBJS, this, std::placeholders::_1, std::placeholders::_2);
    lexer.InitFromRAM(data, size, handlers);
}

void WOGObjViewer::parseVIEW_OBJS(uint8_t *data, size_t size) {
    ByteStream stream(data, size);
    size_t count = size / SHOW_CASE_SIZE;
    for (size_t i = 0; i < count; i++) {
        WOGShowCase show_case;
        show_case.object_name = stream.ReadString(9);
        show_case.title = stream.ReadString(17);
        show_case.on_ground = (stream.ReadByte() & 1) != 0;
        show_case.heading = (float)stream.ReadShort();
        show_case.pitch = (float)stream.ReadShort();
        show_case.distance_step = stream.ReadShort();
        this->show_cases.push_back(show_case);
    }
    printf("WOG VIEWER: %zu objets dans OBJVIEW.IFF\n", this->show_cases.size());
}
