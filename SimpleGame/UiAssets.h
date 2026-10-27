#pragma once
#include "UiAssets.generated.h"
#include "PrototypeRenderer.h"
#include <cmath>

// Source manifests are resolved offline. Runtime uses the existing executable-relative WIC/cache path.
namespace UiAssets
{
inline bool Draw(PrototypeRenderer &renderer, Asset asset, float x, float y, float width, float height,
                 float scale = 1.f, Color tint = {1, 1, 1, 1})
{
    const auto &image = Get(asset);
    if (!*image.path)
        return false;
    if (image.border > 0)
        return renderer.UiNineSlice(image.path, x, y, width, height, image.border * scale, image.sourceBorder, tint);
    return renderer.UiImage(image.path, x, y, width, height, tint, 1.f, image.skin);
}

inline void Bar(PrototypeRenderer &renderer, Asset fill, float x, float y, float width, float height,
                float ratio, float scale = 1.f, Color tint = {1, 1, 1, 1}, float recent = -1.f)
{
    if (width <= 0 || height <= 0 || !std::isfinite(width) || !std::isfinite(height))
        return;
    ratio = std::isfinite(ratio) ? (std::clamp)(ratio, 0.f, 1.f) : 0.f;
    if (!Draw(renderer, Asset::ui_resource_bar_frame, x, y, width, height, scale))
        renderer.Rect(x, y, width, height, {.07f, .07f, .075f, 1});
    const float inset = (std::min)(3.f * scale, (std::min)(width,height) * .22f);
    const auto &image = Get(fill);
    if (std::isfinite(recent) && recent > ratio)
        renderer.UiImage(image.path, x + inset, y + inset, width - 2*inset, height - 2*inset,
                         {1,.7f,.4f,.5f}, (std::clamp)(recent,ratio,1.f), true);
    // Clip width AND U coordinate: low resources reveal a shorter part of the same texture.
    if (!renderer.UiImage(image.path, x + inset, y + inset, width - 2*inset, height - 2*inset,
                          tint, ratio, true))
        renderer.Rect(x + inset, y + inset, (width - 2*inset)*ratio, height - 2*inset, {.6f,.24f,.16f,1});
}
}
