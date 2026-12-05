#include "fancod/studio.hpp"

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
constexpr int LEVEL_TAG_BASE = 1000;
constexpr std::size_t LEVELS_PER_PAGE = 3;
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
        {"format", 1},
        {"name", project.name},
        {"modId", project.modId},
        {"developer", project.developer},
        {"mapName", project.mapName},
        {"pageCount", project.pageCount},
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
    auto background = cocos2d::CCLayerColor::create({16, 23, 39, 255});
    if (background) this->addChild(background, -1);

    auto title = cocos2d::CCLabelBMFont::create("FanCod Studio", "bigFont.fnt");
    if (title) {
        title->setScale(0.55f);
        title->setPosition({winSize.width / 2.f, winSize.height - 22.f});
        this->addChild(title);
    }

    auto menu = cocos2d::CCMenu::create();
    auto back = makeItem("Back", this, menu_selector(LevelStudio::onButton));
    if (menu && back) {
        back->setTag(BACK_TAG);
        back->setPosition({winSize.width - 34.f, winSize.height - 22.f});
        menu->addChild(back);
        menu->setPosition({0.f, 0.f});
        this->addChild(menu);
    }

    const auto halfWidth = winSize.width * 0.43f;
    m_nameInput = geode::TextInput::create(halfWidth, "Project name");
    m_modIdInput = geode::TextInput::create(halfWidth, "example.my-fan-game");
    m_developerInput = geode::TextInput::create(winSize.width * 0.86f, "Developer");
    m_mapNameInput = geode::TextInput::create(halfWidth, "Map name");
    m_pageCountInput = geode::TextInput::create(halfWidth, "Page count");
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

    m_nameInput->setPosition({winSize.width * 0.27f, winSize.height - 58.f});
    m_modIdInput->setPosition({winSize.width * 0.73f, winSize.height - 58.f});
    m_developerInput->setPosition({winSize.width / 2.f, winSize.height - 92.f});
    m_mapNameInput->setPosition({winSize.width * 0.27f, winSize.height - 126.f});
    m_pageCountInput->setPosition({winSize.width * 0.73f, winSize.height - 126.f});
    this->addChild(m_nameInput);
    this->addChild(m_modIdInput);
    this->addChild(m_developerInput);
    this->addChild(m_mapNameInput);
    this->addChild(m_pageCountInput);

    auto actionMenu = cocos2d::CCMenu::create();
    if (actionMenu) {
        actionMenu->setPosition({0.f, 0.f});
        auto icon = makeItem("Icon PNG", this, menu_selector(LevelStudio::onButton));
        auto logo = makeItem("Logo PNG", this, menu_selector(LevelStudio::onButton));
        auto import = makeItem("Import levels", this, menu_selector(LevelStudio::onButton));
        if (icon) {
            icon->setTag(PICK_ICON_TAG);
            icon->setPosition({winSize.width * 0.19f, winSize.height - 159.f});
            actionMenu->addChild(icon);
        }
        if (logo) {
            logo->setTag(PICK_LOGO_TAG);
            logo->setPosition({winSize.width * 0.50f, winSize.height - 159.f});
            actionMenu->addChild(logo);
        }
        if (import) {
            import->setTag(IMPORT_LEVELS_TAG);
            import->setPosition({winSize.width * 0.81f, winSize.height - 159.f});
            actionMenu->addChild(import);
        }
        this->addChild(actionMenu);
    }

    auto section = cocos2d::CCLabelBMFont::create(
        "Levels: difficulty / stars / page",
        "bigFont.fnt"
    );
    if (section) {
        section->setScale(0.32f);
        section->setAnchorPoint({0.f, 0.5f});
        section->setPosition({12.f, winSize.height - 188.f});
        this->addChild(section);
    }

    m_statusLabel = cocos2d::CCLabelBMFont::create("", "bigFont.fnt");
    if (m_statusLabel) {
        m_statusLabel->setScale(0.27f);
        m_statusLabel->setAnchorPoint({0.f, 0.5f});
        m_statusLabel->setPosition({12.f, 38.f});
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

    this->buildLevelRows();
    return true;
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
    auto icon = root.get<std::string>("icon");
    auto logo = root.get<std::string>("logo");
    auto levels = root.get("levels");
    if (!name || !modId || !developer || !mapName || !pageCount || !icon || !logo || !levels) {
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
        "\n\nFanCod Studio project bundle. `project.json` contains the map pages and "
        "level settings; `.gdlvl` files are in `levels/`. The PNG icon and logo are "
        "included in `assets/`; the icon is also `logo.png` for Geode metadata. "
        "Build an installable `.geode` mod with the "
        "FanCod API source and Geode SDK 6.1.0; this archive is project data, not a "
        "compiled mod package.\n"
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
    }

    this->setStatus("Exported project bundle: " + archivePath.string());
}

