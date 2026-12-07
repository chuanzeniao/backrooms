#include "TextureGen.h"

#include <cmath>
#include <cstdint>
#include <algorithm>

namespace {

// ---- deterministic hash / value noise (no external images, no libraries) ----
uint32_t hash2(int x, int y)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return h;
}

float hash01(int x, int y)
{
    return (float)(hash2(x, y) & 0xFFFFFFu) / 16777215.0f;
}

float smoothstep01(float t) { return t * t * (3.0f - 2.0f * t); }

float valueNoise(float x, float y)
{
    int xi = (int)std::floor(x), yi = (int)std::floor(y);
    float xf = x - xi, yf = y - yi;
    float u = smoothstep01(xf), v = smoothstep01(yf);
    float a = hash01(xi, yi);
    float b = hash01(xi + 1, yi);
    float c = hash01(xi, yi + 1);
    float d = hash01(xi + 1, yi + 1);
    return a + (b - a) * u + (c - a) * v + (a - b - c + d) * u * v;
}

float fbm(float x, float y, int octaves)
{
    float sum = 0.0f, amp = 0.5f, freq = 1.0f;
    for (int i = 0; i < octaves; ++i) {
        sum += amp * valueNoise(x * freq, y * freq);
        amp *= 0.5f;
        freq *= 2.0f;
    }
    return sum; // roughly 0..1
}

void setPixel(TextureGen::Image& img, int w, int x, int y, float r, float g, float b)
{
    int idx = (y * w + x) * 3;
    img[idx + 0] = (unsigned char)std::clamp((int)(r * 255.0f), 0, 255);
    img[idx + 1] = (unsigned char)std::clamp((int)(g * 255.0f), 0, 255);
    img[idx + 2] = (unsigned char)std::clamp((int)(b * 255.0f), 0, 255);
}

} // namespace

namespace TextureGen {

Image wallpaper(int w, int h)
{
    Image img((size_t)w * h * 3);

    // classic mono-yellow backrooms palette (two tones)
    const float baseA[3] = { 0.86f, 0.78f, 0.53f };
    const float baseB[3] = { 0.78f, 0.70f, 0.47f };

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            // vertical two-tone stripes
            float stripe = ((x / 24) % 2 == 0) ? 0.0f : 1.0f;
            float r = baseA[0] + (baseB[0] - baseA[0]) * stripe;
            float g = baseA[1] + (baseB[1] - baseA[1]) * stripe;
            float b = baseA[2] + (baseB[2] - baseA[2]) * stripe;

            // low-frequency grime / staining
            float grime = fbm(x * 0.05f, y * 0.05f, 3);
            r *= 0.92f + 0.16f * grime;
            g *= 0.92f + 0.16f * grime;
            b *= 0.92f + 0.16f * grime;

            // a few darker damp blotches near the bottom (moisture)
            float damp = fbm(x * 0.09f, y * 0.03f, 3);
            if (damp > 0.62f && y > h * 0.45f) {
                float k = (damp - 0.62f) * 1.6f;
                r *= 1.0f - 0.30f * k;
                g *= 1.0f - 0.30f * k;
                b *= 1.0f - 0.26f * k;
            }

            setPixel(img, w, x, y, r, g, b);
        }
    }
    return img;
}

Image carpet(int w, int h)
{
    Image img((size_t)w * h * 3);

    const float base[3] = { 0.30f, 0.23f, 0.17f }; // damp brown

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            // fine mottled carpet fiber noise
            float n = fbm(x * 0.15f, y * 0.15f, 4);
            float r = base[0] * (0.55f + 0.9f * n);
            float g = base[1] * (0.55f + 0.9f * n);
            float b = base[2] * (0.55f + 0.9f * n);

            // larger darker moisture stains
            float stain = fbm(x * 0.025f + 5.0f, y * 0.025f + 3.0f, 3);
            if (stain > 0.58f) {
                float k = (stain - 0.58f) * 2.2f;
                r *= 1.0f - 0.55f * k;
                g *= 1.0f - 0.55f * k;
                b *= 1.0f - 0.45f * k;
            }

            setPixel(img, w, x, y, r, g, b);
        }
    }
    return img;
}

Image ceiling(int w, int h)
{
    Image img((size_t)w * h * 3);

    const float tile = 64.0f;               // size of one ceiling panel (pixels)
    const float base[3] = { 0.82f, 0.81f, 0.76f };

    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            float r = base[0], g = base[1], b = base[2];

            // tile grid lines (dark seams)
            float gx = std::fmod((float)x, tile);
            float gy = std::fmod((float)y, tile);
            float line = 4.0f;
            if (gx < line || gx > tile - line || gy < line || gy > tile - line) {
                r *= 0.55f; g *= 0.55f; b *= 0.55f;
            } else {
                // subtle panel bevel + per-panel tone variation
                float n = hash01(x / 64, y / 64) * 0.08f;
                r *= 0.95f + n; g *= 0.95f + n; b *= 0.95f + n;
            }

            // faint wear / water stain
            float wear = fbm(x * 0.03f, y * 0.03f, 2);
            r *= 0.94f + 0.12f * wear;
            g *= 0.94f + 0.12f * wear;
            b *= 0.94f + 0.12f * wear;

            setPixel(img, w, x, y, r, g, b);
        }
    }
    return img;
}

} // namespace TextureGen
