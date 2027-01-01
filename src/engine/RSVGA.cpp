//
//  VGA.cpp
//  libRealSpace
//
//  Created by Fabien Sanglard on 1/27/2014.
//  Copyright (c) 2014 Fabien Sanglard. All rights reserved.
//

#include "RSVGA.h"
#include "Config.hpp"
#include "../realspace/RSImage.h"
#include "../realspace/RSPalette.h"
#include "SDL2/SDL_opengl_glext.h"
// Ajouter après la fonction applyEagle2x existante
static inline uint8_t clampu8i(int v) {
    return (uint8_t)((v < 0) ? 0 : (v > 255 ? 255 : v));
}
// Fonction auxiliaire pour comparer deux couleurs (utilisée par SuperEagle)
bool colorEqual(uint32_t c1, uint32_t c2, int threshold = 0) {
    if (c1 == c2) return true;

    uint8_t r1 = (c1 >> 24) & 0xFF;
    uint8_t g1 = (c1 >> 16) & 0xFF;
    uint8_t b1 = (c1 >> 8) & 0xFF;
    uint8_t a1 = c1 & 0xFF;
    
    uint8_t r2 = (c2 >> 24) & 0xFF;
    uint8_t g2 = (c2 >> 16) & 0xFF;
    uint8_t b2 = (c2 >> 8) & 0xFF;
    uint8_t a2 = c2 & 0xFF;
    
    int dr = abs(r1 - r2);
    int dg = abs(g1 - g2);
    int db = abs(b1 - b2);
    
    return (dr <= threshold && dg <= threshold && db <= threshold && a1 == a2);
}

// Fonction pour mélanger deux couleurs
uint32_t colorBlend(uint32_t c1, uint32_t c2) {
    uint8_t r1 = (c1 >> 24) & 0xFF;
    uint8_t g1 = (c1 >> 16) & 0xFF;
    uint8_t b1 = (c1 >> 8) & 0xFF;
    uint8_t a1 = c1 & 0xFF;
    
    uint8_t r2 = (c2 >> 24) & 0xFF;
    uint8_t g2 = (c2 >> 16) & 0xFF;
    uint8_t b2 = (c2 >> 8) & 0xFF;
    uint8_t a2 = c2 & 0xFF;
    
    uint8_t r = (r1 + r2) / 2;
    uint8_t g = (g1 + g2) / 2;
    uint8_t b = (b1 + b2) / 2;
    uint8_t a = (a1 + a2) / 2;
    
    return (r << 24) | (g << 16) | (b << 8) | a;
}

