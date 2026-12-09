#pragma once

#include "fancod/level_catalog.hpp"

#include <Geode/cocos/include/cocos2d.h>

#include <cstddef>
#include <string>
#include <vector>

namespace fancod::runtime {

struct MenuTheme {
    cocos2d::ccColor4B background{16, 23, 39, 255};
    cocos2d::ccColor3B accent{79, 195, 247};
};

class LevelMenu final : public cocos2d::CCLayer {
public:
    static cocos2d::CCScene* scene(MenuTheme theme = {});

    bool init(MenuTheme theme);
    void onItem(cocos2d::CCObject* sender);

private:
    void buildPage();
    void showError(std::string const& message);

    MenuTheme m_theme;
    std::vector<LevelEntry> m_levels;
    std::string m_loadError;
    std::string m_mapName;
    bool m_worldMode = false;
    unsigned m_pageCount = 1;
    cocos2d::CCMenu* m_entriesMenu = nullptr;
    std::size_t m_mapPage = 0;
    std::size_t m_page = 0;
    float m_uiScale = 1.f;
};

} // namespace fancod::runtime
