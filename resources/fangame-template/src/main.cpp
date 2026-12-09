#include "fancod/level_menu.hpp"
#include "fancod/profile_store.hpp"
#include "fancod/gdps_url.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <km7dev.server_api/include/ServerAPIEvents.hpp>

#include <algorithm>
#include <filesystem>
#include <string>

using namespace geode::prelude;

namespace {

constexpr int CUSTOM_LOGO_TAG = 74231;

template <class Error>
std::string errorText(Error const& error) {
    if constexpr (requires { error.toString(); }) {
        return error.toString();
    }
    else {
        return std::string(error);
    }
}

void configureGdpsServer() {
    auto url = Mod::get()->getSettingValue<std::string>("gdps-url");
    if (url.find_first_not_of(" \t\r\n") == std::string::npos) return;

    auto normalized = fancod::runtime::normalizeGdpsUrl(url);
    if (!normalized) {
        log::error("GDPS address must be an http:// or https:// base URL; no custom server was selected.");
        return;
    }

    ServerAPIEvents::registerServer(*normalized, 1000);
    log::info("Using the configured GDPS server for Geometry Dash online requests.");
}

void installBundledProjectData() {
    auto const resources = Mod::get()->getResourcesDir();
    auto const projectDirectory = Mod::get()->getSaveDir() / "studio" / "current";
    std::error_code error;
    std::filesystem::create_directories(projectDirectory.string(), error);
    if (error) {
        log::error("Could not create the fan-game data directory: {}", error.message());
        return;
    }

    std::filesystem::copy(
        resources.string(),
        projectDirectory.string(),
        std::filesystem::copy_options::recursive | std::filesystem::copy_options::skip_existing,
        error
    );
    if (error) {
        log::error("Could not install bundled fan-game data: {}", error.message());
    }
}

} // namespace

class $modify(FanCodGeneratedMenu, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = CCMenu::create();
        auto levelsSprite = ButtonSprite::create(
            "Levels", "bigFont.fnt", "GJ_button_01.png", 0.7f
        );
        if (!menu || !levelsSprite) return true;

        auto levels = CCMenuItemSpriteExtra::create(
            levelsSprite,
            this,
            menu_selector(FanCodGeneratedMenu::onOpenLevels)
        );
        if (!levels) return true;

        auto const winSize = CCDirector::sharedDirector()->getWinSize();
        levels->setPosition({winSize.width * 0.24f, winSize.height * 0.32f});
        menu->addChild(levels);
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 1000);
        return true;
    }

    void onEnter() {
        MenuLayer::onEnter();
        this->applyFanGameLogo();
    }

    void applyFanGameLogo() {
        auto const logoPath = Mod::get()->getSaveDir() /
            "studio" / "current" / "assets" / "logo.png";
        auto const original = this->getChildByID("main-title");
        if (!original || !original->getParent()) return;

        auto parent = original->getParent();
        if (auto oldLogo = parent->getChildByTag(CUSTOM_LOGO_TAG)) {
            oldLogo->removeFromParentAndCleanup(true);
        }
        original->setVisible(true);

        std::error_code error;
        if (!std::filesystem::exists(logoPath.string(), error)) {
            if (error) log::warn("Could not inspect fan-game logo: {}", error.message());
            return;
        }

        auto replacement = CCSprite::create(logoPath.string().c_str());
        if (!replacement) {
            log::warn("Could not load fan-game logo: {}", logoPath.string());
            return;
        }

        auto const originalSize = original->getContentSize();
        auto const replacementSize = replacement->getContentSize();
        if (originalSize.width > 0.f && originalSize.height > 0.f &&
            replacementSize.width > 0.f && replacementSize.height > 0.f) {
            auto const scale = std::min(
                originalSize.width * original->getScaleX() / replacementSize.width,
                originalSize.height * original->getScaleY() / replacementSize.height
            );
            replacement->setScale(scale);
        }
        replacement->setPosition(original->getPosition());
        replacement->setAnchorPoint(original->getAnchorPoint());
        replacement->setTag(CUSTOM_LOGO_TAG);
        parent->addChild(replacement, original->getZOrder() + 1);
        original->setVisible(false);
    }

    void onOpenLevels(CCObject*) {
        auto scene = fancod::runtime::LevelMenu::scene();
        if (scene) CCDirector::sharedDirector()->pushScene(scene);
    }
};

$on_mod(Loaded) {
    installBundledProjectData();
    configureGdpsServer();

    auto profile = fancod::runtime::ProfileStore::open("fan-game");
    if (!profile) {
        log::error(
            "Could not open the fan-game's isolated save profile: {}",
            errorText(profile.unwrapErr())
        );
    }
}
