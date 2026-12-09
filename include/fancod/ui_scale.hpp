#pragma once

#include <algorithm>

namespace fancod::runtime {

inline float uiScaleFor(float width, float height) {
    return std::clamp(std::min(width / 640.f, height / 360.f), 0.5f, 1.f);
}

} // namespace fancod::runtime
