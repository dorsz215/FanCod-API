#include "fancod/level_menu.hpp"

#include "fancod/level_catalog.hpp"
#include "fancod/geode_gdlvl.hpp"
#include "fancod/ui_scale.hpp"

#include <Geode/Geode.hpp>

#include <algorithm>
#include <array>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

using namespace geode::prelude;

namespace fancod::runtime {
namespace {

constexpr std::size_t MAIN_LEVELS_PER_PAGE = 6;
constexpr std::size_t WORLD_LEVELS_PER_PAGE = 6;
constexpr int BACK_TAG = -1;
constexpr int PREVIOUS_TAG = -2;
constexpr int NEXT_TAG = -3;
constexpr std::array<std::string_view, 11> DIFFICULTIES{
    "Auto", "Easy", "Normal", "Hard", "Harder", "Insane",
    "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
};

struct LevelSettings {
    std::string difficulty;
    unsigned stars;
    unsigned page;
};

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
    cocos2d::ccColor3B color,
    float scale
) {
    auto label = cocos2d::CCLabelBMFont::create(title.c_str(), "bigFont.fnt");
    if (!label) return nullptr;
    label->setColor(color);
    label->setScale(0.45f * scale);
    return CCMenuItemSpriteExtra::create(label, target, callback);
}

CCMenuItemSpriteExtra* makeWorldItem(
    std::string const& title,
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler callback,
    float scale
) {
    auto sprite = ButtonSprite::create(
        title.c_str(),
        "bigFont.fnt",
        "GJ_button_01.png",
        0.48f * scale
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
    m_uiScale = uiScaleFor(winSize.width, winSize.height);
    auto const saveDirectory = Mod::get()->getSaveDir();
    auto const studioDirectory = saveDirectory / "studio" / "current";
    auto const projectPath = studioDirectory / "project.json";
    auto levelsDirectory = saveDirectory / "levels";
    std::unordered_map<std::string, LevelSettings> levelSettings;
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
            auto pageCount = root.get<unsigned>("pageCount");
            auto projectLevels = root.get("levels");
            if ((root.contains("worldLevels") && !worldMode) ||
                (root.contains("mapName") && !mapName) || !pageCount || !projectLevels) {
                this->showError("Studio project has invalid level mode, map name, or page data.");
            }
            else {
                m_worldMode = worldMode ? worldMode.unwrap() : false;
                m_mapName = mapName ? mapName.unwrap() : std::string{};
                auto const configuredPageCount = pageCount.unwrap();
                auto levelArray = projectLevels.unwrap().asArray();
                if (configuredPageCount < 1 || configuredPageCount > 99 || !levelArray) {
                    this->showError("Studio project page settings are invalid.");
                }
                else {
                    m_pageCount = configuredPageCount;
                    for (auto const& item : levelArray.unwrap()) {
                        auto fileName = item.get<std::string>("file");
                        auto difficulty = item.get<std::string>("difficulty");
                        auto stars = item.get<unsigned>("stars");
                        auto page = item.get<unsigned>("page");
                        if (!fileName || !difficulty || !stars || !page) {
                            this->showError("Studio project contains invalid level display settings.");
                            levelSettings.clear();
                            break;
                        }

                        auto const filePath = std::filesystem::path(fileName.unwrap());
                        if (filePath.filename().string() != fileName.unwrap() ||
                            filePath.extension() != ".gdlvl" ||
                            std::find(DIFFICULTIES.begin(), DIFFICULTIES.end(), difficulty.unwrap()) ==
                                DIFFICULTIES.end() ||
                            stars.unwrap() > 10 || page.unwrap() < 1 || page.unwrap() > m_pageCount ||
                            !levelSettings.emplace(
                                fileName.unwrap(),
                                LevelSettings{difficulty.unwrap(), stars.unwrap(), page.unwrap()}
                            ).second) {
                            this->showError("Studio project contains invalid level display settings.");
                            levelSettings.clear();
                            break;
                        }
                    }
                }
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
        title->setScale(0.52f * m_uiScale);
        title->setPosition({winSize.width / 2.f, winSize.height - 38.f * m_uiScale});
        this->addChild(title);
    }

    auto backMenu = cocos2d::CCMenu::create();
    auto back = makeItem(
        "Back", this, menu_selector(LevelMenu::onItem), m_theme.accent, m_uiScale
    );
    if (backMenu && back) {
        back->setTag(BACK_TAG);
        backMenu->addChild(back);
        backMenu->setPosition({
            winSize.width - 50.f * m_uiScale,
            winSize.height - 38.f * m_uiScale,
        });
        this->addChild(backMenu);
    }

    auto catalog = LevelCatalog::loadDirectory(levelsDirectory);
    if (!catalog) {
        this->showError(catalog.unwrapErr());
    }
    else {
        m_levels = std::move(catalog.unwrap());
        for (auto& entry : m_levels) {
            auto const fileName = std::filesystem::path(entry.path.string()).filename().string();
            auto const settings = levelSettings.find(fileName);
            if (settings != levelSettings.end()) {
                entry.difficulty = settings->second.difficulty;
                entry.stars = settings->second.stars;
                entry.page = settings->second.page;
            }
        }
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
            ? "Import .gdlvl files in Studio or add them to this mod's save directory / levels"
            : m_loadError;
        auto label = cocos2d::CCLabelBMFont::create(message.c_str(), "bigFont.fnt");
        if (label) {
            label->setColor(m_theme.accent);
            label->setScale(0.35f * m_uiScale);
            label->setPosition({winSize.width / 2.f, winSize.height / 2.f});
            m_entriesMenu->addChild(label);
        }
        return;
    }

    auto const pageCapacity = levelsPerPage(m_worldMode);
    std::vector<std::size_t> visibleLevels;
    for (std::size_t index = 0; index < m_levels.size(); ++index) {
        if (m_levels[index].page == m_mapPage + 1) visibleLevels.push_back(index);
    }
    auto const subPageCount = std::max<std::size_t>(
        1,
        (visibleLevels.size() + pageCapacity - 1) / pageCapacity
    );
    m_page = std::min(m_page, subPageCount - 1);
    auto const begin = m_page * pageCapacity;
    auto const end = std::min(begin + pageCapacity, visibleLevels.size());
    if (visibleLevels.empty()) {
        auto label = cocos2d::CCLabelBMFont::create(
            "No levels assigned to this map page",
            "bigFont.fnt"
        );
        if (label) {
            label->setColor(m_theme.accent);
            label->setScale(0.35f * m_uiScale);
            label->setPosition({winSize.width / 2.f, winSize.height / 2.f});
            m_entriesMenu->addChild(label);
        }
    }
    for (auto visibleIndex = begin; visibleIndex < end; ++visibleIndex) {
        auto const index = visibleLevels[visibleIndex];
        auto const rowIndex = visibleIndex - begin;
        auto item = m_worldMode
            ? makeWorldItem(
                displayName(m_levels[index].level.name),
                this,
                menu_selector(LevelMenu::onItem),
                m_uiScale
            )
            : makeItem(
                displayName(m_levels[index].level.name),
                this,
                menu_selector(LevelMenu::onItem),
                m_theme.accent,
                m_uiScale
            );
        if (!item) continue;
        item->setTag(static_cast<int>(index));
        if (m_worldMode) {
            auto const column = rowIndex % 3;
            auto const row = rowIndex / 3;
            item->setPosition({
                winSize.width * (0.20f + 0.30f * static_cast<float>(column)),
                winSize.height - 150.f * m_uiScale -
                    125.f * m_uiScale * static_cast<float>(row),
            });
        }
        else {
            item->setPosition({
                winSize.width * 0.30f,
                winSize.height - 95.f * m_uiScale -
                    static_cast<float>(rowIndex) * 38.f * m_uiScale,
            });
        }
        m_entriesMenu->addChild(item);

        auto detailText = m_levels[index].difficulty + " - " +
            std::to_string(m_levels[index].stars) + " star" +
            (m_levels[index].stars == 1 ? "" : "s");
        auto detail = cocos2d::CCLabelBMFont::create(detailText.c_str(), "bigFont.fnt");
        if (detail) {
            detail->setColor(m_theme.accent);
            detail->setScale((m_worldMode ? 0.24f : 0.30f) * m_uiScale);
            detail->setPosition(m_worldMode
                ? cocos2d::CCPoint{
                    winSize.width * (0.20f + 0.30f * static_cast<float>(rowIndex % 3)),
                    winSize.height - 178.f * m_uiScale -
                        125.f * m_uiScale * static_cast<float>(rowIndex / 3),
                }
                : cocos2d::CCPoint{
                    winSize.width * 0.78f,
                    winSize.height - 95.f * m_uiScale -
                        static_cast<float>(rowIndex) * 38.f * m_uiScale,
                });
            m_entriesMenu->addChild(detail);
        }
    }

    auto previous = makeItem(
        "<", this, menu_selector(LevelMenu::onItem), m_theme.accent, m_uiScale
    );
    if (previous && (m_page > 0 || m_mapPage > 0)) {
        previous->setTag(PREVIOUS_TAG);
        previous->setPosition({winSize.width * 0.34f, 35.f * m_uiScale});
        m_entriesMenu->addChild(previous);
    }
    auto next = makeItem(
        ">", this, menu_selector(LevelMenu::onItem), m_theme.accent, m_uiScale
    );
    if (next && (m_page + 1 < subPageCount || m_mapPage + 1 < m_pageCount)) {
        next->setTag(NEXT_TAG);
        next->setPosition({winSize.width * 0.66f, 35.f * m_uiScale});
        m_entriesMenu->addChild(next);
    }
    auto pageText = "Page " + std::to_string(m_mapPage + 1) + "/" +
        std::to_string(m_pageCount);
    if (subPageCount > 1) {
        pageText += " - " + std::to_string(m_page + 1) + "/" +
            std::to_string(subPageCount);
    }
    auto pageLabel = cocos2d::CCLabelBMFont::create(pageText.c_str(), "bigFont.fnt");
    if (pageLabel) {
        pageLabel->setColor(m_theme.accent);
        pageLabel->setScale(0.28f * m_uiScale);
        pageLabel->setPosition({winSize.width / 2.f, 35.f * m_uiScale});
        m_entriesMenu->addChild(pageLabel);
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
        else if (m_mapPage > 0) {
            --m_mapPage;
            auto const capacity = levelsPerPage(m_worldMode);
            auto const pageLevelCount = static_cast<std::size_t>(std::count_if(
                m_levels.begin(),
                m_levels.end(),
                [&](LevelEntry const& entry) { return entry.page == m_mapPage + 1; }
            ));
            m_page = (pageLevelCount + capacity - 1) / capacity;
            if (m_page > 0) --m_page;
        }
        this->buildPage();
        return;
    }
    if (tag == NEXT_TAG) {
        auto const capacity = levelsPerPage(m_worldMode);
        auto const pageLevelCount = static_cast<std::size_t>(std::count_if(
            m_levels.begin(),
            m_levels.end(),
            [&](LevelEntry const& entry) { return entry.page == m_mapPage + 1; }
        ));
        auto const subPageCount = std::max<std::size_t>(
            1,
            (pageLevelCount + capacity - 1) / capacity
        );
        if (m_page + 1 < subPageCount) ++m_page;
        else if (m_mapPage + 1 < m_pageCount) {
            ++m_mapPage;
            m_page = 0;
        }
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
