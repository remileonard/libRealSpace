//
//  WOGAssetManager.h
//  libRealSpace
//
//  Fichiers de Wings of Glory : archives TRE à noms en clair (WOGDATA1.TRE, WOGDATA2.TRE, WOGDATA3.TRE et ses
//  variantes WOGDAT3F.TRE, WOGDAT3G.TRE, montées par WINGS_OF.EXE) et archives XTRE à noms hachés (FLIGHTHD.TRE,
//  FLIGHTCD.TRE, lues par le programme du vol GLORY.EXE). strike_commander_re/analysis/wings/README.md § 3 et § 7.
//

#pragma once
#include "../realspace/AssetManager.h"
#include "../realspace/XTreArchive.h"

class WOGAssetManager : public AssetManager {
public:
    WOGAssetManager();
    ~WOGAssetManager() override;
    using AssetManager::init;
    // Les archives XTRE sont reconnues à leur en-tête et gardées à part ; les autres sont montées par AssetManager.
    void init(std::vector<std::string> nameIds) override;
    // Nom cherché d'abord dans les archives à noms en clair, puis par son hachage dans les archives XTRE, dans
    // l'ordre de la liste. Une entrée trouvée dans une archive XTRE reste à cette archive (elle garde les fichiers
    // déjà décompressés).
    TreEntry *GetEntryByName(std::string name) override;
    std::vector<XTreArchive *> xtres;

private:
    void releaseXtres(void);
};
