#include "fancod/level_menu.hpp"

#include "fancod/level_catalog.hpp"
#include "fancod/geode_gdlvl.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace fancod::runtime {
namespace {

constexpr std::size_t LEVELS_PER_PAGE = 8;
constexpr int BACK_TAG = -1;
constexpr int PREVIOUS_TAG = -2;
constexpr int NEXT_TAG = -3;

cocos2d::CCMenuItemLabel* makeItem(
    std::string const& title,
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler callback,
    cocos2d::ccColor3B color
) {
    auto label = cocos2d::CCLabelBMFont::create(title.c_str(), "bigFont.fnt");
    if (!label) return nullptr;
    label->setColor(color);
    label->setScale(0.45f);
    return CCMenuItemSpriteExtra::create(label, target, callback);
}

} // namespace

cocos2d::CCScene* LevelMenu::scene(MenuTheme theme) {
    auto scene = cocos2d::CCScene::create();
    auto layer = new LevelMenu();
    if (!scene || !layer || !layer->init(theme)) {
        CC_SAFE_DELETE(layer);
        return nullptr;
    }
    layer->autorelease();
    scene->addChild(layer);
    return scene;
}

bool LevelMenu::init(MenuTheme theme) {
    if (!CCLayer::init()) return false;
    m_theme = theme;

    auto background = cocos2d::CCLayerColor::create(m_theme.background);
    if (background) this->addChild(background, -1);

    auto const winSize = cocos2d::CCDirector::sharedDirector()->getWinSize();
    auto title = cocos2d::CCLabelBMFont::create("FanCod Levels", "bigFont.fnt");
    if (title) {
        title->setColor(m_theme.accent);
        title->setPosition({winSize.width / 2.f, winSize.height - 38.f});
        this->addChild(title);
    }

    auto backMenu = cocos2d::CCMenu::create();
    auto back = makeItem("Back", this, menu_selector(LevelMenu::onItem), m_theme.accent);
    if (backMenu && back) {
        back->setTag(BACK_TAG);
        backMenu->addChild(back);
        backMenu->setPosition({winSize.width - 50.f, winSize.height - 38.f});
        this->addChild(backMenu);
    }

    auto const levelsDirectory = Mod::get()->getSaveDir() / "levels";
    auto catalog = LevelCatalog::loadDirectory(levelsDirectory);
    if (!catalog) {
        this->showError(catalog.unwrapErr());
    }
    else {
        m_levels = std::move(catalog.unwrap());
    }

    this->buildPage();
    return true;
}

void LevelMenu::buildPage() {
    if (m_entriesMenu) {
        m_entriesMenu->removeFromParentAndCleanup(true);
    }
    m_entriesMenu = cocos2d::CCMenu::create();
    if (!m_entriesMenu) return;

    auto const winSize = cocos2d::CCDirector::sharedDirector()->getWinSize();
    m_entriesMenu->setPosition({0.f, 0.f});
    this->addChild(m_entriesMenu);

    if (m_levels.empty()) {
        auto message = m_loadError.empty()
            ? "Add .gdlvl files to the FanCod API save directory / levels"
            : m_loadError;
        auto label = cocos2d::CCLabelBMFont::create(message.c_str(), "bigFont.fnt");
        if (label) {
            label->setColor(m_theme.accent);
            label->setScale(0.35f);
            label->setPosition({winSize.width / 2.f, winSize.height / 2.f});
            this->addChild(label);
        }
        return;
    }

    const auto begin = m_page * LEVELS_PER_PAGE;
    const auto end = std::min(begin + LEVELS_PER_PAGE, m_levels.size());
    for (auto index = begin; index < end; ++index) {
        auto item = makeItem(
            m_levels[index].level.name,
            this,
            menu_selector(LevelMenu::onItem),
            m_theme.accent
        );
        if (!item) continue;
        item->setTag(static_cast<int>(index));
        item->setPosition({winSize.width / 2.f, winSize.height - 95.f - (index - begin) * 38.f});
        m_entriesMenu->addChild(item);
    }

    auto previous = makeItem("<", this, menu_selector(LevelMenu::onItem), m_theme.accent);
    if (previous && m_page > 0) {
        previous->setTag(PREVIOUS_TAG);
        previous->setPosition({winSize.width / 2.f - 60.f, 35.f});
        m_entriesMenu->addChild(previous);
    }
    auto next = makeItem(">", this, menu_selector(LevelMenu::onItem), m_theme.accent);
    if (next && end < m_levels.size()) {
        next->setTag(NEXT_TAG);
        next->setPosition({winSize.width / 2.f + 60.f, 35.f});
        m_entriesMenu->addChild(next);
    }
}

void LevelMenu::showError(std::string const& message) {
    m_loadError = message;
    log::error("FanCod level catalog: {}", message);
}

void LevelMenu::onItem(cocos2d::CCObject* sender) {
    auto const tag = static_cast<cocos2d::CCNode*>(sender)->getTag();
    if (tag == BACK_TAG) {
        cocos2d::CCDirector::sharedDirector()->popScene();
        return;
    }
    if (tag == PREVIOUS_TAG) {
        if (m_page > 0) --m_page;
        this->buildPage();
        return;
    }
    if (tag == NEXT_TAG) {
        if ((m_page + 1) * LEVELS_PER_PAGE < m_levels.size()) ++m_page;
        this->buildPage();
        return;
    }
    if (tag < 0 || static_cast<std::size_t>(tag) >= m_levels.size()) return;

    auto gameLevel = createPlayableLevel(m_levels[static_cast<std::size_t>(tag)].level);
    if (!gameLevel) {
        this->showError(gameLevel.unwrapErr());
        return;
    }
    auto playScene = PlayLayer::scene(gameLevel.unwrap(), false);
    if (!playScene) {
        this->showError("Geometry Dash could not create the gameplay scene");
        return;
    }
    cocos2d::CCDirector::sharedDirector()->pushScene(playScene);
}

} // namespace fancod::runtime
