#pragma once

#include <vector>
#include <cstdint>

// Procedural texture generation. Everything here is created at runtime from
// pure algorithms (hash random, value noise, stripes, grids) — no image files.
namespace TextureGen {

using Image = std::vector<unsigned char>; // tightly packed RGB888

// Yellow, faintly stained "backrooms" wallpaper with a two-tone vertical stripe.
Image wallpaper(int w, int h);

// Damp, mottled brown office carpet (value noise + moisture blotches).
Image carpet(int w, int h);

// Off-white suspended ceiling with tile grid lines, panel bevel and light wear.
Image ceiling(int w, int h);

} // namespace TextureGen
