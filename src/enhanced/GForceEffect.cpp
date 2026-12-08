#include "GForceEffect.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace enhanced {
namespace {

// the tunnel vision as an image over the window: the width of its image, its height from the aspect
const int TUNNEL_WIDTH = 192;

float clamp01(float v) {
    return (std::min)(1.0f, (std::max)(0.0f, v));
}

}  // namespace

void GForceEffect::configure(float newThreshold, float newStrength) {
    this->threshold = (std::min)(9.0f, (std::max)(2.0f, newThreshold));
    this->strength = (std::min)(2.0f, (std::max)(0.0f, newStrength));
}

void GForceEffect::update(float gLoad, bool active) {
    const float now = effectTime();
    float dt = this->lastTime < 0.0f ? 0.0f : now - this->lastTime;
    this->lastTime = now;
    dt = (std::min)(0.1f, (std::max)(0.0f, dt));

    if (!active) {
        this->smoothedG = 1.0f;
        this->tunnel = 0.0f;
        this->grey = 0.0f;
        this->black = 0.0f;
        this->red = 0.0f;
        return;
    }
    float g = gLoad;
    if (!(g > -20.0f && g < 20.0f)) {
        g = 1.0f;  // NaN / garbage guard
    }
    // testing aid: NEOSC_GTEST=9 forces a G load, no need to pull hard
    if (const char *forced = getenv("NEOSC_GTEST")) {
        g = (float)atof(forced);
    }
    // the body reacts slowly: onset ~1.2 s, recovery ~0.7 s
    const float tau = g > this->smoothedG ? 1.2f : 0.7f;
    this->smoothedG += (g - this->smoothedG) * (1.0f - expf(-dt / tau));

    const float over = this->smoothedG - this->threshold;
    float t = clamp01(over / 4.0f);
    const float gr = clamp01((over - 1.0f) / 3.0f);
    const float bl = clamp01((over - 3.0f) / 2.5f) * 0.65f;  // full blackout only well above the grey-out
    const float rd = clamp01((-this->smoothedG - 1.0f) / 2.5f);
    t = (std::max)(t, rd * 0.5f);
    this->tunnel = clamp01(t * this->strength);
    this->grey = clamp01(gr * this->strength);
    this->black = clamp01(bl * this->strength);
    this->red = clamp01(rd * this->strength);
}

// a layer of one color over the whole window
void GForceEffect::flat(ScreenImage &layer, r4::raster::Surface &image, uint32_t color, float alpha, int w, int h) {
    if (alpha < 0.002f) {
        return;
    }
    if (image.width() != 1) {
        image = r4::raster::Surface(1, 1, r4::raster::Format::RGBA8);
        image.clear(color);
    }
    layer.show(image, 0, 0, w, h, (std::min)(1.0f, alpha));
}

void GForceEffect::draw() {
    if (this->tunnel < 0.002f && this->grey < 0.002f && this->black < 0.002f && this->red < 0.002f) {
        return;
    }
    const int w = ScreenImage::screenWidth();
    const int h = ScreenImage::screenHeight();
    if (w <= 0 || h <= 0) {
        return;
    }
    const float aspect = (float)w / (float)h;
    // grey-out and red-out: the colours drain towards grey, or towards dark red at negative G
    const float tx = powf(this->tunnel, 0.6f);
    this->flat(this->greyLayer, this->greyImage, r4::raster::rgba(107, 107, 107), (std::min)(1.0f, this->grey * 0.85f + tx * 0.30f), w, h);
    this->flat(this->redLayer, this->redImage, r4::raster::rgba(153, 8, 5), this->red * 0.65f, w, h);
    // tunnel vision: a dark ring that closes towards the centre (distance in units of the half screen height)
    if (this->tunnel > 0.002f) {
        const float edge = 1.35f + (0.30f - 1.35f) * tx;
        const float strengthAlpha = (std::min)(1.0f, tx * 1.6f + this->red * 0.6f);
        const int th = (std::max)(1, (int)std::lround(TUNNEL_WIDTH / aspect));
        if (this->tunnelImage.width() != TUNNEL_WIDTH || this->tunnelImage.height() != th) {
            this->tunnelImage = r4::raster::Surface(TUNNEL_WIDTH, th, r4::raster::Format::RGBA8);
        }
        uint32_t *px = (uint32_t *)this->tunnelImage.pixels();
        for (int y = 0; y < th; y++) {
            const float v = ((float)y + 0.5f) / (float)th * 2.0f - 1.0f;
            for (int x = 0; x < TUNNEL_WIDTH; x++) {
                const float u = (((float)x + 0.5f) / (float)TUNNEL_WIDTH * 2.0f - 1.0f) * aspect;
                const float a = smooth(edge - 0.45f, edge + 0.15f, sqrtf(u * u + v * v)) * strengthAlpha;
                px[y * TUNNEL_WIDTH + x] = r4::raster::rgba(0, 0, 0, (uint8_t)(clamp01(a) * 255.0f + 0.5f));
            }
        }
        this->tunnelImage.touch();
        this->tunnelLayer.show(this->tunnelImage, 0, 0, w, h, 1.0f, true);
    }
    // blackout over the whole picture
    this->flat(this->blackLayer, this->blackImage, r4::raster::rgba(0, 0, 0), this->black, w, h);
}

}  // namespace enhanced
