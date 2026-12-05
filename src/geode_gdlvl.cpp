#include "fancod/geode_gdlvl.hpp"

#include <Geode/cocos/support/zip_support/ZipUtils.h>
#include <Geode/utils/base64.hpp>
#include <Geode/utils/file.hpp>

#include <exception>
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

    auto payload = cocos2d::ZipUtils::decompressString(binary.unwrap(), false, 0);
    if (payload.empty()) {
        throw std::runtime_error("gzip decompression returned an empty payload");
    }
    return payload;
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
