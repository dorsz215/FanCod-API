#include "fancod/studio.hpp"
#include "fancod/level_menu.hpp"
#include "fancod/ui_scale.hpp"

#include <Geode/Geode.hpp>
#include <Geode/loader/Mod.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>
#include <array>
#include <charconv>
#include <cctype>
#include <filesystem>
#include <string>
#include <system_error>
#include <type_traits>
#include <unordered_set>
#include <utility>

using namespace geode::prelude;

namespace fancod::runtime {
namespace {

constexpr int BACK_TAG = -1;
constexpr int PICK_ICON_TAG = -2;
constexpr int PICK_LOGO_TAG = -3;
constexpr int IMPORT_LEVELS_TAG = -4;
constexpr int PREVIOUS_TAG = -5;
constexpr int NEXT_TAG = -6;
constexpr int SAVE_TAG = -7;
constexpr int EXPORT_TAG = -8;
constexpr int MODE_TAG = -9;
constexpr int PREVIEW_TAG = -10;
constexpr float STUDIO_POSITION_NUDGE = 70.f;
constexpr float STUDIO_PANEL_CENTER_CORRECTION = 146.f;
constexpr int LEVEL_TAG_BASE = 1000;
constexpr std::size_t LEVELS_PER_PAGE = 3;
constexpr std::array<std::string_view, 14> FANGAME_TEMPLATE_FILES{
    "CMakeLists.txt",
    "src/main.cpp",
    "src/gdlvl.cpp",
    "src/gdps_url.cpp",
    "src/geode_gdlvl.cpp",
    "src/level_catalog.cpp",
    "src/level_menu.cpp",
    "src/profile_store.cpp",
    "include/fancod/gdlvl.hpp",
    "include/fancod/gdps_url.hpp",
    "include/fancod/geode_gdlvl.hpp",
    "include/fancod/level_catalog.hpp",
    "include/fancod/level_menu.hpp",
    "include/fancod/profile_store.hpp",
};
constexpr std::array<std::string_view, 11> DIFFICULTIES{
    "Auto", "Easy", "Normal", "Hard", "Harder", "Insane",
    "Easy Demon", "Medium Demon", "Hard Demon", "Insane Demon", "Extreme Demon"
};

template <class Error>
std::string errorText(Error const& error) {
    if constexpr (requires { error.toString(); }) {
        return error.toString();
    }
    else {
        return std::string(error);
    }
}

CCMenuItemSpriteExtra* makeItem(
    std::string const& text,
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler callback,
    float scale = 0.34f
) {
    auto label = cocos2d::CCLabelBMFont::create(text.c_str(), "bigFont.fnt");
    if (!label) return nullptr;
    label->setScale(scale);
    return CCMenuItemSpriteExtra::create(label, target, callback);
}

CCMenuItemSpriteExtra* makeActionItem(
    std::string const& text,
    cocos2d::CCObject* target,
    cocos2d::SEL_MenuHandler callback,
    float scale = 0.65f
) {
    auto sprite = ButtonSprite::create(
        text.c_str(),
        "bigFont.fnt",
        "GJ_button_01.png",
        scale
    );
    if (!sprite) return nullptr;
    return CCMenuItemSpriteExtra::create(sprite, target, callback);
}

bool validModId(std::string_view id) {
    if (id.size() < 3 || id.size() > 128 || id.front() == '.' || id.back() == '.' ||
        id.find("..") != std::string_view::npos) return false;
    bool hasSeparator = false;
    for (unsigned char ch : id) {
        const bool valid =
            (ch >= 'a' && ch <= 'z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '.' || ch == '-' || ch == '_';
        if (!valid) return false;
        hasSeparator = hasSeparator || ch == '.';
    }
    return hasSeparator;
}

std::string safeDisplayName(std::string value) {
    constexpr std::size_t maxCharacters = 17;
    if (value.size() > maxCharacters) {
        value.resize(maxCharacters - 3);
        value += "...";
    }
    return value;
}

matjson::Value projectToJson(StudioProject const& project) {
    auto levels = matjson::Value::array();
    for (auto const& level : project.levels) {
        levels.push(matjson::makeObject({
            {"file", level.fileName},
            {"name", level.name},
            {"difficulty", level.difficulty},
            {"stars", level.stars},
            {"page", level.page},
        }));
    }
    return matjson::makeObject({
        {"format", 2},
        {"name", project.name},
        {"modId", project.modId},
        {"developer", project.developer},
        {"mapName", project.mapName},
        {"pageCount", project.pageCount},
        {"worldLevels", project.worldLevels},
        {"icon", project.iconFile},
        {"logo", project.logoFile},
        {"levels", std::move(levels)},
    });
}

} // namespace

cocos2d::CCScene* LevelStudio::scene() {
    auto scene = cocos2d::CCScene::create();
    auto layer = new LevelStudio();
    if (!scene || !layer || !layer->init()) {
        CC_SAFE_DELETE(layer);
        return nullptr;
    }
    layer->autorelease();
    scene->addChild(layer);
    return scene;
}

bool LevelStudio::init() {
    if (!CCLayer::init()) return false;

    auto const winSize = CCDirector::sharedDirector()->getWinSize();
    auto const uiScale = uiScaleFor(winSize.width, winSize.height);
    m_uiScale = uiScale;
    m_contentWidth = winSize.width - 72.f * uiScale;
    m_contentHeight = 760.f * uiScale;
    auto background = cocos2d::CCLayerColor::create({16, 23, 39, 255});
    if (background) this->addChild(background, -2);
    auto panel = cocos2d::CCLayerColor::create(
        {126, 67, 43, 245},
        winSize.width - 44.f * uiScale,
        winSize.height - 44.f * uiScale
    );
    if (panel) {
        panel->setPosition({22.f * uiScale, 22.f * uiScale});
        this->addChild(panel, -1);
    }
    auto contentPanel = cocos2d::CCLayerColor::create(
        {65, 38, 29, 255},
        winSize.width - 72.f * uiScale,
        winSize.height - 142.f * uiScale
    );
    if (contentPanel) {
        contentPanel->setPosition({36.f * uiScale, 72.f * uiScale});
        this->addChild(contentPanel, -1);
    }

    auto title = cocos2d::CCLabelBMFont::create("FanCod Studio", "bigFont.fnt");
    if (title) {
        title->setScale(0.52f * uiScale);
        title->setColor({255, 206, 61});
        title->setPosition({winSize.width / 2.f, winSize.height - 28.f * uiScale});
        this->addChild(title);
    }

    auto menu = cocos2d::CCMenu::create();
    auto back = makeActionItem("Back", this, menu_selector(LevelStudio::onButton), 0.44f * uiScale);
    if (menu && back) {
        back->setTag(BACK_TAG);
        back->setPosition({winSize.width - 57.f * uiScale, winSize.height - 28.f * uiScale});
        menu->addChild(back);
        menu->setPosition({0.f, 0.f});
        this->addChild(menu);
    }

    auto const scrollHeight = winSize.height - 142.f * uiScale;
    m_scrollLayer = geode::ScrollLayer::create({m_contentWidth, scrollHeight});
    if (!m_scrollLayer) return false;
    m_scrollLayer->setPosition({
        36.f * uiScale + m_contentWidth / 2.f,
        72.f * uiScale + scrollHeight / 2.f,
    });
    m_scrollLayer->setStealingTouches(false);
    m_scrollLayer->setContentLayerSize({m_contentWidth, m_contentHeight});
    m_scrollLayer->scrollToFromTop(250.f * uiScale);
    m_scrollLayer->m_contentLayer->setPositionX(
        (STUDIO_POSITION_NUDGE + STUDIO_PANEL_CENTER_CORRECTION) * uiScale -
            m_contentWidth / 2.f
    );
    this->addChild(m_scrollLayer);

    const auto inputWidth = m_contentWidth * 0.84f / uiScale;
    m_nameInput = geode::TextInput::create(inputWidth, "Project name");
    m_modIdInput = geode::TextInput::create(inputWidth, "example.my-fan-game");
    m_developerInput = geode::TextInput::create(inputWidth, "Developer");
    m_mapNameInput = geode::TextInput::create(inputWidth, "Map name");
    m_pageCountInput = geode::TextInput::create(inputWidth, "Page count");
    if (!m_nameInput || !m_modIdInput || !m_developerInput ||
        !m_mapNameInput || !m_pageCountInput) {
        return false;
    }

    m_nameInput->setLabel("Name");
    m_modIdInput->setLabel("Mod ID");
    m_modIdInput->setCommonFilter(geode::CommonFilter::ID);
    m_modIdInput->setMaxCharCount(128);
    m_developerInput->setLabel("Developer");
    m_mapNameInput->setLabel("Map");
    m_pageCountInput->setLabel("Pages");
    m_pageCountInput->setCommonFilter(geode::CommonFilter::Uint);
    m_pageCountInput->setMaxCharCount(2);
    m_pageCountInput->setNumericMode(true);
    for (auto input : {
        m_nameInput,
        m_modIdInput,
        m_developerInput,
        m_mapNameInput,
        m_pageCountInput,
    }) {
        input->setScale(0.82f * uiScale);
        input->setFontScale(0.44f);
        input->setPlaceholderScale(0.44f);
        if (auto caption = input->getCaptionLabel()) caption->setScale(0.70f);
    }

    m_nameInput->setPosition({m_contentWidth / 2.f, m_contentHeight - 52.f * uiScale});
    m_modIdInput->setPosition({m_contentWidth / 2.f, m_contentHeight - 126.f * uiScale});
    m_developerInput->setPosition({m_contentWidth / 2.f, m_contentHeight - 200.f * uiScale});
    m_mapNameInput->setPosition({m_contentWidth / 2.f, m_contentHeight - 274.f * uiScale});
    m_pageCountInput->setPosition({m_contentWidth / 2.f, m_contentHeight - 348.f * uiScale});
    m_scrollLayer->m_contentLayer->addChild(m_nameInput);
    m_scrollLayer->m_contentLayer->addChild(m_modIdInput);
    m_scrollLayer->m_contentLayer->addChild(m_developerInput);
    m_scrollLayer->m_contentLayer->addChild(m_mapNameInput);
    m_scrollLayer->m_contentLayer->addChild(m_pageCountInput);

    auto section = cocos2d::CCLabelBMFont::create(
        "Project and levels - scroll to edit",
        "bigFont.fnt"
    );
    if (section) {
        section->setScale(0.27f * uiScale);
        section->setAnchorPoint({0.f, 0.5f});
        section->setPosition({12.f * uiScale, m_contentHeight - 520.f * uiScale});
        m_scrollLayer->m_contentLayer->addChild(section);
    }

    m_statusLabel = cocos2d::CCLabelBMFont::create("", "bigFont.fnt");
    if (m_statusLabel) {
        m_statusLabel->setScale(0.20f * uiScale);
        m_statusLabel->setAnchorPoint({0.f, 0.5f});
        m_statusLabel->setPosition({36.f * uiScale, 38.f * uiScale});
        this->addChild(m_statusLabel);
    }

    m_projectDirectory = this->projectDirectory();
    if (!this->loadProject()) {
        m_project = StudioProject{};
    }
    m_nameInput->setString(m_project.name);
    m_modIdInput->setString(m_project.modId);
    m_developerInput->setString(m_project.developer);
    m_mapNameInput->setString(m_project.mapName);
    m_pageCountInput->setString(std::to_string(m_project.pageCount));

    this->buildActionButtons();
    this->buildLevelRows();
    return true;
}

void LevelStudio::buildActionButtons() {
    if (m_actionMenu) m_actionMenu->removeFromParentAndCleanup(true);
    m_actionMenu = cocos2d::CCMenu::create();
    if (!m_actionMenu) return;

    m_actionMenu->setPosition({0.f, 0.f});
    m_scrollLayer->m_contentLayer->addChild(m_actionMenu);

    auto addButton = [&](std::string const& text, int tag, float x, float y) {
        auto item = makeActionItem(text, this, menu_selector(LevelStudio::onButton), 0.24f * m_uiScale);
        if (!item) return;
        item->setTag(tag);
        item->setPosition({m_contentWidth * x, y});
        m_actionMenu->addChild(item);
    };

    addButton("Icon PNG", PICK_ICON_TAG, 0.17f, m_contentHeight - 424.f * m_uiScale);
    addButton("Logo PNG", PICK_LOGO_TAG, 0.50f, m_contentHeight - 424.f * m_uiScale);
    addButton("Import levels", IMPORT_LEVELS_TAG, 0.83f, m_contentHeight - 424.f * m_uiScale);
    addButton(m_project.worldLevels ? "World Levels" : "Main Levels", MODE_TAG, 0.30f,
        m_contentHeight - 476.f * m_uiScale);
    addButton("Preview", PREVIEW_TAG, 0.70f, m_contentHeight - 476.f * m_uiScale);
}

asp::fs::Path LevelStudio::projectDirectory() const {
    return Mod::get()->getSaveDir() / "studio" / "current";
}

bool LevelStudio::loadProject() {
    auto const levelsDirectory = m_projectDirectory / "levels";
    auto const assetsDirectory = m_projectDirectory / "assets";
    auto createLevels = utils::file::createDirectoryAll(levelsDirectory);
    if (!createLevels) {
        this->setStatus("Could not create the Studio levels folder: " + errorText(createLevels.unwrapErr()));
        return false;
    }
    auto createAssets = utils::file::createDirectoryAll(assetsDirectory);
    if (!createAssets) {
        this->setStatus("Could not create the Studio assets folder: " + errorText(createAssets.unwrapErr()));
        return false;
    }

    auto const settingsPath = m_projectDirectory / "project.json";
    std::error_code error;
    if (!std::filesystem::exists(settingsPath.string(), error)) {
        if (error) {
            this->setStatus("Could not inspect Studio settings: " + error.message());
            return false;
        }
        return true;
    }

    auto json = utils::file::readJson(settingsPath);
    if (!json) {
        this->setStatus("Could not read Studio settings: " + errorText(json.unwrapErr()));
        return false;
    }
    if (!json.unwrap().isObject()) {
        this->setStatus("Studio settings must contain a JSON object.");
        return false;
    }

    auto const& root = json.unwrap();
    auto name = root.get<std::string>("name");
    auto modId = root.get<std::string>("modId");
    auto developer = root.get<std::string>("developer");
    auto mapName = root.get<std::string>("mapName");
    auto pageCount = root.get<unsigned>("pageCount");
    auto worldLevels = root.get<bool>("worldLevels");
    auto icon = root.get<std::string>("icon");
    auto logo = root.get<std::string>("logo");
    auto levels = root.get("levels");
    if (!name || !modId || !developer || !mapName || !pageCount || !icon || !logo || !levels ||
        (root.contains("worldLevels") && !worldLevels)) {
        this->setStatus("Studio settings are incomplete or have invalid field types.");
        return false;
    }
    if (pageCount.unwrap() < 1 || pageCount.unwrap() > 99) {
        this->setStatus("Saved map page count must be between 1 and 99.");
        return false;
    }
    if ((!icon.unwrap().empty() && icon.unwrap() != "assets/icon.png") ||
        (!logo.unwrap().empty() && logo.unwrap() != "assets/logo.png")) {
        this->setStatus("Saved image paths must refer to the project's selected PNG assets.");
        return false;
    }
    auto levelArray = levels.unwrap().asArray();
    if (!levelArray) {
        this->setStatus("Studio levels must be stored as a JSON array.");
        return false;
    }
    if (levelArray.unwrap().size() > 500) {
        this->setStatus("Studio supports at most 500 levels per project.");
        return false;
    }

    m_project.name = name.unwrap();
    m_project.modId = modId.unwrap();
    m_project.developer = developer.unwrap();
    m_project.mapName = mapName.unwrap();
    m_project.pageCount = pageCount.unwrap();
    m_project.worldLevels = worldLevels ? worldLevels.unwrap() : false;
    m_project.iconFile = icon.unwrap();
    m_project.logoFile = logo.unwrap();
    m_project.levels.clear();

    std::unordered_set<std::string> seenFiles;
    for (auto const& item : levelArray.unwrap()) {
        auto fileName = item.get<std::string>("file");
        auto levelName = item.get<std::string>("name");
        auto difficulty = item.get<std::string>("difficulty");
        auto stars = item.get<unsigned>("stars");
        auto page = item.get<unsigned>("page");
        if (!fileName || !levelName || !difficulty || !stars || !page) {
            this->setStatus("A saved level entry has invalid fields.");
            return false;
        }
        auto const nativeName = std::filesystem::path(fileName.unwrap());
        if (nativeName.filename().string() != fileName.unwrap() ||
            nativeName.extension() != ".gdlvl" ||
            page.unwrap() < 1 || page.unwrap() > m_project.pageCount ||
            stars.unwrap() > 10 ||
            std::find(DIFFICULTIES.begin(), DIFFICULTIES.end(), difficulty.unwrap()) == DIFFICULTIES.end() ||
            !seenFiles.insert(fileName.unwrap()).second) {
            this->setStatus("A saved level entry has invalid metadata.");
            return false;
        }
        m_project.levels.push_back({
            fileName.unwrap(),
            levelName.unwrap(),
            difficulty.unwrap(),
            stars.unwrap(),
            page.unwrap(),
        });
    }
    return true;
}

bool LevelStudio::captureFields() {
    m_project.name = m_nameInput->getString();
    m_project.modId = m_modIdInput->getString();
    m_project.developer = m_developerInput->getString();
    m_project.mapName = m_mapNameInput->getString();

    auto pageText = m_pageCountInput->getString();
    unsigned pageCount = 0;
    auto const parsed = std::from_chars(
        pageText.data(),
        pageText.data() + pageText.size(),
        pageCount
    );
    if (pageText.empty() || parsed.ec != std::errc{} || parsed.ptr != pageText.data() + pageText.size() ||
        pageCount < 1 || pageCount > 99) {
        this->setStatus("Map page count must be a whole number from 1 to 99.");
        return false;
    }
    m_project.pageCount = pageCount;

    if (m_project.name.empty() || m_project.name.size() > 80) {
        this->setStatus("Project name must contain 1 to 80 characters.");
        return false;
    }
    if (!validModId(m_project.modId)) {
        this->setStatus("Mod ID must be lowercase, contain a dot, and use only letters, digits, dots, _ or -.");
        return false;
    }
    if (m_project.developer.empty() || m_project.developer.size() > 80) {
        this->setStatus("Developer name must contain 1 to 80 characters.");
        return false;
    }
    if (m_project.mapName.empty() || m_project.mapName.size() > 80) {
        this->setStatus("Map name must contain 1 to 80 characters.");
        return false;
    }

    for (auto& level : m_project.levels) {
        level.page = std::clamp(level.page, 1u, m_project.pageCount);
    }
    return true;
}

bool LevelStudio::saveProject() {
    if (!this->captureFields()) return false;

    auto const settings = projectToJson(m_project);
    auto const written = utils::file::writeStringSafe(
        m_projectDirectory / "project.json",
        settings.dump()
    );
    if (!written) {
        this->setStatus("Could not save Studio settings: " + errorText(written.unwrapErr()));
        return false;
    }
    this->setStatus("Project settings saved.");
    this->buildLevelRows();
    return true;
}

void LevelStudio::importLevels() {
    if (!this->captureFields()) return;

    utils::file::FilePickOptions options;
    options.defaultPath = m_projectDirectory / "levels";
    options.filters.push_back({"Geometry Dash level files", {"*.gdlvl"}});

    this->retain();
    geode::async::spawn(
        utils::file::pickMany(std::move(options)),
        [this](utils::file::PickManyResult result) {
            if (!result) {
                this->setStatus("Could not select level files: " + errorText(result.unwrapErr()));
                this->release();
                return;
            }

            auto const pickedFiles = result.unwrap();
            if (pickedFiles.empty()) {
                this->release();
                return;
            }

            std::size_t imported = 0;
            std::string lastError;
            auto const levelsDirectory = m_projectDirectory / "levels";
            for (auto const& source : pickedFiles) {
                auto extension = std::filesystem::path(source.string()).extension().string();
                std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char ch) {
                    return static_cast<char>(std::tolower(ch));
                });
                if (extension != ".gdlvl") {
                    lastError = "Skipped a file that is not a .gdlvl level.";
                    continue;
                }
                if (m_project.levels.size() >= 500) {
                    lastError = "Studio supports at most 500 levels per project.";
                    break;
                }

                auto const sourcePath = std::filesystem::path(source.string());
                auto const fileName = sourcePath.stem().string() + ".gdlvl";
                auto const target = levelsDirectory / fileName;
                auto bytes = utils::file::readBinary(source);
                if (!bytes) {
                    lastError = "Could not read " + fileName + ": " + errorText(bytes.unwrapErr());
                    continue;
                }
                auto write = utils::file::writeBinarySafe(target, bytes.unwrap());
                if (!write) {
                    lastError = "Could not import " + fileName + ": " + errorText(write.unwrapErr());
                    continue;
                }

                auto parsedLevel = loadGdlvl(target);
                if (!parsedLevel) {
                    lastError = "Could not parse " + fileName + ": " + errorText(parsedLevel.unwrapErr());
                    continue;
                }

                auto existing = std::find_if(
                    m_project.levels.begin(),
                    m_project.levels.end(),
                    [&fileName](ProjectLevel const& level) { return level.fileName == fileName; }
                );
                if (existing == m_project.levels.end()) {
                    m_project.levels.push_back({
                        fileName,
                        parsedLevel.unwrap().name,
                        "Normal",
                        1,
                        1,
                    });
                }
                else {
                    existing->name = parsedLevel.unwrap().name;
                }
                ++imported;
            }

            if (m_project.levels.empty()) m_listPage = 0;
            else m_listPage = std::min(m_listPage, (m_project.levels.size() - 1) / LEVELS_PER_PAGE);
            this->saveProject();
            if (!lastError.empty()) {
                this->setStatus(
                    "Imported " + std::to_string(imported) + " level(s). " + lastError
                );
            }
            else {
                this->setStatus("Imported " + std::to_string(imported) + " level(s).");
            }
            this->release();
        }
    );
    this->setStatus("Choose one or more local .gdlvl files.");
}

