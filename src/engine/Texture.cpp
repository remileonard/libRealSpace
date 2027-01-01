//
//  Texture.cpp
//  iff
//
//  Created by Fabien Sanglard on 12/20/2013.
//  Copyright (c) 2013 Fabien Sanglard. All rights reserved.
//

#include "Texture.h"
#include "../realspace/RSImage.h"
#include "../engine/SCRenderer.h"
#include <algorithm>
#include <cassert>
#include <cstdlib>

Texture::Texture()
 : data(0),
  locFlag(DISK)

{
    
}
uint8_t convertFrom6To8(uint8_t value) { 
    
    uint8_t algo1 = (value << 2) | (value & 0x30 >> 4);
    uint8_t algo2 = (value * 255) / 63;
    uint8_t algo3 = (value << 2) | (value >> 4);
    uint8_t algo4 = (value * (255.0f / 63.0f));
    uint8_t algo5 = (value * (255/63.0f));
    uint8_t algo6 = (value * 254 / 63);

    
    return algo2;
}
void VGAPalette::Diff(VGAPalette* other){
    for (int i=0  ;i <256 ; i++){
        if(colors[i].r != other->colors[i].r ||
            colors[i].g != other->colors[i].g ||
            colors[i].b != other->colors[i].b ||
            colors[i].a != other->colors[i].a
            ) {}
    }
}
void VGAPalette::ReadPatch(ByteStream* s){ 
    int16_t offset = s->ReadShort();
    int16_t numColors = s->ReadShort();
    
    if (offset + numColors > 256){
        return;
    }
    
    for (uint16_t i= 0 ; i < numColors ; i++){
        colors[offset+i].r = s->ReadByte();
        colors[offset+i].g = s->ReadByte();
        colors[offset+i].b = s->ReadByte();
        colors[offset+i].a = 255;

        uint8_t r = colors[offset+i].r;
        uint8_t g = colors[offset+i].g;
        uint8_t b = colors[offset+i].b;

        r = convertFrom6To8(r);
        g = convertFrom6To8(g);
        b = convertFrom6To8(b);

        colors[offset+i].r = r;
        colors[offset+i].g = g;
        colors[offset+i].b = b;
    }
    
}
void VGAPalette::CopyFromOtherPalette(VGAPalette* other, bool filter){
    int i=-1;
    for (auto c : other->colors){
        i++;
        if (filter) {
            if (c.r == 0 && c.g == 255 && c.b == 0) {
                continue;
            }
            if (c.r == 255 && c.g == 0 && c.b == 255) {
                continue;
            }
            if (c.r == 255 && c.g == 0 && c.b == 143) {
                continue;
            }
            if (c.r == 0 && c.g == 191 && c.b == 0) {
                continue;
            }
        }
        colors[i] = c;
    }
}


uint32_t VGAPalette::colorByte(float value) {
    return (uint32_t)(std::max)(0.0f, (std::min)(255.0f, value + 0.5f));
}

uint32_t VGAPalette::packColor(float r, float g, float b, float a) {
    return colorByte(r * 255.0f) | colorByte(g * 255.0f) << 8 | colorByte(b * 255.0f) << 16 | colorByte(a * 255.0f) << 24;
}

uint32_t VGAPalette::packColor(const float color[4]) {
    return packColor(color[0], color[1], color[2], color[3]);
}

void VGAPalette::shadeAlongRamp(const std::vector<PaletteRange> &ranges, int colour, float intensity, RampFirst first, float rgb[3]) const {
    const PaletteRange *range = nullptr;
    for (const PaletteRange &r : ranges) {
        if (r.first <= colour && colour <= r.first + r.fog) {
            range = &r;
            break;
        }
    }
    const Texel &c = this->colors[colour & 0xff];
    int n = range != nullptr ? colour - range->first : 0;
    if (range != nullptr && n == 0) {
        if (first == RampFirst::ITSELF) {
            rgb[0] = c.r;
            rgb[1] = c.g;
            rgb[2] = c.b;
            return;
        }
        n = range->shades;
    }
    if (n <= 0) {
        rgb[0] = c.r * intensity;
        rgb[1] = c.g * intensity;
        rgb[2] = c.b * intensity;
        return;
    }
    float t = intensity * n;
    int k0 = (std::min)((int)t, n - 1);
    float f = t - k0;
    const Texel &a = this->colors[(range->first + k0) & 0xff];
    const Texel &b = this->colors[(range->first + k0 + 1) & 0xff];
    rgb[0] = a.r + (b.r - a.r) * f;
    rgb[1] = a.g + (b.g - a.g) * f;
    rgb[2] = a.b + (b.b - a.b) * f;
}

uint32_t VGAPalette::shade(const std::vector<PaletteRange> &ranges, int colour, float intensity, RampFirst first) const {
    float rgb[3];
    this->shadeAlongRamp(ranges, colour, intensity, first, rgb);
    return colorByte(rgb[0]) | colorByte(rgb[1]) << 8 | colorByte(rgb[2]) << 16 | 0xff000000u;
}

