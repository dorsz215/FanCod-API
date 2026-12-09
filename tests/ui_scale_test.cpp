#include "fancod/ui_scale.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {

void requireScale(float width, float height, float expected, std::string_view message) {
    auto const actual = fancod::runtime::uiScaleFor(width, height);
    if (std::abs(actual - expected) > 0.001f) {
        throw std::runtime_error(std::string(message));
    }
}

} // namespace

int main() {
    try {
        requireScale(640.f, 360.f, 1.f, "reference canvas should use full scale");
        requireScale(480.f, 320.f, 0.75f, "narrow canvas should scale to its width");
        requireScale(320.f, 180.f, 0.5f, "small canvas should respect the minimum scale");
        requireScale(960.f, 360.f, 1.f, "wider canvas should not scale controls up");
    }
    catch (std::exception const& error) {
        std::cerr << "UI scale tests failed: " << error.what() << '\n';
        return 1;
    }
    std::cout << "UI scale tests passed\n";
}