void LevelStudio::pickImage(bool icon) {
    utils::file::FilePickOptions options;
    options.defaultPath = m_projectDirectory / "assets";
    options.filters.push_back({"PNG images", {"*.png"}});

    this->retain();
    geode::async::spawn(
        utils::file::pick(utils::file::PickMode::OpenFile, std::move(options)),
        [this, icon](utils::file::PickResult result) {
            if (!result) {
                this->setStatus("Could not select PNG: " + errorText(result.unwrapErr()));
                this->release();
                return;
            }
            auto picked = result.unwrap();
            if (!picked) {
                this->release();
                return;
            }

            auto extension = std::filesystem::path(picked->string()).extension().string();
            std::transform(extension.begin(), extension.end(), extension.begin(), [](unsigned char ch) {
                return static_cast<char>(std::tolower(ch));
            });
            if (extension != ".png") {
                this->setStatus("Choose a PNG image.");
                this->release();
                return;
            }

            auto bytes = utils::file::readBinary(*picked);
            if (!bytes) {
                this->setStatus("Could not read image: " + errorText(bytes.unwrapErr()));
                this->release();
                return;
            }
            auto const fileName = icon ? "icon.png" : "logo.png";
            auto write = utils::file::writeBinarySafe(
                m_projectDirectory / "assets" / fileName,
                bytes.unwrap()
            );
            if (!write) {
                this->setStatus("Could not copy image: " + errorText(write.unwrapErr()));
                this->release();
                return;
            }
            if (icon) m_project.iconFile = std::string("assets/") + fileName;
            else m_project.logoFile = std::string("assets/") + fileName;
            auto const status = std::string(icon ? "Icon" : "Logo") +
                " selected: " + picked->string();
            this->setStatus(status);
            this->release();
        }
    );
}

