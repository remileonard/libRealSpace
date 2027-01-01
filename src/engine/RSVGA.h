#pragma once
#ifdef _WIN32
#include <Windows.h>
#endif
#ifndef __APPLE__
    #include <GL/gl.h>
#else
    #define GL_SILENCE_DEPRECATION
    #include <OpenGL/gl.h>
#endif

#include "../realspace/AssetManager.h"
#include "../realspace/RLEShape.h"
#include "../realspace/RSFont.h"
#include "RSScreen.h"
#include "Texture.h"
#include "FrameBuffer.h"

#define sgn(x) ((x<0)?-1:((x>0)?1:0))

struct VGAPalette;

class RSVGA{
protected:
    int width;
    int height;
    VGAPalette palette;
    FrameBuffer* frameBuffer;
    uint32_t *upscaled_framebuffer{nullptr};
    uint32_t textureID;
    Texel data[320 * 200];
    inline static std::unique_ptr<RSVGA> s_instance{};
    virtual void displayBuffer(uint32_t* buffer, int width, int height);
    virtual void initTextures();
    RSScreen *Screen = &RSScreen::instance();

    // --- Widescreen Ambilight ---
    uint32_t sideTextureID{0};
    uint32_t *left_side_buffer{nullptr};
    uint32_t *right_side_buffer{nullptr};
    int side_buffer_w{0};
    int side_buffer_h{0};
    // --- Images posées à gauche et à droite de l'écran 320x200 ---
    FrameBuffer *left_side_image{nullptr};
    FrameBuffer *right_side_image{nullptr};
    void convertSideImages(const Texel *colors);
    virtual void displaySideImages(int gameX, int gameWidth);

public:
    bool upscale{false};
    bool wide_screen{false};
    // toggle ambilight widescreen fill
    bool widescreen_ambilight{true};
    // largeur d'échantillonnage sur les bords source (en px)
    int ambilight_sample_width{12};
    // rayon du flou horizontal
    int ambilight_blur_radius{4};
    // assombrissement des bandes (0.0 = noir, 1.0 = pleine intensité)
    float ambilight_intensity{0.55f};

    static RSVGA& getInstance() {
        if (!RSVGA::hasInstance()) {
            RSVGA::setInstance(std::make_unique<RSVGA>());
        }
        RSVGA& instance = RSVGA::instance();
        return instance;
    };
    static RSVGA& instance() {
        return *s_instance;
    }
    static void setInstance(std::unique_ptr<RSVGA> inst) {
        s_instance = std::move(inst);
    }
    static bool hasInstance() { return (bool)s_instance; }

    RSVGA();
    virtual ~RSVGA();
    virtual void init(int width, int height);
    virtual void activate(void);
    void setPalette(VGAPalette* newPalette);
    VGAPalette* getPalette(void);
    void vSync(void);
    // images de même taille, en couleurs de palette (255 = transparent), affichées par vSync ; nullptr pour les retirer
    void setSideImages(FrameBuffer *left, FrameBuffer *right);
    void fadeOut(int steps = 10, int delayMs = 50);
    FrameBuffer* getFrameBuffer(void){ return frameBuffer;};

    void ajusterContraste(float facteur);
    void ajusterLuminosite(float facteur);
    void appliquerTeinte(uint8_t r, uint8_t g, uint8_t b, float intensite);
    void redistributionCouleurs();
    void restaurerPalette();
    void interpolerPalettes(VGAPalette* palette1, VGAPalette* palette2, float facteur);

    float contrastFactor = 1.0f;
    float brightnessFactor = 1.0f;
    uint8_t tintR = 0;
    uint8_t tintG = 0;
    uint8_t tintB = 0;
    float tintIntensity = 0.0f;
};