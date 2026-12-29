#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

class BuildGeodeWorkspace : public CCLayerColor {
    geode::ScrollLayer* m_projectList = nullptr;
    unsigned int m_projectCount = 0;
    geode::async::TaskHolder<geode::utils::web::WebResponse> m_updateTask;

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
        using namespace geode::utils::web;

        FLAlertLayer::create(
            "Install Latest Build",
            "Checking the latest Build.geode release on GitHub...",
            "OK"
        )->show();

        auto request = WebRequest()
            .header("Accept", "application/vnd.github+json")
            .userAgent("Build.geode-Updater")
            .get("https://api.github.com/repos/almofadaer/Mod-test/releases/latest");

        m_updateTask.spawn(std::move(request), [this](WebResponse response) {
            if (!response.ok()) {
                FLAlertLayer::create(
                    "Update Failed",
                    "Could not contact GitHub. Check your Internet connection and try again.",
                    "OK"
                )->show();
                return;
            }

            auto parsed = response.json();
            if (!parsed) {
                FLAlertLayer::create("Update Failed", "GitHub returned an invalid release response.", "OK")->show();
                return;
            }

            auto assets = parsed.unwrap()["assets"].asArray();
            if (!assets) {
                FLAlertLayer::create("Update Failed", "The latest GitHub release has no downloadable assets.", "OK")->show();
                return;
            }

            std::string downloadURL;
            for (auto const& asset : assets.unwrap()) {
                auto name = asset["name"].asString();
                auto url = asset["browser_download_url"].asString();
                if (name && url && name.unwrap().ends_with(".geode")) {
                    downloadURL = url.unwrap();
                    break;
                }
            }

            if (downloadURL.empty()) {
                FLAlertLayer::create(
                    "Update Failed",
                    "No Android .geode package was found in the latest GitHub release.",
                    "OK"
                )->show();
                return;
            }

            FLAlertLayer::create(
                "Downloading Update",
                "The latest package was found. Downloading and installing it now...",
                "OK"
            )->show();

            auto download = WebRequest()
                .userAgent("Build.geode-Updater")
                .get(downloadURL);

            m_updateTask.spawn(std::move(download), [this](WebResponse package) {
                if (!package.ok()) {
                    FLAlertLayer::create("Update Failed", "The latest .geode package could not be downloaded.", "OK")->show();
                    return;
                }

                auto packagePath = geode::Mod::get()->getPackagePath();
                if (packagePath.empty()) {
                    FLAlertLayer::create("Install Failed", "Geode did not provide the current mod package path.", "OK")->show();
                    return;
                }

                auto installed = package.into(packagePath);
                if (!installed) {
                    FLAlertLayer::create(
                        "Install Failed",
                        "The new package could not replace the installed mod. Check Geode's folder permissions.",
                        "OK"
                    )->show();
                    return;
                }

                FLAlertLayer::create(
                    "Update Installed",
                    "Build.geode was updated successfully. Geometry Dash will restart to load the new version.",
                    "OK"
                )->show();

                geode::utils::game::restart();
            });
        });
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
