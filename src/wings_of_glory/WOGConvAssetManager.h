//
//  WOGConvAssetManager.h
//  libRealSpace
//
//  Données des conversations de Wings of Glory : celles de ConvAssetManager (CONVDATA.IFF, CONVSHPS.PAK, CONVPALS.PAK,
//  décors à éléments de 5 octets dont la source 1 est WWISHPS.PAK / WWIPALS.PAK), plus les figures des plans
//  GROUP_SHOT_WWI, prises dans GAMEFLOW\WWISHPS.PAK (IMPL_WOG_DEROULEMENT.md).
//
#pragma once
#include "../strike_commander/precomp.h"

class WOGConvAssetManager : public ConvAssetManager {
public:
    // nom d'une figure de WWISHPS.PAK dans la table des figures : « WWISHPS » suivi du numéro d'entrée
    static std::string wwiFigureName(int entry);
    // Conv_PlayScript_14F62 : le dernier caractère du nom est effacé, le reste converti en nombre (CRT_Atol_22B1) :
    // c'est l'entrée de WWISHPS.PAK (figure « 210 » → entrée 21). Rend le nom de la figure, ajoutée si besoin.
    std::string addWWIFigure(const std::string &scriptName);

protected:
    void BuildDB(void) override;

private:
    PakArchive wwiShps;
};