int VGAPalette::squaredDistance(const Texel &color, int r, int g, int b) {
    int dr = color.r - r;
    int dg = color.g - g;
    int db = color.b - b;
    return dr * dr + dg * dg + db * db;
}

uint8_t VGAPalette::nearestColor(int r, int g, int b, int count) const {
    int best = 0;
    int best_distance = 1 << 30;
    for (int i = 0; i < count; i++) {
        int distance = squaredDistance(this->colors[i], r, g, b);
        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return (uint8_t)best;
}

uint8_t VGAPalette::nearestColor(const std::vector<uint8_t> &candidates, uint32_t color) const {
    int r = (int)(color & 0xff);
    int g = (int)(color >> 8 & 0xff);
    int b = (int)(color >> 16 & 0xff);
    bool opaque = (color >> 24) >= 128;
    uint8_t best = candidates.front();
    int best_distance = 1 << 30;
    for (uint8_t i : candidates) {
        if ((this->colors[i].a >= 128) != opaque) {
            continue;
        }
        int distance = squaredDistance(this->colors[i], r, g, b);
        if (distance < best_distance) {
            best_distance = distance;
            best = i;
        }
    }
    return best;
}

uint8_t VGAPalette::nearestVGAColor(int r, int g, int b) const {
    int best = 0;
    int best_distance = 1 << 30;
    for (int i = 0; i < 256; i++) {
        const Texel &c = this->colors[i];
        int dr = std::abs(r - (c.r * 63 + 127) / 255);
        int dg = std::abs(g - (c.g * 63 + 127) / 255);
        int db = std::abs(b - (c.b * 63 + 127) / 255);
        if (dr + dg + db < best_distance) {
            best_distance = dr + dg + db;
            best = i;
        }
    }
    return (uint8_t)best;
}

int VGAPalette::colorDistance(uint8_t first, uint8_t second) const {
    const Texel &a = this->colors[first];
    const Texel &b = this->colors[second];
    return std::abs(a.r - b.r) + std::abs(a.g - b.g) + std::abs(a.b - b.b);
}

Texture::~Texture(){
    SCRenderer &Renderer = SCRenderer::getInstance();
    if (id)
        Renderer.deleteTextureInGPU(this);
    if (data)
        free(data);
}

void Texture::set(RSImage* image){
    
    strncpy(this->name,image->name,8);
    this->width = image->width;
    this->height = image->height;
    this->data = (uint8_t*)malloc(width*height*4);
    this->needAphaFix = image->flags == 1;
    locFlag = RAM;
}

uint32_t Texture::getTextureID(void){
    
    
    return id;
    
}
// Position du pixel (x, y) dans une image RGBA de largeur w
static int texelOffset(int w, int x, int y) {
    return (y * w + x) * 4;
}

// Anti-halo: propage la couleur des voisins opaques dans les pixels totalement transparents
static void AlphaBleedRGBA8(uint8_t* data, int w, int h, int iterations = 8) {
    if (!data || w<=0 || h<=0) return;
    std::vector<uint8_t> src(data, data + (size_t)w*h*4);
    std::vector<uint8_t> dst = src;

    for (int it=0; it<iterations; ++it) {
        dst = src;
        for (int y=0; y<h; ++y) {
            for (int x=0; x<w; ++x) {
                int i = texelOffset(w, x, y);
                if (src[i+3] != 0) continue; // ne traite que les pixels totalement transparents
                int count=0; int r=0,g=0,b=0;
                const int nx[8]={-1,0,1,-1,1,-1,0,1};
                const int ny[8]={-1,-1,-1,0,0,1,1,1};
                for (int k=0;k<8;++k){
                    int xx = x+nx[k], yy = y+ny[k];
                    if (xx<0||yy<0||xx>=w||yy>=h) continue;
                    int j = texelOffset(w, xx, yy);
                    if (src[j+3]==0) continue; // voisin transparent: ignore
                    r += src[j+0]; g += src[j+1]; b += src[j+2];
                    ++count;
                }
                if (count>0) {
                    dst[i+0] = (uint8_t)(r / count);
                    dst[i+1] = (uint8_t)(g / count);
                    dst[i+2] = (uint8_t)(b / count);
                    // alpha reste 0
                }
            }
        }
        src.swap(dst);
    }
    std::memcpy(data, src.data(), (size_t)w*h*4);
}

void Texture::updateContent(RSImage* image){
    
    uint8_t* src = image->data;
    uint8_t* dst = this->data;
    VGAPalette* palette = image->palette;
    bool hasAlpha = false;

    for(int i=0 ; i < image->height ; i++){
        for(int j=0 ; j < image->width  ; j++){
            
            uint8_t* srcIndex = src + j + i* image->width;
            const Texel* src = palette->GetRGBColor( (*srcIndex) );
            
            dst[0] = src->r;
            dst[1] = src->g;
            dst[2] = src->b;
			if (src->a == 0) {
                hasAlpha = true;
            }
            dst[3] = src->a;

            dst+=4;
        }
    }
    
    // Appliquer l’anti-halo une seule fois si la texture a de l’alpha
    if (hasAlpha && needAphaFix) {
        AlphaBleedRGBA8(this->data, (int)this->width, (int)this->height, 8);
    }
}
