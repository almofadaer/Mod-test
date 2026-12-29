#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
struct Element {
    std::string type;
    std::string name;
    std::string value;
    bool visible = true;
};

std::string safeKey(std::string value) {
    for (auto& c : value) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) c = '_';
    }
    return value;
}
}

class BuildGeodeApp final : public CCLayer {
    enum class Page { Home, Editor, Preview, Create };
    Page m_page = Page::Home;
    std::vector<std::string> m_projects;
    std::string m_project;
    std::vector<Element> m_elements;
    int m_selected = -1;
    CCLayer* m_pageRoot = nullptr;
    geode::ScrollLayer* m_scroll = nullptr;
    async::TaskHolder<web::WebResponse> m_releaseTask;
    async::TaskHolder<web::WebResponse> m_packageTask;
    geode::TextInput* m_nameInput = nullptr;
    geode::TextInput* m_valueInput = nullptr;
    CCLayer* m_dialog = nullptr;

    std::string projectKey() const { return "bg_project_" + safeKey(m_project) + "_elements"; }

    CCMenuItemSpriteExtra* makeButton(char const* text, SEL_MenuHandler callback, int tag = 0, float scale = .52f) {
        auto sprite = ButtonSprite::create(text);
        sprite->setScale(scale);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, callback);
        item->setTag(tag);
        return item;
    }

    CCLabelBMFont* label(std::string const& text, float x, float y, float scale = .38f) {
        auto out = CCLabelBMFont::create(text.c_str(), "goldFont.fnt");
        out->setAnchorPoint({0.f, .5f});
        out->setPosition({x, y});
        out->setScale(scale);
        return out;
    }

    CCLayerColor* card(CCNode* parent, float x, float y, float w, float h, ccColor4B color = {22, 43, 69, 255}) {
        auto node = CCLayerColor::create(color, w, h);
        node->setPosition({x, y});
        parent->addChild(node);
        return node;
    }

    void saveProjects() {
        Mod::get()->setSavedValue("projects", m_projects);
        Mod::get()->saveData();
    }

    void saveElements() {
        if (m_project.empty()) return;
        std::vector<std::string> data;
        for (auto const& e : m_elements) {
            data.push_back(e.type + "|" + e.name + "|" + e.value + "|" + (e.visible ? "1" : "0"));
        }
        Mod::get()->setSavedValue(projectKey(), data);
        Mod::get()->saveData();
    }

    void loadElements() {
        m_elements.clear();
        auto data = Mod::get()->getSavedValue<std::vector<std::string>>(projectKey(), {});
        for (auto const& line : data) {
            auto a = line.find('|');
            auto b = a == std::string::npos ? a : line.find('|', a + 1);
            auto c = b == std::string::npos ? b : line.find('|', b + 1);
            if (a == std::string::npos || b == std::string::npos || c == std::string::npos) continue;
            Element e;
            e.type = line.substr(0, a);
            e.name = line.substr(a + 1, b - a - 1);
            e.value = line.substr(b + 1, c - b - 1);
            e.visible = line.substr(c + 1) != "0";
            m_elements.push_back(e);
        }
        m_selected = m_elements.empty() ? -1 : 0;
    }

    void clearPage() {
        if (m_pageRoot) {
            m_pageRoot->removeFromParentAndCleanup(true);
            m_pageRoot = nullptr;
        }
        m_scroll = nullptr;
    }

    void header(char const* section, char const* subtitle) {
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto h = card(m_pageRoot, 0, win.height - 74.f, win.width, 74.f, {13, 28, 48, 255});
        auto brand = CCLabelBMFont::create("BUILD.GEODE", "bigFont.fnt");
        brand->setAnchorPoint({0, .5f});
        brand->setPosition({24, 45});
        brand->setScale(.52f);
        h->addChild(brand);
        h->addChild(label(section, 25, 18, .30f));
        auto closeMenu = CCMenu::createWithItem(makeButton("Close", menu_selector(BuildGeodeApp::onClose), 0, .42f));
        closeMenu->setPosition({win.width - 58.f, 37.f});
        h->addChild(closeMenu);
        (void)subtitle;
    }

    void showHome() {
        m_page = Page::Home;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("PROJECT HUB", "Manage your projects");
        float margin = 22.f;
        float top = win.height - 92.f;
        float bottom = 66.f;
        float leftW = win.width * .64f;
        auto listCard = card(m_pageRoot, margin, bottom, leftW - margin, top - bottom, {25, 48, 75, 255});
        listCard->addChild(label("YOUR PROJECTS", 16, top - bottom - 23.f, .34f));
        auto listH = top - bottom - 54.f;
        auto listW = leftW - margin - 22.f;
        m_scroll = geode::ScrollLayer::create({listW, listH});
        // Geode ScrollLayer uses a centered anchor point; position its CENTER
        // inside the list card rather than placing the center at the card's corner.
        m_scroll->setPosition({12.f + listW / 2.f, 12.f + listH / 2.f});
        m_scroll->setStealingTouches(true);
        m_scroll->setCancelTouchLimit(8.f);
        listCard->addChild(m_scroll);
        constexpr float rowH = 48.f;
        auto contentH = std::max(listH, rowH * static_cast<float>(m_projects.size()));
        m_scroll->m_contentLayer->setContentSize({leftW - margin - 30.f, contentH});
        for (std::size_t i = 0; i < m_projects.size(); ++i) {
            auto row = card(m_scroll->m_contentLayer, 0, contentH - rowH * static_cast<float>(i + 1),
                leftW - margin - 34.f, 42.f, {35, 64, 94, 255});
            auto name = label(m_projects[i], 12, 21, .38f);
            auto maxW = leftW - margin - 145.f;
            if (name->getContentSize().width * name->getScale() > maxW)
                name->setScale(maxW / name->getContentSize().width);
            row->addChild(name);
            auto menu = CCMenu::createWithItem(makeButton("Edit", menu_selector(BuildGeodeApp::onEdit), static_cast<int>(i), .40f));
            menu->setPosition({leftW - margin - 66.f, 21.f});
            row->addChild(menu);
        }
        // Reposition after rows exist so GenericContentLayer updates their clipping visibility.
        m_scroll->scrollToTop();
        float rightX = leftW + 8.f;
        float rightW = win.width - rightX - margin;
        auto actions = card(m_pageRoot, rightX, bottom, rightW, top - bottom, {25, 48, 75, 255});
        actions->addChild(label("ACTIONS", 15, top - bottom - 23.f, .34f));
        auto menu = CCMenu::create();
        menu->addChild(makeButton("New Project", menu_selector(BuildGeodeApp::onNew), 0, .48f));
        menu->addChild(makeButton("Install Latest", menu_selector(BuildGeodeApp::onInstall), 0, .43f));
        menu->addChild(makeButton("About", menu_selector(BuildGeodeApp::onAbout), 0, .43f));
        menu->alignItemsVerticallyWithPadding(18.f);
        menu->setPosition({rightW / 2.f, (top - bottom) * .52f});
        actions->addChild(menu);
        auto foot = label("Create  •  Edit  •  Preview  •  Build", 24, 30, .30f);
        m_pageRoot->addChild(foot);
    }

    void showCreate() {
        m_page = Page::Create;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("NEW PROJECT", "Create a workspace");
        auto panel = card(m_pageRoot, win.width * .18f, win.height * .20f, win.width * .64f, win.height * .48f, {25, 48, 75, 255});
        panel->addChild(label("PROJECT NAME", 22, win.height * .48f - 10, .38f));
        m_nameInput = geode::TextInput::create(win.width * .48f, "My Geometry Dash Mod");
        m_nameInput->setPosition({win.width * .32f, win.height * .48f - 70.f});
        m_nameInput->setMaxCharCount(32);
        m_nameInput->setCommonFilter(geode::CommonFilter::Name);
        panel->addChild(m_nameInput);
        auto actions = CCMenu::create();
        actions->addChild(makeButton("Create", menu_selector(BuildGeodeApp::onCreate), 0, .48f));
        actions->addChild(makeButton("Back", menu_selector(BuildGeodeApp::onBackHome), 0, .48f));
        actions->alignItemsHorizontallyWithPadding(30.f);
        actions->setPosition({win.width * .32f, win.height * .20f + 45.f});
        panel->addChild(actions);
        m_nameInput->focus();
    }

    void showEditor() {
        m_page = Page::Editor;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("VISUAL EDITOR", m_project.c_str());
        auto toolbar = card(m_pageRoot, 14, win.height - 120.f, win.width - 28.f, 38.f, {25, 48, 75, 255});
        auto tools = CCMenu::create();
        tools->addChild(makeButton("+ Button", menu_selector(BuildGeodeApp::onAddButton), 0, .34f));
        tools->addChild(makeButton("+ Text", menu_selector(BuildGeodeApp::onAddText), 0, .34f));
        tools->addChild(makeButton("+ Popup", menu_selector(BuildGeodeApp::onAddPopup), 0, .34f));
        tools->addChild(makeButton("+ Toggle", menu_selector(BuildGeodeApp::onAddToggle), 0, .34f));
        tools->addChild(makeButton("+ Dropdown", menu_selector(BuildGeodeApp::onAddDropdown), 0, .34f));
        tools->addChild(makeButton("+ Slider", menu_selector(BuildGeodeApp::onAddSlider), 0, .34f));
        tools->alignItemsHorizontallyWithPadding(8.f);
        tools->setPosition({(win.width - 28.f) / 2.f, 19.f});
        toolbar->addChild(tools);

        float bodyY = 64.f, bodyH = win.height - 198.f;
        float leftW = win.width * .59f;
        auto canvas = card(m_pageRoot, 14, bodyY, leftW - 18.f, bodyH, {25, 48, 75, 255});
        canvas->addChild(label("CANVAS / ELEMENTS", 14, bodyH - 20.f, .31f));
        if (m_elements.empty()) {
            canvas->addChild(label("Add an element using the toolbar above.", 18, bodyH * .52f, .31f));
        } else {
            auto rows = CCMenu::create();
            rows->setPosition({leftW * .5f, bodyH - 52.f});
            for (std::size_t i = 0; i < m_elements.size(); ++i) {
                auto text = (static_cast<int>(i) == m_selected ? "> " : "") + m_elements[i].name;
                if (!m_elements[i].visible) text += " [hidden]";
                auto item = makeButton(text.c_str(), menu_selector(BuildGeodeApp::onSelect), static_cast<int>(i), .32f);
                rows->addChild(item);
                item->setPosition({0, -31.f * static_cast<float>(i)});
            }
            canvas->addChild(rows);
        }
        float inspectorX = leftW + 4.f;
        float inspectorW = win.width - inspectorX - 14.f;
        auto inspector = card(m_pageRoot, inspectorX, bodyY, inspectorW, bodyH, {25, 48, 75, 255});
        inspector->addChild(label("INSPECTOR", 12, bodyH - 20.f, .31f));
        if (m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_elements.size()) {
            auto const& e = m_elements[m_selected];
            inspector->addChild(label("TYPE: " + e.type, 12, bodyH - 54.f, .27f));
            inspector->addChild(label("NAME: " + e.name, 12, bodyH - 80.f, .27f));
            inspector->addChild(label("VALUE: " + e.value, 12, bodyH - 106.f, .27f));
            inspector->addChild(label(std::string("VISIBLE: ") + (e.visible ? "YES" : "NO"), 12, bodyH - 132.f, .27f));
            auto actions = CCMenu::create();
            actions->addChild(makeButton("Edit Value", menu_selector(BuildGeodeApp::onEditValue), 0, .34f));
            actions->addChild(makeButton("Toggle Visible", menu_selector(BuildGeodeApp::onToggle), 0, .34f));
            actions->addChild(makeButton("Delete", menu_selector(BuildGeodeApp::onDelete), 0, .34f));
            actions->alignItemsVerticallyWithPadding(7.f);
            actions->setPosition({inspectorW / 2.f, bodyH * .34f});
            inspector->addChild(actions);
        } else {
            inspector->addChild(label("Select an element", 12, bodyH - 58.f, .29f));
        }
        auto bottom = CCMenu::create();
        bottom->addChild(makeButton("Preview", menu_selector(BuildGeodeApp::onPreview), 0, .36f));
        bottom->addChild(makeButton("Script", menu_selector(BuildGeodeApp::onScript), 0, .36f));
        bottom->addChild(makeButton("Back to Projects", menu_selector(BuildGeodeApp::onBackHome), 0, .36f));
        bottom->alignItemsHorizontallyWithPadding(20.f);
        bottom->setPosition({win.width / 2.f, 30.f});
        m_pageRoot->addChild(bottom);
    }

    void showPreview() {
        m_page = Page::Preview;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("PREVIEW", m_project.c_str());
        auto view = card(m_pageRoot, win.width * .18f, 62.f, win.width * .64f, win.height - 160.f, {12, 25, 41, 255});
        view->addChild(label(m_project, 18, win.height - 126.f, .40f));
        float y = win.height - 164.f;
        for (auto const& e : m_elements) {
            if (!e.visible) continue;
            view->addChild(label(e.type + ": " + e.value, 22, y, .30f));
            y -= 30.f;
            if (y < 82.f) break;
        }
        auto back = CCMenu::createWithItem(makeButton("Back to Editor", menu_selector(BuildGeodeApp::onBackEditor), 0, .46f));
        back->setPosition({win.width / 2.f, 30.f});
        m_pageRoot->addChild(back);
    }

    void addElement(char const* type, char const* value) {
        Element e;
        e.type = type;
        e.name = std::string(type) + " " + std::to_string(m_elements.size() + 1);
        e.value = value;
        m_elements.push_back(e);
        m_selected = static_cast<int>(m_elements.size()) - 1;
        saveElements();
        showEditor();
    }