// SuperEagle2x - Version améliorée de Eagle2x avec détection plus précise des contours
void applySuperEagle2x(uint32_t* src, uint32_t* dst, int width, int height) {
    int dst_width = width * 2;
    const int threshold = 30; // Seuil de tolérance pour la comparaison de couleurs
    
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            // Récupération des 9 pixels de la grille 3x3 autour du pixel courant
            uint32_t A = (x > 0 && y > 0) ? src[(y-1) * width + (x-1)] : src[y * width + x];
            uint32_t B = (y > 0) ? src[(y-1) * width + x] : src[y * width + x];
            uint32_t C = (x < width-1 && y > 0) ? src[(y-1) * width + (x+1)] : src[y * width + x];
            uint32_t D = (x > 0) ? src[y * width + (x-1)] : src[y * width + x];
            uint32_t E = src[y * width + x];  // Pixel central
            uint32_t F = (x < width-1) ? src[y * width + (x+1)] : src[y * width + x];
            uint32_t G = (x > 0 && y < height-1) ? src[(y+1) * width + (x-1)] : src[y * width + x];
            uint32_t H = (y < height-1) ? src[(y+1) * width + x] : src[y * width + x];
            uint32_t I = (x < width-1 && y < height-1) ? src[(y+1) * width + (x+1)] : src[y * width + x];
            
            // Position dans le buffer de destination
            uint32_t e0, e1, e2, e3; // Les 4 pixels de destination (2x2)
            
            // Règles SuperEagle pour le pixel supérieur gauche (e0)
            if (colorEqual(B, D, threshold) && !colorEqual(B, F, threshold) && !colorEqual(D, H, threshold)) {
                e0 = colorBlend(B, D);  // Mélange diagonal
            } else if (colorEqual(D, B, threshold) && !colorEqual(D, H, threshold) && !colorEqual(B, F, threshold)) {
                e0 = colorBlend(D, B);  // Mélange diagonal
            } else {
                e0 = E;  // Conserver le pixel central
            }
            
            // Règles pour le pixel supérieur droit (e1)
            if (colorEqual(B, F, threshold) && !colorEqual(B, D, threshold) && !colorEqual(F, H, threshold)) {
                e1 = colorBlend(B, F);  // Mélange diagonal
            } else if (colorEqual(F, B, threshold) && !colorEqual(F, H, threshold) && !colorEqual(B, D, threshold)) {
                e1 = colorBlend(F, B);  // Mélange diagonal
            } else {
                e1 = E;  // Conserver le pixel central
            }
            
            // Règles pour le pixel inférieur gauche (e2)
            if (colorEqual(D, H, threshold) && !colorEqual(D, B, threshold) && !colorEqual(H, F, threshold)) {
                e2 = colorBlend(D, H);  // Mélange diagonal
            } else if (colorEqual(H, D, threshold) && !colorEqual(H, F, threshold) && !colorEqual(D, B, threshold)) {
                e2 = colorBlend(H, D);  // Mélange diagonal
            } else {
                e2 = E;  // Conserver le pixel central
            }
            
            // Règles pour le pixel inférieur droit (e3)
            if (colorEqual(F, H, threshold) && !colorEqual(F, B, threshold) && !colorEqual(H, D, threshold)) {
                e3 = colorBlend(F, H);  // Mélange diagonal
            } else if (colorEqual(H, F, threshold) && !colorEqual(H, D, threshold) && !colorEqual(F, B, threshold)) {
                e3 = colorBlend(H, F);  // Mélange diagonal
            } else {
                e3 = E;  // Conserver le pixel central
            }
            
            // Détection de coins supplémentaires avec les pixels diagonaux A, C, G, I
            if (colorEqual(E, A, threshold) && colorEqual(E, D, threshold) && colorEqual(E, B, threshold) && 
                !colorEqual(E, C, threshold) && !colorEqual(E, G, threshold)) {
                e0 = colorBlend(E, A);
            }
            
            if (colorEqual(E, C, threshold) && colorEqual(E, B, threshold) && colorEqual(E, F, threshold) && 
                !colorEqual(E, A, threshold) && !colorEqual(E, I, threshold)) {
                e1 = colorBlend(E, C);
            }
            
            if (colorEqual(E, G, threshold) && colorEqual(E, D, threshold) && colorEqual(E, H, threshold) && 
                !colorEqual(E, A, threshold) && !colorEqual(E, I, threshold)) {
                e2 = colorBlend(E, G);
            }
            
            if (colorEqual(E, I, threshold) && colorEqual(E, F, threshold) && colorEqual(E, H, threshold) && 
                !colorEqual(E, C, threshold) && !colorEqual(E, G, threshold)) {
                e3 = colorBlend(E, I);
            }
            
            // Écriture des 4 pixels dans le buffer de destination
            dst[(y*2) * dst_width + (x*2)] = e0;
            dst[(y*2) * dst_width + (x*2+1)] = e1;
            dst[(y*2+1) * dst_width + (x*2)] = e2;
            dst[(y*2+1) * dst_width + (x*2+1)] = e3;
        }
    }
}
void applyEagle2x(uint32_t* src, uint32_t* dst, int width, int height) {
    int dst_width = width * 2;
    
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            uint32_t A = (x > 0 && y > 0) ? src[(y-1) * width + (x-1)] : src[y * width + x];
            uint32_t B = (y > 0) ? src[(y-1) * width + x] : src[y * width + x];
            uint32_t C = (x < width-1 && y > 0) ? src[(y-1) * width + (x+1)] : src[y * width + x];
            uint32_t D = (x > 0) ? src[y * width + (x-1)] : src[y * width + x];
            uint32_t E = src[y * width + x];
            uint32_t F = (x < width-1) ? src[y * width + (x+1)] : src[y * width + x];
            uint32_t G = (x > 0 && y < height-1) ? src[(y+1) * width + (x-1)] : src[y * width + x];
            uint32_t H = (y < height-1) ? src[(y+1) * width + x] : src[y * width + x];
            uint32_t I = (x < width-1 && y < height-1) ? src[(y+1) * width + (x+1)] : src[y * width + x];
            
            // Eagle2x algorithm
            dst[(y*2) * dst_width + (x*2)] = (D == B && D != H && B != F) ? B : E;
            dst[(y*2) * dst_width + (x*2+1)] = (B == F && B != D && F != H) ? F : E;
            dst[(y*2+1) * dst_width + (x*2)] = (D == H && D != B && H != F) ? D : E;
            dst[(y*2+1) * dst_width + (x*2+1)] = (F == H && F != B && H != D) ? H : E;
        }
    }
}