void LevelStudio::exportProject() {
    if (!this->saveProject()) return;
    if (m_project.iconFile.empty()) {
        this->setStatus("Select an icon PNG before exporting.");
        return;
    }
    if (m_project.levels.empty()) {
        this->setStatus("Import at least one .gdlvl file before exporting.");
        return;
    }

    auto const iconPath = m_projectDirectory / m_project.iconFile;
    std::error_code error;
    if (!std::filesystem::exists(iconPath.string(), error) || error) {
        this->setStatus("The selected icon PNG is missing from this project.");
        return;
    }

    auto const exportDirectory = Mod::get()->getSaveDir() / "exports";
    auto createExportDirectory = utils::file::createDirectoryAll(exportDirectory);
    if (!createExportDirectory) {
        this->setStatus("Could not create export folder: " + errorText(createExportDirectory.unwrapErr()));
        return;
    }
    auto const archivePath = exportDirectory / (m_project.modId + ".zip");
    auto archive = utils::file::Zip::create(archivePath);
    if (!archive) {
        this->setStatus("Could not create project archive: " + errorText(archive.unwrapErr()));
        return;
    }

    auto add = [&](asp::fs::PathView path, std::string_view contents) {
        return archive.unwrap().add(path, contents);
    };

    auto const modJson = matjson::makeObject({
        {"geode", "6.1.0"},
        {"gd", matjson::makeObject({
            {"win", "2.2091"},
            {"mac", "2.2091"},
            {"ios", "2.2091"},
            {"android", "2.2091"},
        })},
        {"id", m_project.modId},
        {"name", m_project.name},
        {"version", "0.1.0"},
        {"developer", m_project.developer},
        {"description", "A Geometry Dash fan-game project created with FanCod Studio."},
        {"dependencies", matjson::makeObject({
            {"km7dev.server_api", ">=4.0.0"},
        })},
        {"settings", matjson::makeObject({
            {"fancod-api-credit", matjson::makeObject({
                {"type", "info"},
                {"name", "Built with FanCod API"},
                {"description", "This fan-game project was created with FanCod Studio and FanCod API."},
            })},
            {"gdps-url", matjson::makeObject({
                {"type", "string"},
                {"name", "GDPS address"},
                {"description", "Optional http(s):// server base URL. Leave blank for the default server; restart Geometry Dash to apply changes."},
                {"default", ""},
            })},
        })},
    });

    auto result = add("mod.json", modJson.dump());
    if (!result) {
        this->setStatus("Could not add mod metadata to archive: " + errorText(result.unwrapErr()));
        return;
    }
    result = add("project.json", projectToJson(m_project).dump());
    if (!result) {
        this->setStatus("Could not add project settings to archive: " + errorText(result.unwrapErr()));
        return;
    }
    result = add(
        "README.md",
        "# " + m_project.name +
        "\n\nBuildable Geode fan-game project generated by FanCod Studio. The project includes "
        "the FanCod level runtime source, imported `.gdlvl` files, project settings, and selected PNG assets.\n\n"
        "## Build\n\n"
        "Install Geode SDK 6.1.0 and CMake 3.21 or newer, set `GEODE_SDK` to the SDK checkout, "
        "then run `cmake -S . -B build` and `cmake --build build --config Release`. "
        "The resulting `.geode` package is a Geometry Dash mod, not a standalone executable.\n\n"
        "## Saves and GDPS\n\n"
        "The generated mod stores its FanCod profile under its own Geode save directory, isolated from "
        "the FanCod API mod. In the generated mod's Geode settings, `GDPS address` is optional and blank "
        "by default. A valid address routes Geometry Dash's built-in online requests through the "
        "Server API dependency; blank leaves the normal server selection unchanged. Only use a server "
        "you trust and that supports the requested Geometry Dash features. The custom FanCod menu only "
        "shows configured project pages and does not add Daily, Weekly, Event, or Hyped tabs; original "
        "Geometry Dash menus remain and may also send requests to the configured server. GDPS routing "
        "uses the open-source `km7dev.server_api` mod dependency.\n\n"
        "The mod metadata includes a `Built with FanCod API` settings credit. Imported level files and "
        "assets are bundled under `resources/`.\n"
    );
    if (!result) {
        this->setStatus("Could not add project readme to archive: " + errorText(result.unwrapErr()));
        return;
    }

    auto iconBytes = utils::file::readBinary(iconPath);
    if (!iconBytes) {
        this->setStatus("Could not read icon PNG: " + errorText(iconBytes.unwrapErr()));
        return;
    }
    result = archive.unwrap().add("logo.png", iconBytes.unwrap());
    if (!result) {
        this->setStatus("Could not add Geode icon PNG to archive: " + errorText(result.unwrapErr()));
        return;
    }
    result = archive.unwrap().add("assets/icon.png", iconBytes.unwrap());
    if (!result) {
        this->setStatus("Could not add icon PNG to archive: " + errorText(result.unwrapErr()));
        return;
    }
    result = archive.unwrap().add("resources/assets/icon.png", iconBytes.unwrap());
    if (!result) {
        this->setStatus("Could not add runtime icon PNG to project resources: " + errorText(result.unwrapErr()));
        return;
    }

    for (auto const templatePath : FANGAME_TEMPLATE_FILES) {
        auto templateContents = utils::file::readBinary(
            Mod::get()->getResourcesDir() / "fangame-template" / std::string(templatePath)
        );
        if (!templateContents) {
            this->setStatus(
                "Could not read generated-project source " + std::string(templatePath) + ": " +
                errorText(templateContents.unwrapErr())
            );
            return;
        }
        result = archive.unwrap().add(
            asp::fs::Path(std::string(templatePath)),
            templateContents.unwrap()
        );
        if (!result) {
            this->setStatus(
                "Could not add generated-project source " + std::string(templatePath) + ": " +
                errorText(result.unwrapErr())
            );
            return;
        }
    }

    result = archive.unwrap().add("resources/project.json", projectToJson(m_project).dump());
    if (!result) {
        this->setStatus("Could not add runtime project settings: " + errorText(result.unwrapErr()));
        return;
    }

    if (!m_project.logoFile.empty()) {
        auto logoBytes = utils::file::readBinary(m_projectDirectory / m_project.logoFile);
        if (!logoBytes) {
            this->setStatus("Could not read logo PNG: " + errorText(logoBytes.unwrapErr()));
            return;
        }
        result = archive.unwrap().add("assets/logo.png", logoBytes.unwrap());
        if (!result) {
            this->setStatus("Could not add logo PNG to archive: " + errorText(result.unwrapErr()));
            return;
        }
        result = archive.unwrap().add("resources/assets/logo.png", logoBytes.unwrap());
        if (!result) {
            this->setStatus("Could not add runtime logo PNG: " + errorText(result.unwrapErr()));
            return;
        }
    }

    for (auto const& level : m_project.levels) {
        auto const source = m_projectDirectory / "levels" / level.fileName;
        auto levelBytes = utils::file::readBinary(source);
        if (!levelBytes) {
            this->setStatus("Could not read level " + level.fileName + ": " + errorText(levelBytes.unwrapErr()));
            return;
        }
        auto const archiveEntry = asp::fs::Path("levels") / level.fileName;
        result = archive.unwrap().add(archiveEntry, levelBytes.unwrap());
        if (!result) {
            this->setStatus("Could not add level to archive: " + errorText(result.unwrapErr()));
            return;
        }
        result = archive.unwrap().add(
            asp::fs::Path("resources") / "levels" / level.fileName,
            levelBytes.unwrap()
        );
        if (!result) {
            this->setStatus("Could not add runtime level to project resources: " + errorText(result.unwrapErr()));
            return;
        }
    }

    this->setStatus("Exported buildable Geode project source: " + archivePath.string());
}

