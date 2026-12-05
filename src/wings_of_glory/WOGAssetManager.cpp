//
//  WOGAssetManager.cpp
//  libRealSpace
//

#include "WOGAssetManager.h"
#include <algorithm>
#include <cctype>

WOGAssetManager::WOGAssetManager() {
}

// Chaque XTreArchive libère les entrées qu'elle a rendues et les données qu'elle a décompressées.
WOGAssetManager::~WOGAssetManager() {
    this->releaseXtres();
}

void WOGAssetManager::releaseXtres(void) {
    for (XTreArchive *xtre : this->xtres) {
        delete xtre;
    }
    this->xtres.clear();
}

void WOGAssetManager::init(std::vector<std::string> nameIds) {
    std::vector<std::string> named;
    this->releaseXtres();
    for (const std::string &nameId : nameIds) {
        FileData *fileData = this->GetFileData(nameId);
        if (fileData == nullptr) {
            printf("Archive absente : '%s'.\n", nameId.c_str());
            continue;
        }
        if (!XTreArchive::IsXtre(fileData->data, fileData->size)) {
            named.push_back(nameId);
            continue;
        }
        XTreArchive *xtre = new XTreArchive();
        if (xtre->InitFromRAM(nameId.c_str(), fileData->data, fileData->size)) {
            printf("Archive XTRE '%s' : %zu fichiers.\n", nameId.c_str(), xtre->GetNumFiles());
            this->xtres.push_back(xtre);
        } else {
            delete xtre;
        }
    }
    AssetManager::init(named);
}

TreEntry *WOGAssetManager::GetEntryByName(std::string name) {
    TreEntry *entry = AssetManager::GetEntryByName(name);
    if (entry != nullptr) {
        return entry;
    }
    std::string upper = name;
    std::transform(upper.begin(), upper.end(), upper.begin(), ::toupper);
    for (XTreArchive *xtre : this->xtres) {
        entry = xtre->GetEntryByName(upper.c_str());
        if (entry != nullptr) {
            return entry;
        }
    }
    return nullptr;
}