RSVGA::RSVGA() {
    this->frameBuffer = new FrameBuffer(320,200);
    this->upscaled_framebuffer = (uint32_t *)calloc(640*400, sizeof(uint32_t));
}

RSVGA::~RSVGA() {
    if (this->frameBuffer != nullptr) {
        delete this->frameBuffer;
    }
    if (this->upscaled_framebuffer != nullptr) {
        free(this->upscaled_framebuffer);
    }
    free(this->left_side_buffer);
    free(this->right_side_buffer);
}

void RSVGA::init(int width, int height) {
    this->width = width;
    this->height = height;
    AssetManager &assets = AssetManager::instance();
    Config &config = Config::instance();
    this->upscale = config.getBool("Video", "super_eagle_2x", false);
    
    this->widescreen_ambilight = config.getBool("Video", "widescreen_ambilight", true);
    this->wide_screen = this->widescreen_ambilight;
    this->ambilight_sample_width = config.getInt("Video", "ambilight_sample_width", 12);
    
    RSPalette palette;
    TreEntry *entries = (TreEntry *)assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
    
    if (entries != nullptr) {
        palette.initFromFileRam(entries->data, entries->size);
    } else {
        FileData *f = assets.GetFileData("PALETTE.IFF");
        if  (f != nullptr) {
            palette.initFromFileData(f);
        }
    }
    
    this->palette = *palette.GetColorPalette();
    this->initTextures();
}

