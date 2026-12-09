#pragma once

#include "fancod/gdlvl.hpp"

#include <Geode/Result.hpp>
#include <Geode/binding/GJGameLevel.hpp>
#include <asp/fs/Path.hpp>

namespace fancod::runtime {

geode::Result<gdlvl::Level> loadGdlvl(asp::fs::PathView path);
geode::Result<GJGameLevel*> createPlayableLevel(gdlvl::Level const& level);

} // namespace fancod::runtime
