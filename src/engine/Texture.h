//
//  Texture.h
//  iff
//
//  Created by Fabien Sanglard on 12/20/2013.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//

#pragma once

#include <vector>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
#include <stdlib.h>
#include <stdio.h>

#ifdef __cplusplus
}
#endif
#include "../commons/ByteStream.h"

class RSPalette;
uint8_t convertFrom6To8(uint8_t value);
typedef struct Texel{
    uint8_t r{0};
    uint8_t g{0};
    uint8_t b{0};
    uint8_t a{0};

    // moyenne des trois composantes, de 0 à 255
    int luminance() const {
        return (this->r + this->g + this->b) / 3;
    }

    // couleur RGBA, rouge dans l'octet de poids faible ; la transparence est celle demandée, pas celle de la palette
    uint32_t rgba(uint8_t alpha = 255) const {
        return (uint32_t)this->r | (uint32_t)this->g << 8 | (uint32_t)this->b << 16 | (uint32_t)alpha << 24;
    }
} Texel;

struct PaletteRange {
    uint16_t first{0};
    uint16_t shades{0};
    uint16_t fog{0};
};

// première couleur d'une rampe : toute la rampe (faces des objets) ou cette couleur elle-même (texels)
enum class RampFirst {
    WHOLE_RAMP,
    ITSELF
};

typedef struct VGAPalette{
    
    Texel colors[256];

    void SetColor(uint8_t value,Texel texel){
        colors[value].a = texel.a;
        colors[value].r = texel.r;
        colors[value].g = texel.g;
        colors[value].b = texel.b;
    }
    
    Texel* GetRGBColor(uint8_t value){
        return &colors[value];
    }
    
    Texel* GetRGBColorSetAlpha(uint8_t value, bool setAlpha){
        if (setAlpha){
            colors[value].a = 0;
        }
        return &colors[value];
    }
    
    void Diff(VGAPalette* other);
    void ReadPatch(ByteStream* s);
    void CopyFromOtherPalette(VGAPalette* other, bool filter=true);

    // couleur RGBA, rouge dans l'octet de poids faible ; composantes de 0 à 1
    static uint32_t packColor(float r, float g, float b, float a = 1.0f);
    static uint32_t packColor(const float color[4]);
    // couleur éclairée le long de sa rampe ; composantes de 0 à 255
    void shadeAlongRamp(const std::vector<PaletteRange> &ranges, int colour, float intensity, RampFirst first, float rgb[3]) const;
    uint32_t shade(const std::vector<PaletteRange> &ranges, int colour, float intensity, RampFirst first) const;
    // somme des carrés des écarts, parmi les count premières couleurs ; composantes de 0 à 255
    uint8_t nearestColor(int r, int g, int b, int count = 256) const;
    // même comparaison, parmi les candidates de même transparence que color (RGBA)
    uint8_t nearestColor(const std::vector<uint8_t> &candidates, uint32_t color) const;
    // Palette_FindNearest_FA5F d'OPTEST : somme des écarts absolus ; composantes de 0 à 63, comme dans les fichiers du jeu
    uint8_t nearestVGAColor(int r, int g, int b) const;
    // somme des écarts absolus entre deux couleurs de la palette ; composantes de 0 à 255
    int colorDistance(uint8_t first, uint8_t second) const;

private:
    static uint32_t colorByte(float value);
    static int squaredDistance(const Texel &color, int r, int g, int b);
    
} VGAPalette ;

class RSImage;

class Texture{
    
public:
    enum Location{ DISK=0x1,RAM=0x2,VRAM=0x4};

    size_t width{0};
    size_t height{0};
    char name[9];
    uint8_t* data{nullptr};
    bool initialized{false};
    bool animated{false};
    bool needAphaFix{false};
    uint8_t locFlag{0};
    uint32_t id{0};

    Texture();
    ~Texture();
    
    void set(RSImage* image );
    void updateContent(RSImage* image);
    uint32_t getTextureID(void);
    
};
