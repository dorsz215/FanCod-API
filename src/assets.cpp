#include "fancod/assets.hpp"

#include <filesystem>
#include <cctype>
#include <string>

namespace fancod::runtime {

geode::Result<cocos2d::CCSprite*> loadPngSprite(asp::fs::PathView path) {
    auto const nativePath = std::filesystem::path(path.string());
    auto extension = nativePath.extension().string();
    for (auto& ch : extension) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    if (extension != ".png") {
        return geode::Err("logo and icon assets must be PNG files");
    }

    auto sprite = cocos2d::CCSprite::create(nativePath.string().c_str());
    if (!sprite) {
        return geode::Err("Geometry Dash could not load the PNG asset: " + nativePath.string());
    }
    return geode::Ok(sprite);
}

} // namespace fancod::runtime