void RSVGA::initTextures() {
    glGenTextures(1, &this->textureID);
    glBindTexture(GL_TEXTURE_2D, this->textureID);

    glEnable(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);

    glBindTexture(GL_TEXTURE_2D, this->textureID);
    uint8_t *data = (uint8_t *)calloc(1, 320 * 200 * 4);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 320, 200, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
    free(data);

    glGenTextures(1, &sideTextureID);
    glBindTexture(GL_TEXTURE_2D, sideTextureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

void RSVGA::activate(void) {
    glColor4f(1, 0, 1, 0);
}

void RSVGA::setPalette(VGAPalette *newPalette) { this->palette = *newPalette; }

VGAPalette *RSVGA::getPalette(void) { return &palette; }


void RSVGA::fadeOut(int steps, int delayMs) {
    // Sauvegarde de l'état actuel de l'écran
    Texel originalData[320 * 200];
    memcpy(originalData, data, sizeof(data));
    
    // Facteur de réduction de luminosité pour chaque étape
    float fadeStep = 1.0f / steps;
    
    for (int step = 1; step <= steps; step++) {
        // Facteur d'assombrissement pour cette étape (de 1.0 à 0.0)
        float fadeFactor = 1.0f - (step * fadeStep);
        
        // Appliquer le facteur d'assombrissement à chaque pixel
        for (int i = 0; i < 320 * 200; i++) {
            // Préserver la transparence originale
            uint8_t alpha = originalData[i].a;
            
            // Assombrir progressivement les composantes RGB
            data[i].r = static_cast<uint8_t>(originalData[i].r * fadeFactor);
            data[i].g = static_cast<uint8_t>(originalData[i].g * fadeFactor);
            data[i].b = static_cast<uint8_t>(originalData[i].b * fadeFactor);
            data[i].a = alpha; // Conserver l'alpha d'origine
        }
        
        displayBuffer((uint32_t *)data, 320, 200);
        Screen->refresh();
        
        SDL_Event ev;
        Uint32 start = SDL_GetTicks();
        while (SDL_GetTicks() - start < (Uint32)delayMs) {
            while (SDL_PollEvent(&ev)) {
                if (ev.type == SDL_QUIT) {
                    start = SDL_GetTicks();
                    break;
                }
            }
            SDL_Delay(1);
        }
    }
    
    // S'assurer que l'écran est complètement noir à la fin
    for (int i = 0; i < 320 * 200; i++) {
        data[i].r = 0;
        data[i].g = 0;
        data[i].b = 0;
        // Conserver l'alpha d'origine
        data[i].a = originalData[i].a;
    }
    displayBuffer((uint32_t *)data, 320, 200);
}

void RSVGA::displayBuffer(uint32_t *buffer, int bufferWidth, int bufferHeight) {
    if (buffer == nullptr || bufferWidth <= 0 || bufferHeight <= 0) {
        return;
    }

    // Viewport central conservant le ratio 4:3.
    int gameWidth = (int)((float)this->height * (4.0f / 3.0f));

    // Si la fenêtre est plus étroite que le rendu 4:3,
    // on évite tout viewport négatif.
    if (gameWidth > this->width) {
        gameWidth = this->width;
    }

    int sideWidth = (this->width - gameWidth) / 2 ;
    int gameX = sideWidth;

    // Configuration de la projection logique.
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, bufferWidth, 0, bufferHeight, -10, 10);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    glEnable(GL_TEXTURE_2D);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);


    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    glBindTexture(GL_TEXTURE_2D, textureID);

    // La texture principale est téléversée une seule fois par frame.
    if (this->upscale) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA,
        bufferWidth,
        bufferHeight,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        buffer
    );

    // ---------------------------------------------------------
    // Bandes latérales rapides.
    //
    // On étire uniquement une petite portion des bords de la
    // texture centrale. GL_LINEAR adoucit automatiquement le
    // résultat. Aucun buffer CPU supplémentaire n'est utilisé.
    // ---------------------------------------------------------
    if (widescreen_ambilight && sideWidth > 0 && wide_screen) {
        int edgePixels = ambilight_sample_width;

        if (edgePixels < 1) {
            edgePixels = 1;
        }

        if (edgePixels > bufferWidth / 4) {
            edgePixels = bufferWidth / 4;
        }

        float edgeU = (float)edgePixels / (float)bufferWidth;

        float alpha = ambilight_intensity;

        if (alpha < 0.0f) {
            alpha = 0.0f;
        }

        if (alpha > 1.0f) {
            alpha = 1.0f;
        }

        // Les bandes utilisent le filtrage linéaire.
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

        // -----------------------------------------------------
        // Bande gauche.
        // On étire les premières colonnes de la texture.
        // -----------------------------------------------------
        glViewport(0, 0, sideWidth+1, this->height);

        glColor4f(1.0f, 1.0f, 1.0f, alpha);

        glBegin(GL_QUADS);
            glTexCoord2f(0.0f, 1.0f);
            glVertex2d(0, 0);

            glTexCoord2f(edgeU, 1.0f);
            glVertex2d(bufferWidth, 0);

            glTexCoord2f(edgeU, 0.0f);
            glVertex2d(bufferWidth, bufferHeight);

            glTexCoord2f(0.0f, 0.0f);
            glVertex2d(0, bufferHeight);
        glEnd();

        // -----------------------------------------------------
        // Bande droite.
        // On étire les dernières colonnes de la texture.
        // -----------------------------------------------------
        glViewport(gameX + gameWidth -1, 0, sideWidth, this->height);

        glColor4f(1.0f, 1.0f, 1.0f, alpha);

        glBegin(GL_QUADS);
            glTexCoord2f(1.0f - edgeU, 1.0f);
            glVertex2d(0, 0);

            glTexCoord2f(1.0f, 1.0f);
            glVertex2d(bufferWidth, 0);

            glTexCoord2f(1.0f, 0.0f);
            glVertex2d(bufferWidth, bufferHeight);

            glTexCoord2f(1.0f - edgeU, 0.0f);
            glVertex2d(0, bufferHeight);
        glEnd();
    }

    // La texture principale est téléversée une seule fois par frame.
    if (this->upscale) {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    } else {
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
    // ---------------------------------------------------------
    // Image centrale 4:3.
    // ---------------------------------------------------------
    glViewport(gameX, 0, gameWidth, this->height);

    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 1.0f);
        glVertex2d(0, 0);

        glTexCoord2f(1.0f, 1.0f);
        glVertex2d(bufferWidth, 0);

        glTexCoord2f(1.0f, 0.0f);
        glVertex2d(bufferWidth, bufferHeight);

        glTexCoord2f(0.0f, 0.0f);
        glVertex2d(0, bufferHeight);
    glEnd();

    if (this->left_side_image != nullptr) {
        this->displaySideImages(gameX, gameWidth);
    }

    // Restaurer un état OpenGL raisonnable.
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);

    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void RSVGA::setSideImages(FrameBuffer *left, FrameBuffer *right) {
    this->left_side_image = left;
    this->right_side_image = right;
    if (left == nullptr || (left->width == this->side_buffer_w && left->height == this->side_buffer_h)) {
        return;
    }
    this->side_buffer_w = left->width;
    this->side_buffer_h = left->height;
    size_t size = (size_t)this->side_buffer_w * this->side_buffer_h * sizeof(uint32_t);
    this->left_side_buffer = (uint32_t *)realloc(this->left_side_buffer, size);
    this->right_side_buffer = (uint32_t *)realloc(this->right_side_buffer, size);
}

