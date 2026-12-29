#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>

using namespace geode::prelude;

class BuildGeodeWorkspace : public CCLayerColor {
    geode::ScrollLayer* m_projectList = nullptr;
    unsigned int m_projectCount = 0;

    void addProjectEntry(char const* name, char const* detail) {
        auto entry = CCNode::create();
        entry->setContentSize({m_projectList->getScaledContentWidth() - 12.f, 34.f});

        auto title = CCLabelBMFont::create(name, "bigFont.fnt");
        title->setAnchorPoint({0, 0.5f});
        title->setPosition({8.f, 21.f});
        title->setScale(0.42f);
        entry->addChild(title);

        auto subtitle = CCLabelBMFont::create(detail, "goldFont.fnt");
        subtitle->setAnchorPoint({0, 0.5f});
        subtitle->setPosition({8.f, 8.f});
        subtitle->setScale(0.28f);
        entry->addChild(subtitle);

        m_projectList->m_contentLayer->addChild(entry);
        m_projectList->m_contentLayer->updateLayout();
    }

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
        auto panel = CCLayerColor::create({28, 34, 49, 255}, panelWidth, panelHeight);
        panel->setPosition({
            (winSize.width - panelWidth) / 2,
            (winSize.height - panelHeight) / 2
        });
        this->addChild(panel);

        auto title = CCLabelBMFont::create("BUILD.GEODE", "bigFont.fnt");
        title->setScale(0.7f);
        title->setAnchorPoint({0, 0.5f});
        title->setPosition({28, panelHeight - 38});
        panel->addChild(title);

        auto subtitle = CCLabelBMFont::create("MOD DEVELOPMENT WORKSPACE", "goldFont.fnt");
        subtitle->setScale(0.42f);
        subtitle->setAnchorPoint({0, 0.5f});
        subtitle->setPosition({30, panelHeight - 66});
        panel->addChild(subtitle);

        auto projectsTitle = CCLabelBMFont::create("PROJECTS", "bigFont.fnt");
        projectsTitle->setScale(0.42f);
        projectsTitle->setAnchorPoint({0, 0.5f});
        projectsTitle->setPosition({30, panelHeight - 100});
        panel->addChild(projectsTitle);

        auto scrollHeight = panelHeight - 170.f;
        if (scrollHeight < 90.f) scrollHeight = 90.f;
        m_projectList = geode::ScrollLayer::create({
            panelWidth - 60.f,
            scrollHeight
        });
        m_projectList->setPosition({30.f, 64.f});
        m_projectList->m_contentLayer->setLayout(
            geode::ScrollLayer::createDefaultListLayout(6.f)
        );
        panel->addChild(m_projectList);

        addProjectEntry("Mod Test", "GitHub repository: almofadaer/Mod-test");

        auto addButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Add New Project"),
            this,
            menu_selector(BuildGeodeWorkspace::onAddProject)
        );
        auto addMenu = CCMenu::createWithItem(addButton);
        addMenu->setPosition({panelWidth * 0.27f, 30.f});
        panel->addChild(addMenu);

        auto installButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Install Latest Build"),
            this,
            menu_selector(BuildGeodeWorkspace::onInstallLatest)
        );
        auto installMenu = CCMenu::createWithItem(installButton);
        installMenu->setPosition({panelWidth * 0.69f, 30.f});
        panel->addChild(installMenu);

        auto closeButton = CCMenuItemSpriteExtra::create(
            ButtonSprite::create("Close"),
            this,
            menu_selector(BuildGeodeWorkspace::onClose)
        );
        auto closeMenu = CCMenu::createWithItem(closeButton);
        closeMenu->setPosition({panelWidth - 54.f, panelHeight - 34.f});
        panel->addChild(closeMenu);

        return true;
    }

    void onAddProject(CCObject*) {
        ++m_projectCount;
        auto name = fmt::format("New Project {}", m_projectCount);
        addProjectEntry(name.c_str(), "New local project");
    }

    void onInstallLatest(CCObject*) {
        FLAlertLayer::create(
            "Install Latest Build",
            "The in-game updater is not connected yet. The next step is to add a secure GitHub build and installation flow.",
            "OK"
        )->show();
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
