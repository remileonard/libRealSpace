//
//  WOGMissionParser.h
//  libRealSpace

#pragma once
#include "../realspace/RSMission.h"
struct WOGPolygonArea : public AREA {
    std::vector<Vector3D> points;
    bool contains(const Vector3D &point) const override;
};
class WOGMissionParser : public RSMission {
public:
    static uint8_t readLoadoutType(uint8_t *data, size_t size);
    // chunk MISN/OBJM : texte de l'objectif de la mission (lecteur de mission d'EGLORY.EXE, 12FB8h ; carte, bloc « Mission »)
    std::string objective;
    // chunk MISN/HOME : numéro de zone et position de la base (Mission::landed)
    bool has_home{ false };
    uint16_t home_area{ 0 };
    Vector3D home_offset{ 0.0f, 0.0f, 0.0f };
    Vector3D homePosition() const;

protected:
    void parseMISN(uint8_t *data, size_t size) override;
    void parseMISN_OBJM(uint8_t *data, size_t size);
    void parseMISN_HOME(uint8_t *data, size_t size);
    void parseMISN_AREA(uint8_t *data, size_t size) override;
    // PROG de GLORY.EXE (analysis/wings/README.md § 8.1, 8.2) : mots de 16 bits, argument supplémentaire après la marque 9
    void paseMissionScript(uint8_t *data, size_t size) override;
};