void RSVGA::convertSideImages(const Texel *colors) {
    Texel *left = (Texel *)this->left_side_buffer;
    Texel *right = (Texel *)this->right_side_buffer;
    for (int i = 0; i < this->side_buffer_w * this->side_buffer_h; i++) {
        left[i] = colors[this->left_side_image->framebuffer[i]];
        right[i] = colors[this->right_side_image->framebuffer[i]];
    }
}

// Un pixel des images latérales a la taille d'un pixel de l'écran 320x200.
void RSVGA::displaySideImages(int gameX, int gameWidth) {
    int shownWidth = (int)lroundf((float)this->side_buffer_w * (float)gameWidth / 320.0f);
    int positions[2] = {
        gameX - shownWidth,
        gameX + gameWidth
    };
    uint32_t *buffers[2] = {
        this->left_side_buffer,
        this->right_side_buffer
    };
    glBindTexture(GL_TEXTURE_2D, sideTextureID);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, 1, 0, 1, -10, 10);
    glMatrixMode(GL_MODELVIEW);
    for (int side = 0; side < 2; side++) {
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, this->side_buffer_w, this->side_buffer_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, buffers[side]);
        glViewport(positions[side], 0, shownWidth, this->height);
        glBegin(GL_QUADS);
        glTexCoord2f(0.0f, 1.0f);
        glVertex2d(0, 0);
        glTexCoord2f(1.0f, 1.0f);
        glVertex2d(1, 0);
        glTexCoord2f(1.0f, 0.0f);
        glVertex2d(1, 1);
        glTexCoord2f(0.0f, 0.0f);
        glVertex2d(0, 1);
        glEnd();
    }
    glViewport(gameX, 0, gameWidth, this->height);
}

void RSVGA::vSync(void) {
    Texel *dst = data;
    this->ajusterContraste(contrastFactor);
    this->ajusterLuminosite(brightnessFactor);
    this->appliquerTeinte(tintR, tintG, tintB, tintIntensity);

    Texel lut[256];
    memcpy(lut, palette.colors, sizeof(lut));
    lut[255].a = 0;
    uint8_t *src = frameBuffer->framebuffer;
    for (size_t i = 0; i < 320 * 200; i++) {
        *dst++ = lut[src[i]];
    }
    if (this->left_side_image != nullptr) {
        this->convertSideImages(lut);
    }
    if (this->upscale) {
        applySuperEagle2x((uint32_t *)data, upscaled_framebuffer, 320, 200);
        displayBuffer(upscaled_framebuffer, 640, 400);
    } else {
        displayBuffer((uint32_t *)data, 320, 200);
    }
}

// Ajuster le contraste de la palette
void RSVGA::ajusterContraste(float facteur) {
    // Créer une copie de la palette originale pour préserver les couleurs d'origine
    VGAPalette paletteOriginale = *getPalette();
    
    // Valeur centrale pour le contraste (128 pour 8 bits par canal)
    const float valeurCentrale = 128.0f;
    
    // Pour chaque entrée dans la palette
    for (int i = 0; i < 256; i++) {
        Texel* couleur = palette.GetRGBColor(i);
        
        // Appliquer l'ajustement de contraste à chaque composante
        couleur->r = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, valeurCentrale + facteur * (paletteOriginale.GetRGBColor(i)->r - valeurCentrale)));
        couleur->g = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, valeurCentrale + facteur * (paletteOriginale.GetRGBColor(i)->g - valeurCentrale)));
        couleur->b = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, valeurCentrale + facteur * (paletteOriginale.GetRGBColor(i)->b - valeurCentrale)));
    }
}

// Ajuster la luminosité de la palette
void RSVGA::ajusterLuminosite(float facteur) {
    // Pour chaque entrée dans la palette
    for (int i = 0; i < 256; i++) {
        Texel* couleur = palette.GetRGBColor(i);
        
        // Appliquer l'ajustement de luminosité à chaque composante
        couleur->r = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, couleur->r * facteur));
        couleur->g = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, couleur->g * facteur));
        couleur->b = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, couleur->b * facteur));
    }
}

