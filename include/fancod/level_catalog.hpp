#pragma once

#include "fancod/gdlvl.hpp"

#include <Geode/Result.hpp>
#include <asp/fs/Path.hpp>

#include <string>
#include <vector>

namespace fancod::runtime {

struct LevelEntry {
    asp::fs::Path path;
    gdlvl::Level level;
    std::string difficulty = "Normal";
    unsigned stars = 1;
    unsigned page = 1;
};

class LevelCatalog {
public:
    static geode::Result<std::vector<LevelEntry>> loadDirectory(asp::fs::PathView directory);
};

} // namespace fancod::runtime
