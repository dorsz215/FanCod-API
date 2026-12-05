#include "fancod/geode_gdlvl.hpp"

#include <Geode/cocos/support/zip_support/ZipUtils.h>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>

#include <exception>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>

namespace fancod::runtime {
namespace {

std::string decodeBase64Gzip(std::string_view encoded) {
    auto binary = geode::utils::base64::decodeString(
        encoded,
        geode::utils::base64::Base64Variant::Url
    );
    if (!binary) {
        throw std::runtime_error("invalid base64url data");
    }

    auto compressed = binary.unwrap();
    if (compressed.size() > std::numeric_limits<unsigned int>::max()) {
        throw std::runtime_error("compressed level payload is too large");
    }

    unsigned char* output = nullptr;
    auto const outputSize = cocos2d::ZipUtils::ccInflateMemory(
        reinterpret_cast<unsigned char*>(compressed.data()),
        static_cast<unsigned int>(compressed.size()),
        &output
    );
    std::unique_ptr<unsigned char[]> decompressed(output);
    if (outputSize <= 0 || !decompressed) {
        throw std::runtime_error("gzip decompression failed");
    }

    return std::string(
        reinterpret_cast<char const*>(decompressed.get()),
        static_cast<std::size_t>(outputSize)
    );
}

} // namespace

geode::Result<gdlvl::Level> loadGdlvl(asp::fs::PathView path) {
    GEODE_UNWRAP_INTO(auto fileText, geode::utils::file::readString(path));
    try {
        return geode::Ok(gdlvl::load(fileText, decodeBase64Gzip));
    }
    catch (std::exception const& error) {
        return geode::Err(error.what());
    }
}

geode::Result<GJGameLevel*> createPlayableLevel(gdlvl::Level const& level) {
    if (level.encodedLevelData.empty()) {
        return geode::Err("level data is empty");
    }
    auto gameLevel = GJGameLevel::create();
    if (!gameLevel) {
        return geode::Err("Geometry Dash could not create a level object");
    }
    gameLevel->m_levelName = level.name;
    gameLevel->m_levelString = level.encodedLevelData;
    return geode::Ok(gameLevel);
}

} // namespace fancod::runtime
