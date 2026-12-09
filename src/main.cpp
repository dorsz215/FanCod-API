#include "fancod/level_menu.hpp"
#include "fancod/studio.hpp"
#include "fancod/ui_scale.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

#include <algorithm>
#include <filesystem>

using namespace geode::prelude;

class $modify(FanCodMenuHook, MenuLayer) {
    static constexpr int CUSTOM_LOGO_TAG = 74231;

    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = CCMenu::create();
        if (!menu) return true;
        auto browserSprite = ButtonSprite::create(
            "Levels", "bigFont.fnt", "GJ_button_01.png", 0.7f
        );
        auto studioSprite = ButtonSprite::create(
            "Studio", "bigFont.fnt", "GJ_button_01.png", 0.7f
        );
        if (!browserSprite || !studioSprite) return true;
        auto browser = CCMenuItemSpriteExtra::create(
            browserSprite,
            this,
            menu_selector(FanCodMenuHook::onOpenFanCod)
        );
        auto studio = CCMenuItemSpriteExtra::create(
            studioSprite,
            this,
            menu_selector(FanCodMenuHook::onOpenStudio)
        );
        if (!browser || !studio) return true;
        auto const winSize = CCDirector::sharedDirector()->getWinSize();
        auto const scale = fancod::runtime::uiScaleFor(winSize.width, winSize.height);
        browser->setScale(scale);
        studio->setScale(scale);
        browser->setPosition({winSize.width * 0.24f, winSize.height * 0.32f});
        studio->setPosition({winSize.width * 0.76f, winSize.height * 0.32f});
        menu->addChild(browser);
        menu->addChild(studio);
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 1000);
        return true;
    }

    void onEnter() {
        MenuLayer::onEnter();
        this->applyStudioLogo();
    }

    void applyStudioLogo() {
        auto const logoPath = Mod::get()->getSaveDir() / "studio" / "current" / "assets" / "logo.png";
        auto const original = this->getChildByID("main-title");
        if (!original || !original->getParent()) {
            log::warn("Could not find Geometry Dash's main-title node to apply the Studio logo");
            return;
        }

        auto parent = original->getParent();
        if (auto oldReplacement = parent->getChildByTag(CUSTOM_LOGO_TAG)) {
            oldReplacement->removeFromParentAndCleanup(true);
        }
        original->setVisible(true);

        std::error_code error;
        if (!std::filesystem::exists(logoPath.string(), error)) {
            if (error) log::warn("Could not inspect Studio logo: {}", error.message());
            return;
        }

        auto replacement = CCSprite::create(logoPath.string().c_str());
        if (!replacement) {
            log::warn("Could not load the selected Studio logo PNG: {}", logoPath.string());
            return;
        }

        auto const originalSize = original->getContentSize();
        auto const replacementSize = replacement->getContentSize();
        if (originalSize.width > 0.f && originalSize.height > 0.f &&
            replacementSize.width > 0.f && replacementSize.height > 0.f) {
            auto const maxWidth = originalSize.width * original->getScaleX();
            auto const maxHeight = originalSize.height * original->getScaleY();
            auto const scale = std::min(
                maxWidth / replacementSize.width,
                maxHeight / replacementSize.height
            );
            replacement->setScale(scale);
        }
        replacement->setPosition(original->getPosition());
        replacement->setAnchorPoint(original->getAnchorPoint());
        replacement->setTag(CUSTOM_LOGO_TAG);
        parent->addChild(replacement, original->getZOrder() + 1);
        original->setVisible(false);
    }

    void onOpenFanCod(CCObject*) {
        auto scene = fancod::runtime::LevelMenu::scene();
        if (scene) {
            CCDirector::sharedDirector()->pushScene(scene);
        }
    }

    void onOpenStudio(CCObject*) {
        auto scene = fancod::runtime::LevelStudio::scene();
        if (scene) {
            CCDirector::sharedDirector()->pushScene(scene);
        }
    }
};

$on_mod(Loaded) {
    log::info("FanCod API loaded. Open Studio to import levels and export a project bundle.");
}
