//
//  WOGAssetManager.h
//  libRealSpace


#pragma once
#include "../realspace/AssetManager.h"
#include "../realspace/XTreArchive.h"

class WOGAssetManager : public AssetManager {
public:
    WOGAssetManager();
    ~WOGAssetManager() override;
    using AssetManager::init;
    void init(std::vector<std::string> nameIds) override;
    TreEntry *GetEntryByName(std::string name) override;
    std::vector<XTreArchive *> xtres;

private:
    void releaseXtres(void);
};