void LevelStudio::setStatus(std::string const& message) {
    if (m_statusLabel) m_statusLabel->setString(message.c_str());
    log::info("FanCod Studio: {}", message);
}

void LevelStudio::buildLevelRows() {
    if (m_levelMenu) m_levelMenu->removeFromParentAndCleanup(true);
    m_levelMenu = cocos2d::CCMenu::create();
    if (!m_levelMenu) return;

    auto const winSize = CCDirector::sharedDirector()->getWinSize();
    m_levelMenu->setPosition({0.f, 0.f});
    this->addChild(m_levelMenu);

    auto const begin = m_listPage * LEVELS_PER_PAGE;
    auto const end = std::min(begin + LEVELS_PER_PAGE, m_project.levels.size());
    for (auto index = begin; index < end; ++index) {
        auto const row = index - begin;
        auto const y = winSize.height - 211.f - static_cast<float>(row) * 24.f;
        auto name = cocos2d::CCLabelBMFont::create(
            safeDisplayName(m_project.levels[index].name).c_str(),
            "bigFont.fnt"
        );
        auto difficulty = makeItem(
            m_project.levels[index].difficulty,
            this,
            menu_selector(LevelStudio::onButton),
            0.25f
        );
        auto stars = makeItem(
            std::to_string(m_project.levels[index].stars) + " star",
            this,
            menu_selector(LevelStudio::onButton),
            0.25f
        );
        auto page = makeItem(
            "P" + std::to_string(m_project.levels[index].page),
            this,
            menu_selector(LevelStudio::onButton),
            0.25f
        );
        if (name) {
            name->setScale(0.29f);
            name->setPosition({winSize.width * 0.19f, y});
            this->addChild(name);
        }
        if (difficulty) {
            difficulty->setPosition({winSize.width * 0.55f, y});
            difficulty->setTag(LEVEL_TAG_BASE + static_cast<int>(index * 3));
            m_levelMenu->addChild(difficulty);
        }
        if (stars) {
            stars->setPosition({winSize.width * 0.77f, y});
            stars->setTag(LEVEL_TAG_BASE + static_cast<int>(index * 3 + 1));
            m_levelMenu->addChild(stars);
        }
        if (page) {
            page->setPosition({winSize.width * 0.93f, y});
            page->setTag(LEVEL_TAG_BASE + static_cast<int>(index * 3 + 2));
            m_levelMenu->addChild(page);
        }
    }

    auto previous = makeItem("< Levels", this, menu_selector(LevelStudio::onButton));
    if (previous && m_listPage > 0) {
        previous->setTag(PREVIOUS_TAG);
        previous->setPosition({winSize.width * 0.19f, 17.f});
        m_levelMenu->addChild(previous);
    }
    auto next = makeItem("Levels >", this, menu_selector(LevelStudio::onButton));
    if (next && end < m_project.levels.size()) {
        next->setTag(NEXT_TAG);
        next->setPosition({winSize.width * 0.42f, 17.f});
        m_levelMenu->addChild(next);
    }

    auto save = makeItem("Save", this, menu_selector(LevelStudio::onButton));
    if (save) {
        save->setTag(SAVE_TAG);
        save->setPosition({winSize.width * 0.67f, 17.f});
        m_levelMenu->addChild(save);
    }
    auto exportItem = makeItem("Export", this, menu_selector(LevelStudio::onButton));
    if (exportItem) {
        exportItem->setTag(EXPORT_TAG);
        exportItem->setPosition({winSize.width * 0.87f, 17.f});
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
