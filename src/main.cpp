#include "fancod/level_menu.hpp"

#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(FanCodMenuHook, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;

        auto label = CCLabelBMFont::create("FanCod", "bigFont.fnt");
        if (!label) return true;
        label->setScale(0.5f);

        auto item = CCMenuItemSpriteExtra::create(
            label,
            this,
            menu_selector(FanCodMenuHook::onOpenFanCod)
        );
        auto menu = item ? CCMenu::create(item, nullptr) : nullptr;
        if (!menu) return true;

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
};

$on_mod(Loaded) {
    log::info("FanCod API loaded. Add .gdlvl levels under the mod save directory's levels folder.");
}