// Appliquer une teinte colorée à la palette
void RSVGA::appliquerTeinte(uint8_t r, uint8_t g, uint8_t b, float intensite) {
    // Pour chaque entrée dans la palette
    for (int i = 0; i < 256; i++) {
        Texel* couleur = palette.GetRGBColor(i);
        
        // Calculer la luminosité moyenne du pixel (niveau de gris)
        float luminosite = (couleur->r + couleur->g + couleur->b) / 3.0f;
        
        // Mélanger la couleur originale avec la teinte selon l'intensité
        couleur->r = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, couleur->r * (1.0f - intensite) + r * intensite * luminosite / 255.0f));
        couleur->g = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, couleur->g * (1.0f - intensite) + g * intensite * luminosite / 255.0f));
        couleur->b = (uint8_t)(std::min)(255.0f, (std::max)(0.0f, couleur->b * (1.0f - intensite) + b * intensite * luminosite / 255.0f));
    }
}

// Redistribuer les couleurs en utilisant une égalisation d'histogramme
void RSVGA::redistributionCouleurs() {
    // Calculer l'histogramme pour chaque canal
    int histR[256] = {0}, histG[256] = {0}, histB[256] = {0};
    
    // Compter les occurrences de chaque valeur
    for (int i = 0; i < 256; i++) {
        Texel* couleur = palette.GetRGBColor(i);
        histR[couleur->r]++;
        histG[couleur->g]++;
        histB[couleur->b]++;
    }
    
    // Calculer les histogrammes cumulatifs
    int cumulR[256] = {0}, cumulG[256] = {0}, cumulB[256] = {0};
    
    cumulR[0] = histR[0];
    cumulG[0] = histG[0];
    cumulB[0] = histB[0];
    
    for (int i = 1; i < 256; i++) {
        cumulR[i] = cumulR[i-1] + histR[i];
        cumulG[i] = cumulG[i-1] + histG[i];
        cumulB[i] = cumulB[i-1] + histB[i];
    }
    
    // Normalisation et application
    float facteurNormalisation = 255.0f / 256.0f;  // Pour éviter la valeur 256
    
    for (int i = 0; i < 256; i++) {
        Texel* couleur = palette.GetRGBColor(i);
        
        // Appliquer l'égalisation d'histogramme
        couleur->r = (uint8_t)(facteurNormalisation * cumulR[couleur->r]);
        couleur->g = (uint8_t)(facteurNormalisation * cumulG[couleur->g]);
        couleur->b = (uint8_t)(facteurNormalisation * cumulB[couleur->b]);
    }
}

// Rétablir la palette d'origine
void RSVGA::restaurerPalette() {
    AssetManager &assets = AssetManager::instance();

    RSPalette palette;
    FileData *f = assets.GetFileData("PALETTE.IFF");
    if (f == nullptr) {
        TreEntry *entries = (TreEntry *)assets.GetEntryByName("..\\..\\DATA\\PALETTE\\PALETTE.IFF");
        palette.initFromFileRam(entries->data, entries->size);
    } else {
        palette.initFromFileData(f);
    }
    
    this->palette = *palette.GetColorPalette();
}

// Interpoler entre deux palettes
void RSVGA::interpolerPalettes(VGAPalette* palette1, VGAPalette* palette2, float facteur) {
    // S'assurer que le facteur est dans la plage [0,1]
    facteur = (std::min)(1.0f, (std::max)(0.0f, facteur));
    
    // Pour chaque entrée dans la palette
    for (int i = 0; i < 256; i++) {
        Texel* couleur = this->palette.GetRGBColor(i);
        Texel* c1 = palette1->GetRGBColor(i);
        Texel* c2 = palette2->GetRGBColor(i);
        
        // Interpolation linéaire entre les deux couleurs
        couleur->r = (uint8_t)(c1->r * (1.0f - facteur) + c2->r * facteur);
        couleur->g = (uint8_t)(c1->g * (1.0f - facteur) + c2->g * facteur);
        couleur->b = (uint8_t)(c1->b * (1.0f - facteur) + c2->b * facteur);
        couleur->a = (uint8_t)(c1->a * (1.0f - facteur) + c2->a * facteur);
    }
}