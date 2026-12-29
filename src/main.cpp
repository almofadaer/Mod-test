#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>

using namespace geode::prelude;

class BuildGeodeWorkspace : public CCLayerColor {
public:
    static BuildGeodeWorkspace* create() {
        auto layer = new BuildGeodeWorkspace();
        if (layer && layer->init()) {
            layer->autorelease();
            return layer;
        }
        CC_SAFE_DELETE(layer);
        return nullptr;
    }

    bool init() {
        auto winSize = CCDirector::sharedDirector()->getWinSize();
        if (!CCLayerColor::initWithColor({0, 0, 0, 185})) {
            return false;
        }

        auto panelWidth = winSize.width * 0.86f;
        auto panelHeight = winSize.height * 0.78f;
        auto panel = CCLayerColor::create(
            {28, 34, 49, 255},
            panelWidth,
            panelHeight
        );
        panel->setPosition({
            (winSize.width - panelWidth) / 2,
            (winSize.height - panelHeight) / 2
        });
        this->addChild(panel);

        auto title = CCLabelBMFont::create("BUILD.GEODE", "bigFont.fnt");
        title->setScale(0.7f);
        title->setAnchorPoint({0, 0.5f});
        title->setPosition({28, panelHeight - 42});
        panel->addChild(title);

        auto subtitle = CCLabelBMFont::create(
            "MOD DEVELOPMENT WORKSPACE",
            "goldFont.fnt"
        );
        subtitle->setScale(0.42f);
        subtitle->setAnchorPoint({0, 0.5f});
        subtitle->setPosition({30, panelHeight - 72});
        panel->addChild(subtitle);

        auto description = CCLabelBMFont::create(
            "Visual Editor\n"
            "Project Manager\n"
            "Code Editor\n"
            "Components & Events\n"
            "GitHub Build & Export\n\n"
            "Workspace modules are being added in stages.",
            "bigFont.fnt"
        );
        description->setScale(0.48f);
        description->setAnchorPoint({0, 1});
        description->setAlignment(kCCTextAlignmentLeft);
        description->setPosition({32, panelHeight - 125});
        panel->addChild(description);

        auto closeButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Close"),
            this,
            menu_selector(BuildGeodeWorkspace::onClose)
        );
        auto closeMenu = CCMenu::createWithItem(closeButton);
        closeMenu->setPosition({panelWidth - 58, panelHeight - 35});
        panel->addChild(closeMenu);

        return true;
    }

    void onClose(CCObject*) {
        this->removeFromParentAndCleanup(true);
    }
};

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
        auto scene = CCDirector::sharedDirector()->getRunningScene();
        if (!scene) {
            log::error("Build.geode: running scene was not found");
            return;
        }

        auto workspace = BuildGeodeWorkspace::create();
        if (workspace) {
            scene->addChild(workspace, 1000);
        }
    }
};