void LevelStudio::setStatus(std::string const& message) {
    if (m_statusLabel) m_statusLabel->setString(message.c_str());
    log::info("FanCod Studio: {}", message);
}

void LevelStudio::buildLevelRows() {
    if (m_levelRows) m_levelRows->removeFromParentAndCleanup(true);
    m_levelRows = cocos2d::CCNode::create();
    if (!m_levelRows) return;
    m_scrollLayer->m_contentLayer->addChild(m_levelRows);

    m_levelMenu = cocos2d::CCMenu::create();
    if (!m_levelMenu) return;

    m_levelMenu->setPosition({0.f, 0.f});
    m_levelRows->addChild(m_levelMenu);

    auto const begin = m_listPage * LEVELS_PER_PAGE;
    auto const end = std::min(begin + LEVELS_PER_PAGE, m_project.levels.size());
    for (auto index = begin; index < end; ++index) {
        auto const row = index - begin;
        auto const y = m_contentHeight - 560.f * m_uiScale -
            static_cast<float>(row) * 34.f * m_uiScale;
        auto name = cocos2d::CCLabelBMFont::create(
            safeDisplayName(m_project.levels[index].name).c_str(),
            "bigFont.fnt"
        );
        auto difficulty = makeItem(
            m_project.levels[index].difficulty,
            this,
            menu_selector(LevelStudio::onButton),
            0.21f * m_uiScale
        );
        auto stars = makeItem(
            std::to_string(m_project.levels[index].stars) + " star",
            this,
            menu_selector(LevelStudio::onButton),
            0.21f * m_uiScale
        );
        auto page = makeItem(
            "P" + std::to_string(m_project.levels[index].page),
            this,
            menu_selector(LevelStudio::onButton),
            0.21f * m_uiScale
        );
        if (name) {
            name->setScale(0.24f * m_uiScale);
            name->setPosition({m_contentWidth * 0.17f, y});
            m_levelRows->addChild(name);
        }
        if (difficulty) {
            difficulty->setPosition({m_contentWidth * 0.57f, y});
            difficulty->setTag(LEVEL_TAG_BASE + static_cast<int>(index * 3));
            m_levelMenu->addChild(difficulty);
        }
        if (stars) {
            stars->setPosition({m_contentWidth * 0.78f, y});
            stars->setTag(LEVEL_TAG_BASE + static_cast<int>(index * 3 + 1));
            m_levelMenu->addChild(stars);
        }
        if (page) {
            page->setPosition({m_contentWidth * 0.93f, y});
            page->setTag(LEVEL_TAG_BASE + static_cast<int>(index * 3 + 2));
            m_levelMenu->addChild(page);
        }
    }

    auto const footerY = 34.f * m_uiScale;
    auto previous = makeItem("< Levels", this, menu_selector(LevelStudio::onButton), 0.21f * m_uiScale);
    if (previous && m_listPage > 0) {
        previous->setTag(PREVIOUS_TAG);
        previous->setPosition({m_contentWidth * 0.15f, footerY});
        m_levelMenu->addChild(previous);
    }
    auto next = makeItem("Levels >", this, menu_selector(LevelStudio::onButton), 0.21f * m_uiScale);
    if (next && end < m_project.levels.size()) {
        next->setTag(NEXT_TAG);
        next->setPosition({m_contentWidth * 0.36f, footerY});
        m_levelMenu->addChild(next);
    }

    auto save = makeActionItem("Save", this, menu_selector(LevelStudio::onButton), 0.34f * m_uiScale);
    if (save) {
        save->setTag(SAVE_TAG);
        save->setPosition({m_contentWidth * 0.67f, footerY});
        m_levelMenu->addChild(save);
    }
    auto exportItem = makeActionItem("Export", this, menu_selector(LevelStudio::onButton), 0.34f * m_uiScale);
    if (exportItem) {
        exportItem->setTag(EXPORT_TAG);
        exportItem->setPosition({m_contentWidth * 0.87f, footerY});
        m_levelMenu->addChild(exportItem);
    }
}

