// The shadow the game's art paints on the ground beside a thing: patches of one flat dark grey in the
// thing's own picture. The 3D view looks for it itself, to throw its shadow with the body alone
// (view3d.cpp); with dynamic shadows the 2D view draws the picture without it, by the finished masks of
// video_shadows.nxs (noxcore/video/shadow_pack.hpp, SpriteCache::withoutShadow).
#pragma once

#include "noxcore/video/shadow_pack.hpp"
#include "noxcore/video/shadows/painted_shadow.hpp"

#include <SDL3/SDL.h>

#include <cstdint>
#include <span>
#include <vector>

namespace noxsdl {

struct BakedShadow {
    std::vector<std::uint8_t> mask; ///< one byte a pixel of the original: 1 shadow
    int width = 0, height = 0;
    SDL_Rect body{0, 0, 0, 0}; ///< the bounds of its solid pixels but the shadow's
    bool any = false;
};

/// Looks for it in an original's pixels (width x height RGBA, straight alpha).
BakedShadow findBakedShadow(std::span<const std::uint8_t> rgba, int width, int height);

using nox::shadows::PictureCrop;
/// Takes a picture's painted shadow out of it (paintedShadowIn): the picture the mask is for, or an upscaled one
/// of that, or of the part of it that `crop` says (`material`: the picture's own material bytes, or empty).
/// Which pixels it took, a byte each.
std::vector<std::uint8_t> erasePaintedShadow(std::vector<std::uint8_t>& rgba, std::span<const std::uint8_t> material, int width, int height,
                                            const nox::video::ShadowMask& shadow, const PictureCrop& crop = {});

/// A picture without its painted shadow is an image of its own (SpriteCache): its number is the
/// original's with this added, which is more than any other image's.
inline constexpr std::int32_t kWithoutShadow = 0x40000000;
/// The picture an image number stands for, with or without its painted shadow.
/// A picture of its painted shadow alone, the rest clear: its number is the original's with this added.
inline constexpr std::int32_t kOnlyShadow = 0x20000000;
/// A copy of a picture split from its painted shadow: without it, or of it alone.
constexpr bool shadowCopy(std::int32_t index) { return index >= kOnlyShadow; }
/// The picture an image number stands for: the original of a copy split from its shadow.
constexpr std::int32_t originalImage(std::int32_t index)
{
    return index >= kWithoutShadow ? index - kWithoutShadow : index >= kOnlyShadow ? index - kOnlyShadow : index;
}

/// The shadow painted into a picture, found by its colour where there's no mask of it (no video_shadows.nxs):
/// the pixels of the shadow's colour (8, 8, 8) that take no material colour. A byte a pixel, 1 the shadow's.
std::vector<std::uint8_t> shadowByColour(std::span<const std::uint8_t> rgba, std::span<const std::uint8_t> material, int width,
                                         int height);
/// Keeps a picture's painted shadow alone, by the mask (paintedShadowIn): the other pixels made clear.
/// Which pixels it kept, a byte each.
std::vector<std::uint8_t> keepOnlyPaintedShadow(std::vector<std::uint8_t>& rgba, std::span<const std::uint8_t> material, int width,
                                               int height, const nox::video::ShadowMask& shadow, const PictureCrop& crop = {});

} // namespace noxsdl
