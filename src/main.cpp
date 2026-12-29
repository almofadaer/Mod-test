#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class $modify(BuildGeodeMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) {
            return false;
        }

        auto menu = this->getChildByID("bottom-menu");
        if (!menu) {
            log::error("Build.geode: bottom-menu was not found");
            return true;
        }

        auto button = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Build"),
            this,
            menu_selector(BuildGeodeMenuLayer::onBuildGeode)
        );

        button->setID("build-geode-button"_spr);
        menu->addChild(button);
        menu->updateLayout();

        return true;
    }

    void onBuildGeode(CCObject*) {
        FLAlertLayer::create(
            "Build.geode",
            "Welcome to Build.geode!\n\n"
            "Visual Editor\n"
            "Project Manager\n"
            "Code Editor\n"
            "Components & Events\n"
            "GitHub Build & Export\n\n"
            "The workspace is being built in stages.",
            "OK"
        )->show();
    }
};