void LevelStudio::onButton(cocos2d::CCObject* sender) {
    auto const tag = static_cast<cocos2d::CCNode*>(sender)->getTag();
    if (tag == BACK_TAG) {
        CCDirector::sharedDirector()->popScene();
        return;
    }
    if (tag == PICK_ICON_TAG) {
        this->pickImage(true);
        return;
    }
    if (tag == PICK_LOGO_TAG) {
        this->pickImage(false);
        return;
    }
    if (tag == IMPORT_LEVELS_TAG) {
        this->importLevels();
        return;
    }
    if (tag == MODE_TAG) {
        if (!this->captureFields()) return;
        m_project.worldLevels = !m_project.worldLevels;
        this->buildActionButtons();
        this->saveProject();
        return;
    }
    if (tag == PREVIEW_TAG) {
        if (!this->captureFields() || !this->saveProject()) return;
        auto preview = LevelMenu::scene();
        if (!preview) {
            this->setStatus("Could not open the project preview.");
            return;
        }
        CCDirector::sharedDirector()->pushScene(preview);
        return;
    }
    if (tag == PREVIOUS_TAG) {
        if (m_listPage > 0) --m_listPage;
        this->buildLevelRows();
        return;
    }
    if (tag == NEXT_TAG) {
        if ((m_listPage + 1) * LEVELS_PER_PAGE < m_project.levels.size()) ++m_listPage;
        this->buildLevelRows();
        return;
    }
    if (tag == SAVE_TAG) {
        this->saveProject();
        return;
    }
    if (tag == EXPORT_TAG) {
        this->exportProject();
        return;
    }
    if (tag < LEVEL_TAG_BASE) return;

    if (!this->captureFields()) return;
    auto const value = static_cast<std::size_t>(tag - LEVEL_TAG_BASE);
    auto const levelIndex = value / 3;
    auto const action = value % 3;
    if (levelIndex >= m_project.levels.size()) return;

    if (action == 0) {
        auto const current = std::find(
            DIFFICULTIES.begin(),
            DIFFICULTIES.end(),
            m_project.levels[levelIndex].difficulty
        );
        auto const next = current == DIFFICULTIES.end() || std::next(current) == DIFFICULTIES.end()
            ? DIFFICULTIES.begin()
            : std::next(current);
        m_project.levels[levelIndex].difficulty = std::string(*next);
    }
    else if (action == 1) {
        auto& stars = m_project.levels[levelIndex].stars;
        stars = stars >= 10 ? 0 : stars + 1;
    }
    else {
        auto& page = m_project.levels[levelIndex].page;
        page = page >= m_project.pageCount ? 1 : page + 1;
    }
    this->buildLevelRows();
}

} // namespace fancod::runtime
