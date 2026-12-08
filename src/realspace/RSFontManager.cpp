//
//  SCFontManager.cpp
//  libRealSpace
//
//  Created by Fabien Sanglard on 2/5/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "RSFontManager.h"


RSFontManager::RSFontManager(){
    
}

RSFontManager::~RSFontManager(){
    
}

void RSFontManager::init(){
    AssetManager &amana = AssetManager::instance();
    std::vector<std::string> fonts_index = {
        "..\\..\\DATA\\FONTS\\CALCFONT.SHP",
        "..\\..\\DATA\\FONTS\\CAMROPT.SHP",
        "..\\..\\DATA\\FONTS\\CHKEXIT.SHP",
        "..\\..\\DATA\\FONTS\\COCKOPT.SHP",
        "..\\..\\DATA\\FONTS\\CONVFONT.SHP",
        "..\\..\\DATA\\FONTS\\DETLOPT.SHP",
        "..\\..\\DATA\\FONTS\\FLITOPT.SHP",
        "..\\..\\DATA\\FONTS\\FORMFONT.SHP",
        "..\\..\\DATA\\FONTS\\GAMEOPT.SHP",
        "..\\..\\DATA\\FONTS\\GRAVFONT.SHP",
        "..\\..\\DATA\\FONTS\\HUDFONT.SHP",
        "..\\..\\DATA\\FONTS\\JOYCALIB.SHP",
        "..\\..\\DATA\\FONTS\\LEDGFONT.SHP",
        "..\\..\\DATA\\FONTS\\MAINOPT.SHP",
        "..\\..\\DATA\\FONTS\\MAPFONT.SHP",
        "..\\..\\DATA\\FONTS\\MENBGRND.SHP",
        "..\\..\\DATA\\FONTS\\MENFONT.SHP",
        "..\\..\\DATA\\FONTS\\MTYPEBUT.SHP",
        "..\\..\\DATA\\FONTS\\OPTFONT.SHP",
        "..\\..\\DATA\\FONTS\\OVBKGRND.SHP",
        "..\\..\\DATA\\FONTS\\OVBUTUD.SHP",
        "..\\..\\DATA\\FONTS\\OVPLAT.SHP",
        "..\\..\\DATA\\FONTS\\RESTART.SHP",
        "..\\..\\DATA\\FONTS\\SHUDFONT.SHP",
        "..\\..\\DATA\\FONTS\\SM-FONT.SHP",
        "..\\..\\DATA\\FONTS\\TR1PLAT.SHP",
        "..\\..\\DATA\\FONTS\\TR2BUTUD.SHP",
        "..\\..\\DATA\\FONTS\\TR2PLAT.SHP",
        "..\\..\\DATA\\FONTS\\3DSTUFON.SHP",
        "..\\..\\DATA\\FONTS\\AUDIOPT.SHP",
        "..\\..\\DATA\\FONTS\\BOARDFNT.SHP"
    };
    

    for (auto font_item : fonts_index) {
        TreEntry* convFontEntry = amana.GetEntryByName(font_item);
        if (convFontEntry == nullptr) continue;
        PakArchive fontArch;
        fontArch.InitFromRAM(font_item.c_str(),convFontEntry->data,convFontEntry->size);
        RSFont *font = new RSFont();
        font->InitFromPAK(&fontArch);
        fonts[font_item] = font;
    }
}

// Police absente de la liste chargée par init (par exemple FONTS\\MMSML.SHP ou FONTS\\TAGFONT.SHP de Pacific Strike) :
// lue dans les données à la première demande, puis gardée.
RSFont* RSFontManager::GetFont(const char* name){
    auto found = fonts.find(name);
    if (found != fonts.end()) {
        return found->second;
    }
    TreEntry* fontEntry = AssetManager::instance().GetEntryByName(name);
    if (fontEntry == nullptr) {
        return nullptr;
    }
    PakArchive fontArch;
    fontArch.InitFromRAM(name, fontEntry->data, fontEntry->size);
    RSFont *font = new RSFont();
    font->InitFromPAK(&fontArch);
    fonts[name] = font;
    return font;
}

