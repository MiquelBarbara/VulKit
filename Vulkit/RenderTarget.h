#pragma once
#include "Texture.h"
#include <optional>

struct RenderTarget {
    Texture depth;
    std::optional<Texture> multisampledColor;
};
