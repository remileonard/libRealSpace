//
//  SCFont.cpp
//  libRealSpace
//
//  Created by Fabien Sanglard on 2/5/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "RSFont.h"


RSFont::RSFont(){
    
}

RSFont::~RSFont(){
    
}

RLEShape* RSFont::GetShapeForChar(char c){
    if (this->letters.size() == 0) {
        return nullptr;
    }
    uint8_t index = static_cast<uint8_t>(c);
    if (index >= this->letters.size()) {
        return nullptr;
    }
    return this->letters[index];
}

void RSFont::releaseLetters() {
    for (auto letter : this->letters) {
        delete letter;
    }
    this->letters.clear();
}

void RSFont::InitFromPAK(PakArchive* fontArchive){
    for (size_t i = 0 ; i < fontArchive->GetNumEntries(); i++) {
        PakEntry* entry = fontArchive->GetEntry(i);
        RLEShape* s = new RLEShape();
        s->init(entry->data,entry->size);
        letters.push_back(s);
    }
}