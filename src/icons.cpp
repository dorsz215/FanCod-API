#include "fancod/icons.hpp"

#include "fancod/assets.hpp"

#include <cctype>
#include <filesystem>
#include <string>
#include <utility>

namespace fancod::runtime {

geode::Result<> IconRegistry::registerIcon(IconDefinition definition) {
    if (definition.id.empty() || definition.id.size() > 80) {
        return geode::Err("icon ID must contain between 1 and 80 characters");
    }
    if (definition.name.empty()) {
        return geode::Err("icon display name cannot be empty");
    }
    auto extension = std::filesystem::path(definition.texture.string()).extension().string();
    for (auto& ch : extension) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    if (extension != ".png") {
        return geode::Err("custom icon texture must be a PNG file");
    }
    if (m_icons.contains(definition.id)) {
        return geode::Err("an icon with this ID is already registered");
    }
    m_icons.emplace(definition.id, std::move(definition));
    return geode::Ok();
}

IconDefinition const* IconRegistry::find(std::string_view id) const {
    auto const found = m_icons.find(std::string(id));
    return found == m_icons.end() ? nullptr : &found->second;
}

geode::Result<cocos2d::CCSprite*> IconRegistry::createSprite(std::string_view id) const {
    auto const* icon = find(id);
    if (!icon) {
        return geode::Err("unknown custom icon ID: " + std::string(id));
    }
    return loadPngSprite(icon->texture);
}

std::map<std::string, IconDefinition> const& IconRegistry::icons() const {
    return m_icons;
}

} // namespace fancod::runtime
