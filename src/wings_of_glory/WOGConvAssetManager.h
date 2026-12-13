//
//  WOGConvAssetManager.h
//  libRealSpace

#pragma once
#include "../strike_commander/precomp.h"

class WOGConvAssetManager : public ConvAssetManager {
public:
    static std::string wwiFigureName(int entry);
    std::string addWWIFigure(const std::string &scriptName);

protected:
    void BuildDB(void) override;

private:
    PakArchive wwiShps;
};
