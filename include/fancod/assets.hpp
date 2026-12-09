#pragma once

#include <Geode/Result.hpp>
#include <Geode/cocos/include/cocos2d.h>
#include <asp/fs/Path.hpp>

namespace fancod::runtime {

geode::Result<cocos2d::CCSprite*> loadPngSprite(asp::fs::PathView path);

} // namespace fancod::runtime
