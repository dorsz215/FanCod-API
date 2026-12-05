#include "fancod/level_menu.hpp"
#include "fancod/studio.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(FanCodMenuHook, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto menu = CCMenu::create();
        if (!menu) return true;
        auto browserLabel = CCLabelBMFont::create("Levels", "bigFont.fnt");
        auto studioLabel = CCLabelBMFont::create("Studio", "bigFont.fnt");
        if (!browserLabel || !studioLabel) return true;
        browserLabel->setScale(0.5f);
        studioLabel->setScale(0.5f);
        auto browser = CCMenuItemSpriteExtra::create(
            browserLabel,
            this,
            menu_selector(FanCodMenuHook::onOpenFanCod)
        );
        auto studio = CCMenuItemSpriteExtra::create(
            studioLabel,
            this,
            menu_selector(FanCodMenuHook::onOpenStudio)
        );
        if (!browser || !studio) return true;
        browser->setPosition({-44.f, 0.f});
        studio->setPosition({44.f, 0.f});
        menu->addChild(browser);
        menu->addChild(studio);
        auto const winSize = CCDirector::sharedDirector()->getWinSize();
        menu->setPosition({winSize.width / 2.f, winSize.height * 0.11f});
        this->addChild(menu, 1000);
        return true;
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
