#pragma once
//
//  PSDossierShot.h
//  libRealSpace
//
//  Dossier d'un pilote de Pacific Strike (SHOW_DOSSIER, Gameflow_ShowDossier_D3F00) : la page, la photo, trois lignes
//  d'identité, puis le texte tapé lettre par lettre.
//

#include "PSShot.h"

class PSDossierShot : public PSShot, public Creatable<PSDossierShot> {
public:
    using Creatable<PSDossierShot>::create;
    using Creatable<PSDossierShot>::registerType;

    ~PSDossierShot() override;
    void setPage(int page);

protected:
    static const int TEXT_X = 117;
    static const int TEXT_Y = 82;
    static const int TEXT_WIDTH = 150;
    static const int TEXT_HEIGHT = 106;
    static const int LINE_HEIGHT = 5;
    static const uint32_t READING_TICKS = 2000;

    RSFont *font{ nullptr };
    FrameBuffer *body{ nullptr };
    std::string text;
    size_t letters_typed{ 0 };
    Point2D cursor{};
    uint32_t reading_since{ 0 };
    bool key_held{ false };
    bool ignore_release{ false };

    bool drawNextImage(void) override;
    void checkKeyboard(void) override;
    void drawPicture(PakArchive &shapes, int entry);
    std::string readLine(ByteStream &stream);
    void printHeader(int y, const std::string &line);
    void typeLetters(size_t count);
    bool typing(void);
    bool anyKeyHeld(void);
    static uint32_t currentTick(void);
};
