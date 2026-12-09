#pragma once

#include <Geode/Result.hpp>
#include <Geode/cocos/include/cocos2d.h>
#include <asp/fs/Path.hpp>

#include <map>
#include <string>
#include <string_view>

namespace fancod::runtime {

struct IconDefinition {
    std::string id;
    std::string name;
    asp::fs::Path texture;
};

class IconRegistry {
public:
    geode::Result<> registerIcon(IconDefinition definition);
    IconDefinition const* find(std::string_view id) const;
    geode::Result<cocos2d::CCSprite*> createSprite(std::string_view id) const;
    std::map<std::string, IconDefinition> const& icons() const;

private:
    std::map<std::string, IconDefinition> m_icons;
};

} // namespace fancod::runtime
