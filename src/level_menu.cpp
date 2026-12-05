#include "fancod/level_menu.hpp"

#include "fancod/level_catalog.hpp"
#include "fancod/geode_gdlvl.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace fancod::runtime {
namespace {

constexpr std::size_t MAIN_LEVELS_PER_PAGE = 8;
constexpr std::size_t WORLD_LEVELS_PER_PAGE = 6;
constexpr int BACK_TAG = -1;
constexpr int PREVIOUS_TAG = -2;
constexpr int NEXT_TAG = -3;

std::size_t levelsPerPage(bool worldMode) {
    return worldMode ? WORLD_LEVELS_PER_PAGE : MAIN_LEVELS_PER_PAGE;
}

template <class Error>
std::string errorText(Error const& error) {
    if constexpr (requires { error.toString(); }) {
        return error.toString();
    }
    else {
        return std::string(error);
    }
}

std::string displayName(std::string value) {
    constexpr std::size_t maxCharacters = 18;
    if (value.size() > maxCharacters) {
        value.resize(maxCharacters - 3);
        value += "...";
    }
    return value;
}

CCMenuItemSpriteExtra* makeItem(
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

CCMenuItemSpriteExtra* makeWorldItem(
    std::string const& title,
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler callback
) {
    auto sprite = ButtonSprite::create(
        title.c_str(),
        "bigFont.fnt",
        "GJ_button_01.png",
        0.48f
    );
    if (!sprite) return nullptr;
    return CCMenuItemSpriteExtra::create(sprite, target, callback);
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
    auto const saveDirectory = Mod::get()->getSaveDir();
    auto const studioDirectory = saveDirectory / "studio" / "current";
    auto const projectPath = studioDirectory / "project.json";
    auto levelsDirectory = saveDirectory / "levels";
    std::error_code fileError;
    if (std::filesystem::exists(projectPath.string(), fileError)) {
        levelsDirectory = studioDirectory / "levels";
        auto project = utils::file::readJson(projectPath);
        if (!project) {
            this->showError("Could not read Studio project settings: " + errorText(project.unwrapErr()));
        }
        else if (!project.unwrap().isObject()) {
            this->showError("Studio project settings must contain a JSON object.");
        }
        else {
            auto const& root = project.unwrap();
            auto worldMode = root.get<bool>("worldLevels");
            auto mapName = root.get<std::string>("mapName");
            if ((root.contains("worldLevels") && !worldMode) ||
                (root.contains("mapName") && !mapName)) {
                this->showError("Studio project has an invalid level mode or map name.");
            }
            else {
                m_worldMode = worldMode ? worldMode.unwrap() : false;
                m_mapName = mapName ? mapName.unwrap() : std::string{};
            }
        }
    }
    else if (fileError) {
        this->showError("Could not inspect Studio project settings: " + fileError.message());
    }

    auto titleText = m_mapName.empty()
        ? std::string(m_worldMode ? "World Levels" : "Main Levels")
        : m_mapName + (m_worldMode ? " - World" : "");
    auto title = cocos2d::CCLabelBMFont::create(titleText.c_str(), "bigFont.fnt");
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
            ? "Import .gdlvl files in Studio or add them to the FanCod API save directory / levels"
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

    auto const pageCapacity = levelsPerPage(m_worldMode);
    const auto begin = m_page * pageCapacity;
    const auto end = std::min(begin + pageCapacity, m_levels.size());
    for (auto index = begin; index < end; ++index) {
        auto const rowIndex = index - begin;
        auto item = m_worldMode
            ? makeWorldItem(
                displayName(m_levels[index].level.name),
                this,
                menu_selector(LevelMenu::onItem)
            )
            : makeItem(
                displayName(m_levels[index].level.name),
                this,
                menu_selector(LevelMenu::onItem),
                m_theme.accent
            );
        if (!item) continue;
        item->setTag(static_cast<int>(index));
        if (m_worldMode) {
            auto const column = rowIndex % 3;
            auto const row = rowIndex / 3;
            item->setPosition({
                winSize.width * (0.20f + 0.30f * static_cast<float>(column)),
                winSize.height - 150.f - 125.f * static_cast<float>(row),
            });
        }
        else {
            item->setPosition({
                winSize.width / 2.f,
                winSize.height - 95.f - static_cast<float>(rowIndex) * 38.f,
            });
        }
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
        if ((m_page + 1) * levelsPerPage(m_worldMode) < m_levels.size()) ++m_page;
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