public:
    static BuildGeodeApp* create() {
        auto ret = new BuildGeodeApp();
        if (ret && ret->init()) { ret->autorelease(); return ret; }
        CC_SAFE_DELETE(ret);
        return nullptr;
    }

    bool init() override {
        if (!CCLayer::init()) return false;
        m_projects = Mod::get()->getSavedValue<std::vector<std::string>>("projects", {"Mod Test"});
        if (m_projects.empty()) m_projects.push_back("Mod Test");
        saveProjects();
        showHome();
        return true;
    }

    void onClose(CCObject*) { CCDirector::sharedDirector()->popScene(); }
    void onNew(CCObject*) { showCreate(); }
    void onBackHome(CCObject*) { showHome(); }
    void onCreate(CCObject*) {
        if (!m_nameInput) return;
        auto name = m_nameInput->getString();
        if (name.empty()) { FLAlertLayer::create("Name required", "Enter a project name.", "OK")->show(); return; }
        if (std::find(m_projects.begin(), m_projects.end(), name) != m_projects.end()) {
            FLAlertLayer::create("Already exists", "Choose a different project name.", "OK")->show(); return;
        }
        m_projects.push_back(name);
        saveProjects();
        m_project = name;
        m_elements.clear();
        saveElements();
        showEditor();
    }
    void onEdit(CCObject* sender) {
        auto index = static_cast<std::size_t>(sender->getTag());
        if (index >= m_projects.size()) return;
        m_project = m_projects[index];
        loadElements();
        showEditor();
    }
    void onAddButton(CCObject*) { addElement("Button", "Button"); }
    void onAddText(CCObject*) { addElement("Text", "Your text"); }
    void onAddPopup(CCObject*) { addElement("Popup", "Popup title"); }
    void onAddToggle(CCObject*) { addElement("Toggle", "On"); }
    void onAddDropdown(CCObject*) { addElement("Dropdown", "Option 1"); }
    void onAddSlider(CCObject*) { addElement("Slider", "50"); }
    void onSelect(CCObject* sender) {
        auto index = sender->getTag();
        if (index < 0 || static_cast<std::size_t>(index) >= m_elements.size()) return;
        m_selected = index;
        showEditor();
    }
    void onToggle(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) return;
        m_elements[m_selected].visible = !m_elements[m_selected].visible;
        saveElements();
        showEditor();
    }
    void onDelete(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) return;
        m_elements.erase(m_elements.begin() + m_selected);
        m_selected = m_elements.empty() ? -1 : std::min(m_selected, static_cast<int>(m_elements.size()) - 1);
        saveElements();
        showEditor();
    }
    void onEditValue(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) return;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto layer = CCLayerColor::create({10, 20, 32, 245});
        layer->setContentSize(win);
        layer->setZOrder(100);
        addChild(layer);
        auto title = CCLabelBMFont::create("EDIT ELEMENT VALUE", "bigFont.fnt");
        title->setPosition({win.width / 2.f, win.height * .65f});
        title->setScale(.48f);
        layer->addChild(title);
        m_valueInput = geode::TextInput::create(win.width * .55f, "Element value");
        m_valueInput->setPosition({win.width / 2.f, win.height * .52f});
        m_valueInput->setMaxCharCount(100);
        m_valueInput->setString(m_elements[m_selected].value);
        layer->addChild(m_valueInput);
        auto menu = CCMenu::create();
        menu->addChild(makeButton("Save", menu_selector(BuildGeodeApp::onSaveValue), 0, .46f));
        menu->addChild(makeButton("Cancel", menu_selector(BuildGeodeApp::onCancelValue), 0, .46f));
        menu->alignItemsHorizontallyWithPadding(20.f);
        menu->setPosition({win.width / 2.f, win.height * .38f});
        layer->addChild(menu);
        m_dialog = layer;
        m_valueInput->focus();
    }
    void onSaveValue(CCObject*) {
        if (m_valueInput && m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_elements.size()) {
            m_elements[m_selected].value = m_valueInput->getString();
            saveElements();
        }
        onCancelValue(nullptr);
    }
    void onCancelValue(CCObject*) {
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_valueInput = nullptr;
        showEditor();
    }
    void onPreview(CCObject*) { showPreview(); }
    void onBackEditor(CCObject*) { showEditor(); }
    void onScript(CCObject*) {
        FLAlertLayer::create("Script Editor", "The full multiline code editor is not part of this clean rebuild yet. Element editing and preview are available.", "OK")->show();
    }
    void onInstall(CCObject*) {
        FLAlertLayer::create("Install Latest", "Checking the latest Build.geode release...", "OK")->show();
        m_releaseTask.spawn(
            web::WebRequest().header("Accept", "application/vnd.github+json")
                .get("https://api.github.com/repos/almofadaer/Mod-test/releases/latest"),
            [this](web::WebResponse response) {
                if (!response.ok()) {
                    FLAlertLayer::create("Update check failed",
                        fmt::format("GitHub returned HTTP {} while checking releases.", response.code()), "OK")->show();
                    return;
                }

                auto parsed = response.json();
                if (parsed.isErr()) {
                    FLAlertLayer::create("Update check failed", "GitHub returned invalid release information.", "OK")->show();
                    return;
                }

                auto release = parsed.unwrap();
                auto tag = release["tag_name"].asString().unwrapOr("");
                if (tag.empty()) {
                    FLAlertLayer::create("Update check failed", "The latest release has no version tag.", "OK")->show();
                    return;
                }

                auto latestVersionResult = VersionInfo::parse(tag);
                if (latestVersionResult.isErr()) {
                    FLAlertLayer::create("Update check failed",
                        fmt::format("GitHub release tag '{}' is not a valid version.", tag), "OK")->show();
                    return;
                }

                auto currentVersion = Mod::get()->getVersion();
                auto latestVersion = latestVersionResult.unwrap();
                if (latestVersion <= currentVersion) {
                    FLAlertLayer::create(
                        "Already up to date",
                        fmt::format("Build.geode {} is already the latest version available ({}).",
                            currentVersion.toVString(), tag),
                        "OK"
                    )->show();
                    return;
                }

                auto expectedAsset = "almofadaer.mod-test-" + tag + ".geode";
                auto assetsResult = release["assets"].asArray();
                if (assetsResult.isErr()) {
                    FLAlertLayer::create("Download failed", "The GitHub release does not contain a valid assets list.", "OK")->show();
                    return;
                }

                std::string downloadURL;
                for (auto const& asset : assetsResult.unwrap()) {
                    auto name = asset["name"].asString().unwrapOr("");
                    if (name == expectedAsset) {
                        downloadURL = asset["browser_download_url"].asString().unwrapOr("");
                        break;
                    }
                }

                if (downloadURL.empty()) {
                    FLAlertLayer::create(
                        "Download failed",
                        fmt::format("Release {} does not contain the expected file: {}", tag, expectedAsset),
                        "OK"
                    )->show();
                    return;
                }

                FLAlertLayer::create("Downloading update",
                    fmt::format("Downloading Build.geode {}...", tag), "OK")->show();

                m_packageTask.spawn(
                    web::WebRequest().get(downloadURL),
                    [this, tag, expectedAsset](web::WebResponse package) {
                        if (!package.ok()) {
                            FLAlertLayer::create("Download failed",
                                fmt::format("GitHub returned HTTP {} while downloading {}.", package.code(), expectedAsset),
                                "OK")->show();
                            return;
                        }

                        if (package.data().empty()) {
                            FLAlertLayer::create("Download failed", "GitHub returned an empty .geode file.", "OK")->show();
                            return;
                        }

                        auto target = Mod::get()->getPackagePath();
                        auto saved = package.into(target);
                        if (saved.isErr()) {
                            FLAlertLayer::create("Install failed",
                                fmt::format("Could not save the update to the installed package path: {}", saved.unwrapErr()),
                                "OK")->show();
                            return;
                        }

                        FLAlertLayer::create(
                            "Update downloaded",
                            fmt::format("Build.geode {} was downloaded successfully. Restart Geometry Dash to load the new version.", tag),
                            "OK"
                        )->show();
                        log::info("Build.geode {} downloaded ({} bytes) to {}",
                            tag, package.data().size(), target);
                    }
                );
            }
        );
    }
    void onAbout(CCObject*) {
        FLAlertLayer::create("Build.geode", "A Geometry Dash mod project workspace. Create projects, add interface elements, edit values, and preview the layout.", "OK")->show();
    }
};

class $modify(BuildGeodeMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto menu = this->getChildByID("bottom-menu");
        if (!menu) { log::error("Build.geode: bottom-menu not found"); return true; }
        auto sprite = ButtonSprite::create("Build");
        sprite->setScale(.62f);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, menu_selector(BuildGeodeMenuLayer::onOpenBuild));
        item->setID("build-geode-button"_spr);
        menu->addChild(item);
        menu->updateLayout();
        return true;
    }
    void onOpenBuild(CCObject*) {
        auto scene = CCScene::create();
        auto app = BuildGeodeApp::create();
        if (app) {
            scene->addChild(app);
            CCDirector::sharedDirector()->pushScene(scene);
        }
    }
};
