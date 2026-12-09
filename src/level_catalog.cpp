#include "fancod/level_catalog.hpp"

#include "fancod/geode_gdlvl.hpp"

#include <Geode/utils/file.hpp>

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <string>
#include <vector>

namespace fancod::runtime {
namespace {

bool isGdlvl(asp::fs::Path const& path) {
    auto extension = std::filesystem::path(path.string()).extension().string();
    std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return extension == ".gdlvl";
}

} // namespace

geode::Result<std::vector<LevelEntry>> LevelCatalog::loadDirectory(asp::fs::PathView directory) {
    GEODE_UNWRAP(geode::utils::file::createDirectoryAll(directory));
    GEODE_UNWRAP_INTO(auto files, geode::utils::file::readDirectory(directory));
    std::sort(files.begin(), files.end(), [](auto const& left, auto const& right) {
        return left.string() < right.string();
    });

    std::vector<LevelEntry> entries;
    for (auto const& path : files) {
        if (!isGdlvl(path)) continue;
        GEODE_UNWRAP_INTO(auto level, loadGdlvl(path));
        entries.push_back({path, std::move(level)});
    }
    return geode::Ok(std::move(entries));
}

} // namespace fancod::runtime
