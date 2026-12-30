#include <Geode/Geode.hpp>
#include <alphalaneous.alphas-ui-pack/API.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/utils/web.hpp>
#include <Geode/ui/TextInput.hpp>
#include <algorithm>
#include <string>
#include <vector>
#include <sstream>

using namespace geode::prelude;

namespace {
struct Element {
    std::string type;
    std::string name;
    std::string value;
    bool visible = true;
    int parent = -1;
    float x = 18.f;
    float y = 50.f;
    float width = 112.f;
    float height = 42.f;
};

std::string jsonEscape(std::string const& value) {
    std::string out;
    for (unsigned char c : value) {
        if (c == '"' || c == '\\') { out.push_back('\\'); out.push_back(static_cast<char>(c)); }
        else if (c == '\n') out += "\\n";
        else if (c == '\r') out += "\\r";
        else if (c == '\t') out += "\\t";
        else if (c >= 0x20) out.push_back(static_cast<char>(c));
    }
    return out;
}
std::string base64Encode(std::string const& input) {
    static constexpr char table[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out; int val = 0, bits = -6;
    for (unsigned char c : input) { val = (val << 8) + c; bits += 8; while (bits >= 0) { out.push_back(table[(val >> bits) & 0x3F]); bits -= 6; } }
    if (bits > -6) out.push_back(table[((val << 8) >> (bits + 8)) & 0x3F]);
    while (out.size() % 4) out.push_back('=');
    return out;
}
std::string safeKey(std::string value) {
    for (auto& c : value) {
        if (!(std::isalnum(static_cast<unsigned char>(c)) || c == '_' || c == '-')) c = '_';
    }
    return value;
}
}

class BuildGeodeApp final : public CCLayer {
    enum class Page { Home, Editor, Preview, Create, Script, Screens, VisualCode };
    Page m_page = Page::Home;
    std::vector<std::string> m_projects;
    std::string m_project;
    std::vector<Element> m_elements;
    std::vector<std::string> m_screens;
    std::string m_activeScreen = "Main";
    int m_screenSelection = 0;
    geode::TextInput* m_screenInput = nullptr;
    bool m_renamingScreen = false;
    std::vector<std::vector<Element>> m_undoStack;
    std::vector<std::vector<Element>> m_redoStack;
    std::string m_script;
    geode::TextInput* m_scriptInput = nullptr;
    int m_selected = -1;
    CCLayer* m_pageRoot = nullptr;
    geode::ScrollLayer* m_scroll = nullptr;
    async::TaskHolder<web::WebResponse> m_releaseTask;
    async::TaskHolder<web::WebResponse> m_packageTask;
    async::TaskHolder<web::WebResponse> m_exportTask;
    geode::TextInput* m_exportName = nullptr;
    geode::TextInput* m_exportAuthor = nullptr;
    geode::TextInput* m_exportRepo = nullptr;
    bool m_exportSync = true;
    geode::TextInput* m_nameInput = nullptr;
    geode::TextInput* m_valueInput = nullptr;
    bool m_editingName = false;
    CCLayer* m_dialog = nullptr;
    alpha::ui::AdvancedScrollLayer* m_visualCanvas = nullptr;
    alpha::ui::ScrollContent* m_visualContent = nullptr;
    std::vector<std::string> m_visualBlocks;
    std::vector<CCLayerColor*> m_visualBlockNodes;
    CCLayerColor* m_visualDragNode = nullptr;
    CCPoint m_visualDragOffset = CCPointZero;
    geode::TextInput* m_visualInput = nullptr;
    int m_visualEditingIndex = -1;
    float m_visualZoom = 1.f;
    int m_fieldTargetIndex = -1;
    bool m_fieldBoolean = false;
    CCMenuItemToggler* m_fieldBoolToggle = nullptr;
    CCLayerColor* m_editorCanvas = nullptr;
    std::vector<CCLayerColor*> m_editorNodes;
    int m_editorDragIndex = -1;
    int m_editorResizeHandle = -1;
    CCPoint m_editorLastPoint = CCPointZero;
    bool m_editorGestureMoved = false;
    bool m_editorGestureRecorded = false;

    std::string projectKey() const { return "bg_project_" + safeKey(m_project) + "_screen_" + safeKey(m_activeScreen) + "_elements"; }
    std::string legacyProjectKey() const { return "bg_project_" + safeKey(m_project) + "_elements"; }
    std::string scriptKey() const { return "bg_project_" + safeKey(m_project) + "_script"; }
    std::string screensKey() const { return "bg_project_" + safeKey(m_project) + "_screens"; }

    void saveScript() {
        if (m_project.empty()) return;
        Mod::get()->setSavedValue(scriptKey(), m_script);
        Mod::get()->saveData();
    }

    void recordUndo() {
        m_undoStack.push_back(m_elements);
        if (m_undoStack.size() > 40) m_undoStack.erase(m_undoStack.begin());
        m_redoStack.clear();
    }

    CCMenuItemSpriteExtra* makeButton(char const* text, SEL_MenuHandler callback, int tag = 0, float scale = .52f) {
        auto sprite = ButtonSprite::create(text);
        sprite->setScale(scale);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, callback);
        item->setTag(tag);
        return item;
    }

    CCMenuItemSpriteExtra* makeSpriteButton(char const* frame, char const* fallback, SEL_MenuHandler callback, int tag = 0, float scale = .55f) {
        auto sprite = CCSprite::createWithSpriteFrameName(frame);
        if (!sprite) return makeButton(fallback, callback, tag, .36f);
        sprite->setScale(scale);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, callback);
        item->setTag(tag);
        return item;
    }

    CCMenuItemToggler* makeVisibleToggle(bool visible) {
        auto offSprite = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto onSprite = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        if (!offSprite || !onSprite) return nullptr;
        offSprite->setScale(.30f);
        onSprite->setScale(.30f);
        auto toggle = CCMenuItemToggler::create(offSprite, onSprite, this, menu_selector(BuildGeodeApp::onToggle));
        toggle->toggle(visible);
        return toggle;
    }

    CCMenuItemSpriteExtra* makeCloseButton() {
        // Use Geometry Dash's standard red X close-button sprite instead of a text button.
        auto sprite = CCSprite::createWithSpriteFrameName("GJ_closeBtn_001.png");
        if (!sprite) return makeButton("X", menu_selector(BuildGeodeApp::onClose), 0, .42f);
        sprite->setScale(.72f);
        return CCMenuItemSpriteExtra::create(sprite, this, menu_selector(BuildGeodeApp::onClose));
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
            data.push_back(e.type + "|" + e.name + "|" + e.value + "|" + (e.visible ? "1" : "0") + "|" + std::to_string(e.parent) + "|" + fmt::format("{:.2f}|{:.2f}|{:.2f}|{:.2f}", e.x, e.y, e.width, e.height));
        }
        Mod::get()->setSavedValue(projectKey(), data);
        Mod::get()->saveData();
    }

    void loadElements() {
        m_elements.clear();
        auto data = Mod::get()->getSavedValue<std::vector<std::string>>(projectKey(), {});
        // Migrate projects saved before Screen Manager existed.
        if (data.empty() && m_activeScreen == "Main")
            data = Mod::get()->getSavedValue<std::vector<std::string>>(legacyProjectKey(), {});
        for (auto const& line : data) {
            auto a = line.find('|');
            auto b = a == std::string::npos ? a : line.find('|', a + 1);
            auto c = b == std::string::npos ? b : line.find('|', b + 1);
            if (a == std::string::npos || b == std::string::npos || c == std::string::npos) continue;
            Element e;
            e.type = line.substr(0, a);
            e.name = line.substr(a + 1, b - a - 1);
            e.value = line.substr(b + 1, c - b - 1);
            auto d = line.find('|', c + 1);
            e.visible = line.substr(c + 1, d == std::string::npos ? d : d - c - 1) != "0";
            if (d != std::string::npos) {
                auto e2 = line.find('|', d + 1);
                try { e.parent = std::stoi(line.substr(d + 1, e2 == std::string::npos ? e2 : e2 - d - 1)); } catch (...) { e.parent = -1; }
                if (e2 != std::string::npos) {
                    std::vector<float> geometry; std::stringstream values(line.substr(e2 + 1)); std::string part;
                    while (std::getline(values, part, '|')) { try { geometry.push_back(std::stof(part)); } catch (...) { geometry.push_back(0.f); } }
                    if (geometry.size() >= 4) { e.x=geometry[0]; e.y=geometry[1]; e.width=std::max(30.f,geometry[2]); e.height=std::max(22.f,geometry[3]); }
                }
            }
            m_elements.push_back(e);
        }
        for (std::size_t i = 0; i < m_elements.size(); ++i) {
            if (m_elements[i].parent < 0 || static_cast<std::size_t>(m_elements[i].parent) >= m_elements.size() ||
                m_elements[i].parent == static_cast<int>(i)) m_elements[i].parent = -1;
        }
        m_selected = m_elements.empty() ? -1 : 0;
        if (!data.empty()) saveElements();
    }

    void loadScreens() {
        m_screens = Mod::get()->getSavedValue<std::vector<std::string>>(screensKey(), {"Main"});
        if (m_screens.empty()) m_screens.push_back("Main");
        if (std::find(m_screens.begin(), m_screens.end(), m_activeScreen) == m_screens.end())
            m_activeScreen = m_screens.front();
        Mod::get()->setSavedValue(screensKey(), m_screens);
        Mod::get()->saveData();
    }

    void saveScreens() {
        Mod::get()->setSavedValue(screensKey(), m_screens);
        Mod::get()->saveData();
    }

    void clearPage() {
        if (m_pageRoot) {
            m_pageRoot->removeFromParentAndCleanup(true);
            m_pageRoot = nullptr;
        }
        m_scroll = nullptr;
        m_visualCanvas = nullptr;
        m_editorCanvas = nullptr; m_editorNodes.clear(); m_editorDragIndex=-1; m_editorResizeHandle=-1;
        m_visualBlockNodes.clear();
        m_visualDragNode = nullptr;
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
        auto closeMenu = CCMenu::createWithItem(makeCloseButton());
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
        auto screenLabel = label("SCREEN: " + m_activeScreen, 18.f, win.height - 99.f, .27f);
        m_pageRoot->addChild(screenLabel);
        auto screenMenu = CCMenu::create();
        screenMenu->addChild(makeButton("Screens", menu_selector(BuildGeodeApp::onScreens), 0, .36f));
        screenMenu->alignItemsHorizontallyWithPadding(8.f);
        screenMenu->setPosition({win.width - 115.f, win.height - 99.f});
        m_pageRoot->addChild(screenMenu);
        auto toolbar = card(m_pageRoot, 14, win.height - 120.f, win.width - 28.f, 38.f, {25, 48, 75, 255});
        auto tools = CCMenu::create();
        tools->addChild(makeButton("+ Layer", menu_selector(BuildGeodeApp::onAddLayer), 0, .34f));
        tools->addChild(makeButton("+ Button", menu_selector(BuildGeodeApp::onAddButton), 0, .34f));
        tools->addChild(makeButton("+ Text", menu_selector(BuildGeodeApp::onAddText), 0, .34f));
        tools->addChild(makeButton("+ Popup", menu_selector(BuildGeodeApp::onAddPopup), 0, .34f));
        tools->addChild(makeButton("+ Toggle", menu_selector(BuildGeodeApp::onAddToggle), 0, .34f));
        tools->addChild(makeButton("+ Dropdown", menu_selector(BuildGeodeApp::onAddDropdown), 0, .34f));
        tools->addChild(makeButton("+ Slider", menu_selector(BuildGeodeApp::onAddSlider), 0, .34f));
        tools->addChild(makeButton("+ Scroller", menu_selector(BuildGeodeApp::onAddScroller), 0, .34f));
        tools->alignItemsHorizontallyWithPadding(8.f);
        tools->setPosition({(win.width - 28.f) / 2.f, 19.f});
        toolbar->addChild(tools);

        float bodyY = 64.f, bodyH = win.height - 198.f;
        float leftW = win.width * .59f;
        auto canvas = card(m_pageRoot, 14, bodyY, leftW - 18.f, bodyH, {25, 48, 75, 255});
        m_editorCanvas=canvas; m_editorNodes.clear();
        canvas->addChild(label("CANVAS  •  drag to move, handles to resize",14,bodyH-20.f,.27f));
        if(m_elements.empty()) canvas->addChild(label("Add an element using the toolbar above.",18,bodyH*.52f,.31f));
        else for(std::size_t i=0;i<m_elements.size();++i){
            auto const& e=m_elements[i];
            auto node=CCLayerColor::create(e.visible?(e.type=="Button"?ccColor4B{65,105,155,255}:ccColor4B{42,76,108,255}):ccColor4B{65,65,75,170},e.width,e.height);
            node->setPosition({e.x,e.y}); node->setTag(static_cast<int>(i)); canvas->addChild(node,static_cast<int>(i));
            auto caption=CCLabelBMFont::create(e.value.c_str(),"goldFont.fnt"); caption->setPosition({e.width*.5f,e.height*.5f}); caption->setScale(.25f); caption->setColor({255,255,255}); node->addChild(caption);
            auto name=CCLabelBMFont::create(e.name.c_str(),"goldFont.fnt"); name->setAnchorPoint({0.f,.5f}); name->setPosition({3.f,e.height-7.f}); name->setScale(.18f); name->setColor({220,230,245}); node->addChild(name);
            m_editorNodes.push_back(node);
            if(static_cast<int>(i)==m_selected){
                const float hs=8.f; const CCPoint hp[8]={{0,0},{e.width*.5f,0},{e.width,0},{0,e.height*.5f},{e.width,e.height*.5f},{0,e.height},{e.width*.5f,e.height},{e.width,e.height}};
                for(auto const& p:hp){auto h=CCLayerColor::create({245,220,105,255},hs,hs);h->setPosition({p.x-hs*.5f,p.y-hs*.5f});node->addChild(h,10);}
            }
        }
        float inspectorX = leftW + 4.f;
        float inspectorW = win.width - inspectorX - 14.f;
        auto inspector = card(m_pageRoot, inspectorX, bodyY, inspectorW, bodyH, {25, 48, 75, 255});
        inspector->addChild(label("INSPECTOR", 12, bodyH - 20.f, .31f));
        // Keep the Inspector content inside a clipped, scrollable viewport. Its
        // rows use the available width and shrink long labels before the action
        // controls, while the scrollbar remains visible at the panel's edge.
        float inspectorTop = bodyH - 42.f;
        float inspectorBottom = 10.f;
        float inspectorViewH = std::max(48.f, inspectorTop - inspectorBottom);
        float inspectorViewW = std::max(48.f, inspectorW - 20.f);
        auto inspectorScroll = geode::ScrollLayer::create({inspectorViewW, inspectorViewH});
        inspectorScroll->setPosition({10.f + inspectorViewW / 2.f, inspectorBottom + inspectorViewH / 2.f});
        inspectorScroll->setStealingTouches(true);
        inspectorScroll->setCancelTouchLimit(8.f);
        inspector->addChild(inspectorScroll);

        constexpr float inspectorRowH = 34.f;
        int inspectorRows = (m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_elements.size()) ? 5 : 1;
        float inspectorContentH = std::max(inspectorViewH, inspectorRowH * static_cast<float>(inspectorRows) + 12.f);
        inspectorScroll->m_contentLayer->setContentSize({inspectorViewW, inspectorContentH});
        auto addInspectorLabel = [&](std::string const& value, float y, float maxWidth, float baseScale = .25f) {
            auto text = label(value, 12.f, y, baseScale);
            float actualWidth = text->getContentSize().width * text->getScale();
            if (actualWidth > maxWidth && text->getContentSize().width > 0.f)
                text->setScale(baseScale * maxWidth / actualWidth);
            inspectorScroll->m_contentLayer->addChild(text);
        };
        auto addInspectorAction = [&](CCMenuItemSpriteExtra* item, float y) {
            auto menu = CCMenu::createWithItem(item);
            menu->setPosition({inspectorViewW - 18.f, y});
            inspectorScroll->m_contentLayer->addChild(menu);
        };
        if (m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_elements.size()) {
            auto const& e = m_elements[m_selected];
            float rowY = [&](int row) { return inspectorContentH - 18.f - inspectorRowH * static_cast<float>(row); }(0);
            float actionWidth = 40.f;
            float textMax = std::max(18.f, inspectorViewW - actionWidth - 20.f);

            addInspectorLabel("TYPE: " + e.type, rowY, inspectorViewW - 24.f, .25f);

            rowY = inspectorContentH - 18.f - inspectorRowH;
            addInspectorLabel("NAME: " + e.name, rowY, textMax, .23f);
            addInspectorAction(makeSpriteButton("GJ_editBtn_001.png", "Edit", menu_selector(BuildGeodeApp::onEditName), 0, .22f), rowY);

            rowY = inspectorContentH - 18.f - inspectorRowH * 2.f;
            addInspectorLabel("VALUE: " + e.value, rowY, textMax, .23f);
            addInspectorAction(makeSpriteButton("GJ_editBtn_001.png", "Edit", menu_selector(BuildGeodeApp::onEditValue), 0, .22f), rowY);

            rowY = inspectorContentH - 18.f - inspectorRowH * 3.f;
            addInspectorLabel("VISIBLE", rowY, textMax, .25f);
            auto visibleToggle = makeVisibleToggle(e.visible);
            if (visibleToggle) {
                auto toggleMenu = CCMenu::createWithItem(visibleToggle);
                toggleMenu->setPosition({inspectorViewW - 18.f, rowY});
                inspectorScroll->m_contentLayer->addChild(toggleMenu);
            } else {
                addInspectorAction(makeButton(e.visible ? "ON" : "OFF", menu_selector(BuildGeodeApp::onToggle), 0, .30f), rowY);
            }

            rowY = inspectorContentH - 18.f - inspectorRowH * 4.f;
            addInspectorLabel("DELETE ELEMENT", rowY, textMax, .23f);
            addInspectorAction(makeSpriteButton("GJ_trashBtn_001.png", "Del", menu_selector(BuildGeodeApp::onDelete), 0, .36f), rowY);
        } else {
            addInspectorLabel("Select an element", inspectorContentH - 24.f, inspectorViewW - 24.f, .29f);
        }
        auto inspectorBar = geode::Scrollbar::create(inspectorScroll, geode::Scrollbar::Style::GDScrollbar);
        if (inspectorBar) {
            inspectorBar->setPosition({inspectorW - 8.f, inspectorBottom + inspectorViewH / 2.f});
            inspector->addChild(inspectorBar, 5);
        }
        inspectorScroll->scrollToTop();
        auto bottom = CCMenu::create();
        bottom->addChild(makeSpriteButton("GJ_undoBtn_001.png", "Undo", menu_selector(BuildGeodeApp::onUndo), 0, .62f));
        bottom->addChild(makeSpriteButton("GJ_redoBtn_001.png", "Redo", menu_selector(BuildGeodeApp::onRedo), 0, .62f));
        bottom->addChild(makeSpriteButton("GJ_playBtn_001.png", "Preview", menu_selector(BuildGeodeApp::onPreview), 0, .34f));
        bottom->addChild(makeSpriteButton("GJ_editBtn_001.png", "Script", menu_selector(BuildGeodeApp::onScript), 0, .25f));
        bottom->addChild(makeButton("Blocks", menu_selector(BuildGeodeApp::onVisualCoding), 0, .32f));
        // Keep Export in the always-visible bottom action bar, not in the small screen header.
        bottom->addChild(makeButton("EXPORT", menu_selector(BuildGeodeApp::onOpenExport), 0, .42f));
        bottom->addChild(makeSpriteButton("GJ_backBtn_001.png", "Back", menu_selector(BuildGeodeApp::onBackHome), 0, .28f));
        bottom->alignItemsHorizontallyWithPadding(13.f);
        bottom->setPosition({win.width / 2.f, 30.f});
        m_pageRoot->addChild(bottom);
        // The spatial editor owns one-by-one touches for canvas selection, dragging, and resizing.
        setTouchEnabled(true);
        setTouchMode(kCCTouchesOneByOne);
    }

    void showPreview() {
        m_page = Page::Preview;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("PREVIEW", m_project.c_str());

        // Use the same logical coordinate space as the Visual Editor canvas.
        // The preview only scales that canvas to fit; it does not rearrange
        // elements into a list or replace their saved dimensions.
        float sourceW = std::max(1.f, win.width * .59f - 18.f);
        float sourceH = std::max(1.f, win.height - 198.f);
        float viewX = win.width * .18f;
        float viewY = 62.f;
        float viewW = win.width * .64f;
        float viewH = win.height - 160.f;
        auto view = card(m_pageRoot, viewX, viewY, viewW, viewH, {12, 25, 41, 255});
        view->addChild(label(m_project, 18.f, viewH - 24.f, .40f));

        float availableW = std::max(1.f, viewW - 28.f);
        float availableH = std::max(1.f, viewH - 58.f);
        float previewScale = std::min(availableW / sourceW, availableH / sourceH);
        float renderedW = sourceW * previewScale;
        float renderedH = sourceH * previewScale;

        auto canvas = CCLayer::create();
        canvas->setContentSize({sourceW, sourceH});
        canvas->setAnchorPoint({0.f, 0.f});
        canvas->setScale(previewScale);
        canvas->setPosition({(viewW - renderedW) * .5f, (viewH - 42.f - renderedH) * .5f});
        view->addChild(canvas);

        std::vector<CCNode*> previewNodes(m_elements.size(), nullptr);
        for (std::size_t elementIndex = 0; elementIndex < m_elements.size(); ++elementIndex) {
            auto const& e = m_elements[elementIndex];
            if (!e.visible) continue;

            CCNode* elementNode = nullptr;
            if (e.type == "Scroller") {
                auto scrollNode = geode::ScrollLayer::create({e.width, e.height});
                scrollNode->setAnchorPoint({0.f, 0.f});
                scrollNode->setStealingTouches(true);
                scrollNode->setCancelTouchLimit(8.f);
                scrollNode->m_contentLayer->setContentSize({e.width, e.height * 2.f});
                auto contentBg = CCLayerColor::create({35, 64, 94, 255}, e.width, e.height * 2.f);
                contentBg->setPosition({0.f, 0.f});
                scrollNode->m_contentLayer->addChild(contentBg, -1);
                auto contentLabel = label(e.value, 8.f, e.height * 2.f - 20.f, .28f);
                scrollNode->m_contentLayer->addChild(contentLabel);
                auto hint = label("ScrollLayer", 8.f, e.height * 2.f - 48.f, .23f);
                scrollNode->m_contentLayer->addChild(hint);
                elementNode = scrollNode;
            } else {
                auto elementLayer = CCLayer::create();
                elementLayer->setContentSize({e.width, e.height});
                elementLayer->setAnchorPoint({0.f, 0.f});
                auto bgColor = e.type == "Popup" ? ccColor4B{45, 70, 100, 255} :
                    e.type == "Button" ? ccColor4B{65, 105, 155, 255} :
                    ccColor4B{35, 64, 94, 255};
                auto bg = CCLayerColor::create(bgColor, e.width, e.height);
                elementLayer->addChild(bg, -1);

                if (e.type == "Button") {
                    auto buttonSprite = ButtonSprite::create(e.value.c_str());
                    float maxW = std::max(1.f, e.width - 12.f);
                    float maxH = std::max(1.f, e.height - 8.f);
                    float buttonScale = std::min(.42f, std::min(maxW / std::max(1.f, buttonSprite->getContentSize().width),
                                                               maxH / std::max(1.f, buttonSprite->getContentSize().height)));
                    buttonSprite->setScale(buttonScale);
                    auto button = CCMenuItemSpriteExtra::create(buttonSprite, this, menu_selector(BuildGeodeApp::onPreviewElement));
                    button->setTag(static_cast<int>(elementIndex));
                    auto menu = CCMenu::createWithItem(button);
                    menu->setPosition({e.width * .5f, e.height * .5f});
                    elementLayer->addChild(menu);
                } else if (e.type == "Text") {
                    auto textNode = CCLabelBMFont::create(e.value.c_str(), "goldFont.fnt");
                    textNode->setPosition({e.width * .5f, e.height * .5f});
                    float textScale = std::min(.32f, std::min((e.width - 8.f) / std::max(1.f, textNode->getContentSize().width),
                                                              (e.height - 4.f) / std::max(1.f, textNode->getContentSize().height)));
                    textNode->setScale(std::max(.05f, textScale));
                    elementLayer->addChild(textNode);
                } else if (e.type == "Toggle") {
                    auto off = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
                    auto on = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
                    if (off && on) {
                        off->setScale(.42f);
                        on->setScale(.42f);
                        auto toggle = CCMenuItemToggler::create(off, on, this, menu_selector(BuildGeodeApp::onPreviewElement));
                        toggle->setTag(static_cast<int>(elementIndex));
                        auto menu = CCMenu::createWithItem(toggle);
                        menu->setPosition({e.width * .5f, e.height * .5f});
                        elementLayer->addChild(menu);
                    } else {
                        auto fallback = makeButton(e.value.c_str(), menu_selector(BuildGeodeApp::onPreviewElement), static_cast<int>(elementIndex), .34f);
                        auto menu = CCMenu::createWithItem(fallback);
                        menu->setPosition({e.width * .5f, e.height * .5f});
                        elementLayer->addChild(menu);
                    }
                } else if (e.type == "Dropdown") {
                    auto option = makeButton(e.value.c_str(), menu_selector(BuildGeodeApp::onPreviewElement), static_cast<int>(elementIndex), .34f);
                    auto menu = CCMenu::createWithItem(option);
                    menu->setPosition({e.width * .5f, e.height * .5f});
                    elementLayer->addChild(menu);
                } else if (e.type == "Popup") {
                    auto popupText = label(e.value, 8.f, e.height * .5f, .25f);
                    elementLayer->addChild(popupText);
                } else if (e.type == "Slider") {
                    auto trackW = std::max(1.f, e.width - 40.f);
                    auto track = CCLayerColor::create({90, 110, 135, 255}, trackW, 5.f);
                    track->setPosition({20.f, std::max(2.f, e.height * .5f - 2.5f)});
                    elementLayer->addChild(track);
                    auto knob = CCLayerColor::create({240, 190, 70, 255}, 12.f, 18.f);
                    float value = 50.f;
                    try { value = std::stof(e.value); } catch (...) {}
                    value = std::max(0.f, std::min(100.f, value));
                    knob->setPosition({20.f + trackW * value / 100.f - 6.f, std::max(0.f, e.height * .5f - 9.f)});
                    elementLayer->addChild(knob);
                } else if (e.type == "Layer") {
                    elementLayer->addChild(label("CCLayer", 8.f, e.height * .5f, .25f));
                }
                elementNode = elementLayer;
            }

            if (!elementNode) continue;
            previewNodes[elementIndex] = elementNode;
            elementNode->setPosition({e.x, e.y});

            // Preserve saved parent relationships. Coordinates are converted
            // from the editor's absolute canvas space into the parent's space.
            if (e.parent >= 0 && static_cast<std::size_t>(e.parent) < elementIndex &&
                previewNodes[static_cast<std::size_t>(e.parent)] &&
                m_elements[static_cast<std::size_t>(e.parent)].visible) {
                auto parentIndex = static_cast<std::size_t>(e.parent);
                auto const& parentElement = m_elements[parentIndex];
                auto localPosition = CCPoint{e.x - parentElement.x, e.y - parentElement.y};
                if (parentElement.type == "Scroller") {
                    auto parentScroll = typeinfo_cast<geode::ScrollLayer*>(previewNodes[parentIndex]);
                    if (parentScroll) {
                        parentScroll->m_contentLayer->addChild(elementNode);
                        elementNode->setPosition({localPosition.x, localPosition.y});
                    } else {
                        canvas->addChild(elementNode);
                    }
                } else {
                    previewNodes[parentIndex]->addChild(elementNode);
                    elementNode->setPosition(localPosition);
                }
            } else {
                canvas->addChild(elementNode);
            }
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
        if (m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_elements.size() &&
            (m_elements[m_selected].type == "Layer" || m_elements[m_selected].type == "Scroller"))
            e.parent = m_selected;
        recordUndo();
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
        m_screens = {"Main"};
        m_activeScreen = "Main";
        saveScreens();
        m_elements.clear();
        m_script.clear();
        m_undoStack.clear();
        m_redoStack.clear();
        saveElements();
        saveScript();
        showEditor();
    }
    void onEdit(CCObject* sender) {
        auto index = static_cast<std::size_t>(sender->getTag());
        if (index >= m_projects.size()) return;
        m_project = m_projects[index];
        m_activeScreen = "Main";
        loadScreens();
        loadElements();
        m_script = Mod::get()->getSavedValue<std::string>(scriptKey(), "");
        m_undoStack.clear();
        m_redoStack.clear();
        showEditor();
    }
    void onAddLayer(CCObject*) { addElement("Layer", "Layer"); }
    void onAddButton(CCObject*) { addElement("Button", "Button"); }
    void onAddText(CCObject*) { addElement("Text", "Your text"); }
    void onAddPopup(CCObject*) { addElement("Popup", "Popup title"); }
    void onAddToggle(CCObject*) { addElement("Toggle", "On"); }
    void onAddDropdown(CCObject*) { addElement("Dropdown", "Option 1"); }
    void onAddSlider(CCObject*) { addElement("Slider", "50"); }
    void onAddScroller(CCObject*) { addElement("Scroller", "Scrollable content"); }
    void onSelect(CCObject* sender) {
        auto index = sender->getTag();
        if (index < 0 || static_cast<std::size_t>(index) >= m_elements.size()) return;
        m_selected = index;
        showEditor();
    }
    void onToggle(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) return;
        recordUndo();
        m_elements[m_selected].visible = !m_elements[m_selected].visible;
        saveElements();
        showEditor();
    }
    void onDelete(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) return;
        recordUndo();
        auto removed = m_selected;
        m_elements.erase(m_elements.begin() + removed);
        for (auto& element : m_elements) {
            if (element.parent == removed) element.parent = -1;
            else if (element.parent > removed) --element.parent;
        }
        m_selected = m_elements.empty() ? -1 : std::min(removed, static_cast<int>(m_elements.size()) - 1);
        saveElements();
        showEditor();
    }
    void openElementTextEditor(bool editName) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) return;
        m_editingName = editName;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto layer = CCLayerColor::create({10, 20, 32, 245});
        layer->setContentSize(win);
        layer->setZOrder(100);
        addChild(layer);
        auto title = CCLabelBMFont::create(editName ? "EDIT ELEMENT NAME" : "EDIT ELEMENT VALUE", "bigFont.fnt");
        title->setPosition({win.width / 2.f, win.height * .65f});
        title->setScale(.48f);
        layer->addChild(title);
        m_valueInput = geode::TextInput::create(win.width * .55f, editName ? "Element name" : "Element value");
        m_valueInput->setPosition({win.width / 2.f, win.height * .52f});
        m_valueInput->setMaxCharCount(100);
        m_valueInput->setString(editName ? m_elements[m_selected].name : m_elements[m_selected].value);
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
    void onEditValue(CCObject*) { openElementTextEditor(false); }
    void onEditName(CCObject*) { openElementTextEditor(true); }

    void onSaveValue(CCObject*) {
        if (m_valueInput && m_selected >= 0 && static_cast<std::size_t>(m_selected) < m_elements.size()) {
            auto edited = m_valueInput->getString();
            if (edited.empty()) {
                FLAlertLayer::create("Invalid value", "This property cannot be empty.", "OK")->show();
                return;
            }
            recordUndo();
            if (m_editingName) m_elements[m_selected].name = edited;
            else m_elements[m_selected].value = edited;
            saveElements();
        }
        onCancelValue(nullptr);
    }
    void onCancelValue(CCObject*) {
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_valueInput = nullptr;
        m_editingName = false;
        showEditor();
    }
    void onOpenExport(CCObject*) {
        if (m_project.empty()) { FLAlertLayer::create("Export", "Open a project before exporting it.", "OK")->show(); return; }
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto layer = CCLayerColor::create({10,20,32,245}); layer->setContentSize(win); layer->setZOrder(100); addChild(layer);
        auto panel = card(layer, win.width*.12f, win.height*.12f, win.width*.76f, win.height*.76f, {25,48,75,255});
        panel->addChild(label("EXPORT PROJECT",18,win.height*.76f-35.f,.42f));
        panel->addChild(label("Mod name",18,win.height*.76f-83.f,.28f));
        m_exportName=geode::TextInput::create(win.width*.60f,"Mod name"); m_exportName->setPosition({win.width*.38f,win.height*.76f-112.f}); m_exportName->setMaxCharCount(64); m_exportName->setString(m_project); panel->addChild(m_exportName);
        panel->addChild(label("Mod author",18,win.height*.76f-151.f,.28f));
        m_exportAuthor=geode::TextInput::create(win.width*.60f,"Mod author"); m_exportAuthor->setPosition({win.width*.38f,win.height*.76f-180.f}); m_exportAuthor->setMaxCharCount(64); panel->addChild(m_exportAuthor);
        panel->addChild(label("GitHub Repository (owner/repo)",18,win.height*.76f-219.f,.28f));
        m_exportRepo=geode::TextInput::create(win.width*.60f,"owner/repository"); m_exportRepo->setPosition({win.width*.38f,win.height*.76f-248.f}); m_exportRepo->setMaxCharCount(120); panel->addChild(m_exportRepo);
        panel->addChild(label("Sync project files to GitHub",18,win.height*.76f-291.f,.28f));
        auto off=CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png"); auto on=CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        if(off&&on){off->setScale(.30f);on->setScale(.30f);auto sm=CCMenu::createWithItem(CCMenuItemToggler::create(off,on,this,menu_selector(BuildGeodeApp::onExportSyncToggle)));sm->setPosition({win.width*.72f,win.height*.76f-291.f});panel->addChild(sm);}
        auto actions=CCMenu::create(); actions->addChild(makeButton("Cancel",menu_selector(BuildGeodeApp::onCancelExport),0,.44f)); actions->addChild(makeButton("Export",menu_selector(BuildGeodeApp::onExport),0,.44f)); actions->alignItemsHorizontallyWithPadding(24.f); actions->setPosition({win.width*.38f,win.height*.12f+34.f}); panel->addChild(actions);
        m_dialog=layer;
    }
    void onExportSyncToggle(CCObject*) { m_exportSync=!m_exportSync; }
    void onCancelExport(CCObject*) { if(m_dialog){m_dialog->removeFromParentAndCleanup(true);m_dialog=nullptr;} m_exportName=nullptr;m_exportAuthor=nullptr;m_exportRepo=nullptr; }
    void onExport(CCObject*) {
        if(!m_exportName||!m_exportAuthor||!m_exportRepo)return;
        auto modName=m_exportName->getString(), author=m_exportAuthor->getString(), repo=m_exportRepo->getString();
        auto slash=repo.find('/');
        if(modName.empty()||author.empty()||slash==std::string::npos||slash==0||slash+1>=repo.size()||repo.find('/',slash+1)!=std::string::npos){FLAlertLayer::create("Export","Enter a mod name, author, and GitHub repository in owner/repo format.","OK")->show();return;}
        if(!m_exportSync){FLAlertLayer::create("Export","Enable Sync to GitHub to build a .geode remotely.","OK")->show();return;}
        auto token=Mod::get()->getSettingValue<std::string>("github-token");
        if(token.empty()){FLAlertLayer::create("GitHub Token required","Open Build.geode settings and enter your token. It is sent only to api.github.com over HTTPS and is never included in the exported project.","OK")->show();return;}
        for(char c:repo) if(!(std::isalnum(static_cast<unsigned char>(c))||c=='-'||c=='_'||c=='.'||c=='/')){FLAlertLayer::create("Invalid repository","Use only owner/repository, without a URL or extra path.","OK")->show();return;}
        std::string payload="{\"project\":\""+jsonEscape(m_project)+"\",\"modName\":\""+jsonEscape(modName)+"\",\"author\":\""+jsonEscape(author)+"\",\"screen\":\""+jsonEscape(m_activeScreen)+"\",\"elements\":[";
        for(std::size_t i=0;i<m_elements.size();++i){auto const&e=m_elements[i];if(i)payload+=",";payload+="{\"type\":\""+jsonEscape(e.type)+"\",\"name\":\""+jsonEscape(e.name)+"\",\"value\":\""+jsonEscape(e.value)+"\",\"visible\":"+std::string(e.visible?"true":"false")+",\"x\":"+fmt::format("{:.2f}",e.x)+",\"y\":"+fmt::format("{:.2f}",e.y)+",\"width\":"+fmt::format("{:.2f}",e.width)+",\"height\":"+fmt::format("{:.2f}",e.height)+"}";}
        payload+="],\"script\":\""+jsonEscape(m_script)+"\"}";
        auto agent=fmt::format("Build.geode/{}",Mod::get()->getVersion().toVString()); auto headers=[token,agent](web::WebRequest request){return request.userAgent(agent).header("Accept","application/vnd.github+json").header("X-GitHub-Api-Version","2022-11-28").header("Authorization","Bearer "+token).header("Content-Type","application/json");};
        auto workflowText=std::string(R"BGEOF(name: Build exported Geode mod
on:
  workflow_dispatch:
permissions:
  contents: write
jobs:
  build-export:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v4
      - name: Generate Geode project from Build.geode manifest
        env:
          RUN_NUMBER: ${{ github.run_number }}
        run: |
          python3 - <<'PY'
          import json, os, re, pathlib
          manifest_path = pathlib.Path("build-geode-export/project.json")
          if not manifest_path.exists():
              raise SystemExit("Missing build-geode-export/project.json")
          data = json.loads(manifest_path.read_text(encoding="utf-8"))
          def ident(s):
              s = re.sub(r"[^a-zA-Z0-9_]+", "_", s.strip().lower()).strip("_")
              return s or "exported_mod"
          author = ident(data.get("author", "creator"))
          slug = ident(data.get("modName", "exported_mod"))
          mod_id = (author + "." + slug)[:64]
          version = "v1.0." + os.environ.get("RUN_NUMBER", "1")
          pathlib.Path("src").mkdir(exist_ok=True)
          pathlib.Path("mod.json").write_text(json.dumps({
              "$schema":"https://raw.githubusercontent.com/geode-sdk/geode/main/mod.schema.json",
              "geode":"6.2.0","gd":{"android":"2.2091"},
              "id":mod_id,"name":data.get("modName","Exported Mod")[:64],
              "version":version,"developer":data.get("author","Unknown")[:64],
              "description":"Generated with Build.geode."
          },ensure_ascii=False,indent=2)+"\n",encoding="utf-8")
          pathlib.Path("CMakeLists.txt").write_text("""cmake_minimum_required(VERSION 3.21)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
project(ExportedMod VERSION 1.0.0)
file(GLOB_RECURSE SOURCES src/*.cpp)
add_library(${PROJECT_NAME} SHARED ${SOURCES})
if (NOT DEFINED ENV{GEODE_SDK})
  message(FATAL_ERROR "GEODE_SDK is not set")
endif()
add_subdirectory($ENV{GEODE_SDK} ${CMAKE_CURRENT_BINARY_DIR}/geode)
setup_geode_mod(${PROJECT_NAME})
""", encoding="utf-8")
          items=[]
          for e in data.get("elements",[]):
              if not e.get("visible",True): continue
              def cppstr(v): return json.dumps(str(v),ensure_ascii=True)
              items.append("    {"+", ".join([cppstr(e.get("type","Text")),cppstr(e.get("name","Element")),cppstr(e.get("value","")), "true",
                  f"{float(e.get('x',18)):.2f}f",f"{float(e.get('y',50)):.2f}f",f"{max(24,float(e.get('width',112))):.2f}f",f"{max(20,float(e.get('height',42))):.2f}f"] )+"},")
          arr="\n".join(items) if items else '    {"Text","Empty","No visible elements",true,20.f,20.f,160.f,36.f},'
          cpp = r'''#include <Geode/Geode.hpp>
          #include <Geode/modify/MenuLayer.hpp>
          #include <algorithm>
          using namespace geode::prelude;
          namespace {
          struct ExportItem { const char* type; const char* name; const char* value; bool visible; float x,y,w,h; };
          static ExportItem const kItems[] = {
          __ITEMS__
          };
          class ExportedProjectLayer final : public CCLayer {
          public:
              bool init() override {
                  if (!CCLayer::init()) return false;
                  auto win = CCDirector::sharedDirector()->getWinSize();
                  auto bg = CCLayerColor::create({18, 30, 48, 245}, win.width, win.height);
                  this->addChild(bg);
                  auto title = CCLabelBMFont::create("__TITLE__", "bigFont.fnt");
                  title->setPosition({win.width/2.f, win.height-45.f}); title->setScale(.45f); this->addChild(title);
                  for (auto const& item : kItems) {
                      if (!item.visible) continue;
                      auto box = CCLayerColor::create(
                          std::string(item.type) == "Button" ? ccColor4B{55,105,165,255} : ccColor4B{42,72,102,255},
                          item.w, item.h);
                      box->setPosition({item.x,item.y}); this->addChild(box);
                      auto label = CCLabelBMFont::create(item.value, "goldFont.fnt");
                      label->setPosition({item.w/2.f,item.h/2.f}); label->setScale(.25f); box->addChild(label);
                      auto name = CCLabelBMFont::create(item.name, "goldFont.fnt");
                      name->setAnchorPoint({0.f,.5f}); name->setPosition({3.f,item.h-7.f}); name->setScale(.18f); box->addChild(name);
                  }
                  auto close = CCMenu::createWithItem(CCMenuItemSpriteExtra::create(
                      ButtonSprite::create("Close"), this, menu_selector(ExportedProjectLayer::onClose)));
                  close->setPosition({win.width-48.f,win.height-42.f}); this->addChild(close);
                  return true;
              }
              void onClose(CCObject*) { this->removeFromParentAndCleanup(true); }
              CREATE_FUNC(ExportedProjectLayer);
          };
          }
          class $modify(ExportedProjectMenuLayer, MenuLayer) {
          public:
              bool init() {
                  if (!MenuLayer::init()) return false;
                  auto menu = this->getChildByID("bottom-menu");
                  if (menu) {
                      auto item = CCMenuItemSpriteExtra::create(ButtonSprite::create("Open __BUTTON__"),
                          this, menu_selector(ExportedProjectMenuLayer::onOpenExported));
                      item->setID("build-geode-export-open");
                      menu->addChild(item);
                      menu->updateLayout();
                  }
                  return true;
              }
              void onOpenExported(CCObject*) {
                  auto layer = ExportedProjectLayer::create();
                  if (layer) this->addChild(layer, 1000);
              }
          };
          '''
          cpp=cpp.replace("__ITEMS__",arr).replace('"__TITLE__"',cppstr(data.get("modName","Exported Mod"))).replace('"Open __BUTTON__"',cppstr("Open "+data.get("modName","Mod")))
          pathlib.Path("src/main.cpp").write_text(cpp,encoding="utf-8")
          print("Generated",mod_id,version,"with",len(items),"visible elements")
          PY
      - name: Build Android 64-bit .geode
        id: build
        uses: geode-sdk/build-geode-mod@main
        with:
          target: Android64
      - name: Prepare package
        id: package
        run: |
          BUILD_DIR="${{ steps.build.outputs.build-output }}"
          FILE="$(find "$BUILD_DIR" -type f -name '*.geode' -print -quit)"
          test -n "$FILE"
          VERSION="$(jq -r '.version' mod.json)"
          OUT="$BUILD_DIR/$(jq -r '.id' mod.json)-$VERSION.geode"
          cp "$FILE" "$OUT"
          echo "file=$OUT" >> "$GITHUB_OUTPUT"
      - uses: actions/upload-artifact@v4
        with:
          name: Exported-Geode-Android64
          path: ${{ steps.package.outputs.file }}
          if-no-files-found: error
      - name: Publish release
        env:
          GH_TOKEN: ${{ github.token }}
        run: |
          VERSION="$(jq -r '.version' mod.json)"
          gh release create "$VERSION" "${{ steps.package.outputs.file }}" --title "$(jq -r '.name' mod.json) $VERSION" --notes "Generated by Build.geode." --latest
)BGEOF");
        auto workflowBody="{\"message\":\"Build.geode: install export builder workflow\",\"content\":\""+base64Encode(workflowText)+"\"}";
        auto workflowURL="https://api.github.com/repos/"+repo+"/contents/.github/workflows/build-geode-export.yml";
        FLAlertLayer::create("Export","Installing the build workflow and uploading your project. GitHub will compile and publish the .geode.","OK")->show();
        m_exportTask.spawn(headers(web::WebRequest().bodyString(workflowBody)).put(workflowURL),[this,repo,token,payload,headers](web::WebResponse workflowResult) mutable {
            if(!workflowResult.ok()){FLAlertLayer::create("Workflow setup failed",fmt::format("Could not install build-geode-export.yml (HTTP {}). Check Contents: Read and write and Workflow permissions. If this file already exists, remove it or update it first.",workflowResult.code()),"OK")->show();return;}
            auto path="build-geode-export/project.json";
            auto manifestBody="{\"message\":\"Build.geode: export project\",\"content\":\""+base64Encode(payload)+"\"}";
            auto manifestURL="https://api.github.com/repos/"+repo+"/contents/"+path;
            m_exportTask.spawn(headers(web::WebRequest().bodyString(manifestBody)).put(manifestURL),[this,repo,token,headers](web::WebResponse manifestResult) mutable {
                if(!manifestResult.ok()){FLAlertLayer::create("Project upload failed",fmt::format("GitHub returned HTTP {} while uploading project.json. Check Contents: Read and write.",manifestResult.code()),"OK")->show();return;}
                auto dispatchBody="{\"ref\":\"main\"}";
                auto dispatchURL="https://api.github.com/repos/"+repo+"/actions/workflows/build-geode-export.yml/dispatches";
                m_exportTask.spawn(headers(web::WebRequest().bodyString(dispatchBody)).post(dispatchURL),[this](web::WebResponse result){
                    if(!result.ok()){FLAlertLayer::create("Build request failed",fmt::format("Project uploaded, but GitHub returned HTTP {} when starting the build. Check Actions: Read and write.",result.code()),"OK")->show();return;}
                    FLAlertLayer::create("Build started","GitHub accepted the build request. The workflow will generate the Geode project, compile the Android64 .geode, upload an artifact, and publish a release in the destination repository. Check Actions in that repository for the result.","OK")->show();
                });
            });
        });
    }
    void onPreview(CCObject*) { showPreview(); }
    void onPreviewElement(CCObject* sender) {
        auto index = sender ? sender->getTag() : -1;
        if (index < 0 || static_cast<std::size_t>(index) >= m_elements.size()) return;
        // A button press runs the commands immediately following its event
        // declaration, stopping at the next event declaration.
        std::istringstream scriptLines(m_script);
        std::string line;
        bool inHandler = false;
        bool changed = false;
        auto next = m_elements;
        while (std::getline(scriptLines, line)) {
            auto first = line.find_first_not_of(" \\t\\r");
            if (first == std::string::npos) continue;
            std::istringstream cmd(line.substr(first));
            std::string op, kind;
            cmd >> op;
            if (op == "event") {
                cmd >> kind;
                int target = -1;
                cmd >> target;
                if (inHandler) break;
                inHandler = (kind == "button_pressed" && target == index);
                continue;
            }
            if (!inHandler || op == "#") continue;
            if (op == "set" || op == "rename" || op == "visible" || op == "bool" || op == "object") {
                int target = -1;
                cmd >> target;
                if (!cmd || target < 0 || static_cast<std::size_t>(target) >= next.size()) continue;
                if (op == "object") {
                    int source = -1;
                    cmd >> source;
                    if (!cmd || source < 0 || static_cast<std::size_t>(source) >= next.size()) continue;
                    next[target].value = "object:" + next[source].name;
                    changed = true;
                    continue;
                }
                std::string value;
                std::getline(cmd, value);
                auto start = value.find_first_not_of(" \\t");
                if (start == std::string::npos) continue;
                value = value.substr(start);
                if (op == "set") next[target].value = value;
                else if (op == "rename") next[target].name = value;
                else if (op == "bool") {
                    if (value != "true" && value != "false") continue;
                    next[target].value = value;
                } else if (value == "true" || value == "false") next[target].visible = value == "true";
                changed = true;
            } else if (op == "redirect") {
                std::string destination;
                std::getline(cmd, destination);
                auto start = destination.find_first_not_of(" \\t");
                if (start != std::string::npos) {
                    destination = destination.substr(start);
                    if (std::find(m_screens.begin(), m_screens.end(), destination) != m_screens.end()) {
                        m_activeScreen = destination;
                        saveScreens();
                        loadElements();
                        showPreview();
                        return;
                    }
                }
            }
        }
        if (changed) {
            recordUndo();
            m_elements = std::move(next);
            saveElements();
            showPreview();
        } else {
            FLAlertLayer::create(m_elements[index].name.c_str(), m_elements[index].value.c_str(), "OK")->show();
        }
    }
    void onBackEditor(CCObject*) { showEditor(); }
    void onScript(CCObject*) {
        m_page = Page::Script;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("SCRIPT EDITOR", m_project.c_str());
        auto panel = card(m_pageRoot, 18.f, 66.f, win.width - 36.f, win.height - 156.f, {12, 25, 41, 255});
        panel->addChild(label("PROJECT SCRIPT  •  one command per line", 14.f, win.height - 112.f, .28f));
        auto help = CCMenu::createWithItem(makeButton("i", menu_selector(BuildGeodeApp::onScriptHelp), 0, .30f));
        help->setPosition({win.width - 62.f, win.height - 112.f});
        panel->addChild(help);
        m_scriptInput = geode::TextInput::createMultiline(
            {win.width - 66.f, win.height - 230.f}, "Write commands here..."
        );
        m_scriptInput->setMaxCharCount(16000);
        m_scriptInput->setWrap(true);
        m_scriptInput->setString(m_script);
        m_scriptInput->setPosition({(win.width - 36.f) / 2.f, (win.height - 156.f) / 2.f - 8.f});
        panel->addChild(m_scriptInput);
        panel->addChild(label("Commands: set INDEX VALUE | rename INDEX NAME | visible INDEX true/false | redirect SCREEN", 14.f, 18.f, .20f));
        auto actions = CCMenu::create();
        actions->addChild(makeButton("Save", menu_selector(BuildGeodeApp::onScriptSave), 0, .38f));
        actions->addChild(makeButton("Run", menu_selector(BuildGeodeApp::onScriptRun), 0, .38f));
        actions->addChild(makeButton("Cancel", menu_selector(BuildGeodeApp::onScriptCancel), 0, .38f));
        actions->alignItemsHorizontallyWithPadding(22.f);
        actions->setPosition({win.width / 2.f, 32.f});
        m_pageRoot->addChild(actions);
        m_scriptInput->focus();
    }

    void onScriptHelp(CCObject*) {
        FLAlertLayer::create(
            "Script Editor Help",
            "One command per line.\n\nset INDEX VALUE\nChanges an element value.\n\nrename INDEX NAME\nRenames an element.\n\nvisible INDEX true/false\nChanges visibility.\n\nredirect SCREEN\nSwitches the project to an existing screen.\n\nLines beginning with # are comments. INDEX starts at 0.",
            "OK"
        )->show();
    }

    void onScriptSave(CCObject*) {
        if (m_scriptInput) m_script = m_scriptInput->getString();
        saveScript();
        m_scriptInput = nullptr;
        showEditor();
        FLAlertLayer::create("Script saved", "The script was saved with this project.", "OK")->show();
    }

    void onScriptCancel(CCObject*) {
        m_scriptInput = nullptr;
        showEditor();
    }

    void onScriptRun(CCObject*) {
        if (!m_scriptInput) return;
        auto code = m_scriptInput->getString();
        std::istringstream input(code);
        std::string line;
        int lineNumber = 0;
        bool changed = false;
        auto nextElements = m_elements;
        while (std::getline(input, line)) {
            ++lineNumber;
            auto first = line.find_first_not_of(" \t\r");
            if (first == std::string::npos || line[first] == '#') continue;
            std::istringstream commandLine(line.substr(first));
            std::string command;
            commandLine >> command;
            if (command == "redirect") {
                std::string destination;
                std::getline(commandLine, destination);
                auto start = destination.find_first_not_of(" \t");
                if (start == std::string::npos) {
                    FLAlertLayer::create("Script error", fmt::format("Missing screen name on line {}.", lineNumber), "OK")->show();
                    return;
                }
                destination = destination.substr(start);
                if (std::find(m_screens.begin(), m_screens.end(), destination) == m_screens.end()) {
                    FLAlertLayer::create("Script error", fmt::format("Screen '{}' does not exist (line {}).", destination, lineNumber), "OK")->show();
                    return;
                }
                m_script = code;
                saveScript();
                m_activeScreen = destination;
                saveScreens();
                loadElements();
                m_scriptInput = nullptr;
                showEditor();
                FLAlertLayer::create("Redirect", fmt::format("Switched to screen '{}'.", destination), "OK")->show();
                return;
            }
            if (command == "set" || command == "rename" || command == "visible") {
                int index = -1;
                commandLine >> index;
                if (!commandLine || index < 0 || static_cast<std::size_t>(index) >= nextElements.size()) {
                    FLAlertLayer::create("Script error", fmt::format("Invalid element index on line {}.", lineNumber), "OK")->show();
                    return;
                }
                std::string value;
                std::getline(commandLine, value);
                auto start = value.find_first_not_of(" \t");
                if (start == std::string::npos) {
                    FLAlertLayer::create("Script error", fmt::format("Missing value on line {}.", lineNumber), "OK")->show();
                    return;
                }
                value = value.substr(start);
                if (command == "set") nextElements[index].value = value;
                else if (command == "rename") nextElements[index].name = value;
                else if (command == "visible") {
                    if (value != "true" && value != "false") {
                        FLAlertLayer::create("Script error", fmt::format("Use true or false on line {}.", lineNumber), "OK")->show();
                        return;
                    }
                    nextElements[index].visible = value == "true";
                }
                changed = true;
            } else {
                FLAlertLayer::create("Script error", fmt::format("Unknown command '{}' on line {}.", command, lineNumber), "OK")->show();
                return;
            }
        }
        m_script = code;
        saveScript();
        if (changed) {
            recordUndo();
            m_elements = std::move(nextElements);
            saveElements();
        }
        m_scriptInput = nullptr;
        showEditor();
        FLAlertLayer::create("Script executed", changed ? "The script ran and updated the project elements." : "The script is valid; no element changes were requested.", "OK")->show();
    }

    void onScreens(CCObject*) {
        m_page = Page::Screens;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("SCREEN MANAGER", m_project.c_str());
        auto activeIt = std::find(m_screens.begin(), m_screens.end(), m_activeScreen);
        m_screenSelection = activeIt == m_screens.end() ? 0 : static_cast<int>(std::distance(m_screens.begin(), activeIt));
        auto panel = card(m_pageRoot, win.width * .18f, 62.f, win.width * .64f, win.height - 160.f, {25, 48, 75, 255});
        panel->addChild(label("PROJECT SCREENS (each screen has its own Layer)", 18.f, win.height - 122.f, .30f));
        auto rows = CCMenu::create();
        float y = win.height - 178.f;
        for (std::size_t i = 0; i < m_screens.size(); ++i) {
            auto caption = (m_screens[i] == m_activeScreen ? "[ACTIVE] " : "") + m_screens[i];
            auto item = makeButton(caption.c_str(), menu_selector(BuildGeodeApp::onChooseScreen), static_cast<int>(i), .38f);
            item->setPosition({0.f, -38.f * static_cast<float>(i)});
            rows->addChild(item);
        }
        rows->setPosition({win.width * .50f, y});
        panel->addChild(rows);
        auto actions = CCMenu::create();
        actions->addChild(makeButton("New", menu_selector(BuildGeodeApp::onNewScreen), 0, .38f));
        actions->addChild(makeButton("Rename", menu_selector(BuildGeodeApp::onRenameScreen), 0, .38f));
        actions->addChild(makeButton("Delete", menu_selector(BuildGeodeApp::onDeleteScreen), 0, .38f));
        actions->addChild(makeButton("Back", menu_selector(BuildGeodeApp::onBackEditor), 0, .38f));
        actions->alignItemsHorizontallyWithPadding(18.f);
        actions->setPosition({win.width / 2.f, 92.f});
        m_pageRoot->addChild(actions);
    }

    void onChooseScreen(CCObject* sender) {
        auto index = sender->getTag();
        if (index < 0 || static_cast<std::size_t>(index) >= m_screens.size()) return;
        m_screenSelection = index;
        saveElements();
        m_activeScreen = m_screens[index];
        saveScreens();
        loadElements();
        showEditor();
    }

    void onNewScreen(CCObject*) {
        auto name = "Screen " + std::to_string(m_screens.size() + 1);
        while (std::find(m_screens.begin(), m_screens.end(), name) != m_screens.end())
            name = "Screen " + std::to_string(m_screens.size() + 2);
        saveElements();
        m_screens.push_back(name);
        m_activeScreen = name;
        saveScreens();
        m_elements.clear();
        m_selected = -1;
        saveElements();
        showEditor();
    }

    void openScreenNameEditor() {
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto layer = CCLayerColor::create({10, 20, 32, 245});
        layer->setContentSize(win);
        layer->setZOrder(100);
        addChild(layer);
        auto title = CCLabelBMFont::create("RENAME SCREEN", "bigFont.fnt");
        title->setPosition({win.width / 2.f, win.height * .65f});
        title->setScale(.48f);
        layer->addChild(title);
        m_screenInput = geode::TextInput::create(win.width * .55f, "Screen name");
        m_screenInput->setPosition({win.width / 2.f, win.height * .52f});
        m_screenInput->setMaxCharCount(32);
        m_screenInput->setString(m_activeScreen);
        layer->addChild(m_screenInput);
        auto menu = CCMenu::create();
        menu->addChild(makeButton("Save", menu_selector(BuildGeodeApp::onSaveScreenName), 0, .42f));
        menu->addChild(makeButton("Cancel", menu_selector(BuildGeodeApp::onCancelScreenName), 0, .42f));
        menu->alignItemsHorizontallyWithPadding(20.f);
        menu->setPosition({win.width / 2.f, win.height * .38f});
        layer->addChild(menu);
        m_dialog = layer;
        m_screenInput->focus();
    }

    void onRenameScreen(CCObject*) { openScreenNameEditor(); }
    void onSaveScreenName(CCObject*) {
        if (!m_screenInput) return;
        auto name = m_screenInput->getString();
        if (name.empty() || (name != m_activeScreen && std::find(m_screens.begin(), m_screens.end(), name) != m_screens.end())) {
            FLAlertLayer::create("Invalid screen name", "Use a non-empty name that is not already used.", "OK")->show();
            return;
        }
        saveElements();
        auto oldKey = projectKey();
        auto oldData = Mod::get()->getSavedValue<std::vector<std::string>>(oldKey, {});
        auto screenIndex = m_screenSelection < 0 ? 0 : std::min(m_screenSelection, static_cast<int>(m_screens.size()) - 1);
        m_screens[screenIndex] = name;
        m_activeScreen = name;
        Mod::get()->setSavedValue(projectKey(), oldData);
        saveScreens();
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_screenInput = nullptr;
        showEditor();
    }
    void onCancelScreenName(CCObject*) {
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_screenInput = nullptr;
        onScreens(nullptr);
    }
    void onDeleteScreen(CCObject*) {
        if (m_screens.size() <= 1) {
            FLAlertLayer::create("Cannot delete", "A project must keep at least one screen.", "OK")->show();
            return;
        }
        auto it = std::find(m_screens.begin(), m_screens.end(), m_activeScreen);
        if (it != m_screens.end()) m_screens.erase(it);
        m_activeScreen = m_screens.front();
        saveScreens();
        loadElements();
        showEditor();
    }

    std::string visualBlockLabel(std::string const& command) const {
        std::istringstream in(command);
        std::string op;
        in >> op;
        std::string rest;
        std::getline(in, rest);
        auto first = rest.find_first_not_of(" \t");
        if (first != std::string::npos) rest = rest.substr(first);
        if (op == "set") return "SET VALUE  " + rest;
        if (op == "rename") return "RENAME  " + rest;
        if (op == "visible") return (rest.find("false") != std::string::npos ? "HIDE  " : "SHOW  ") + rest;
        if (op == "redirect") return "REDIRECT  " + rest;
        if (op == "bool") return "BOOLEAN  " + rest;
        if (op == "object") return "OBJECT  " + rest;
        if (!op.empty() && op[0] == '#') return command;
        return "SCRIPT  " + command;
    }

    ccColor4B visualBlockColor(std::string const& command) const {
        if (command.rfind("set ", 0) == 0 || command.rfind("rename ", 0) == 0) return {45, 125, 205, 255};
        if (command.rfind("visible ", 0) == 0) return {70, 165, 105, 255};
        if (command.rfind("redirect ", 0) == 0) return {155, 90, 195, 255};
        if (command.rfind("bool ", 0) == 0) return {70, 165, 105, 255};
        if (command.rfind("object ", 0) == 0) return {205, 135, 55, 255};
        return {100, 110, 125, 255};
    }

    CCLayerColor* createVisualBlock(std::string const& command, int index, float width) {
        auto block = CCLayerColor::create(visualBlockColor(command), width, 42.f);
        block->setTag(index);
        // Scratch-style puzzle connectors: a dark top socket and a matching
        // colored tab protruding from the bottom edge.
        auto socket = CCLayerColor::create({25, 48, 75, 255}, 34.f, 7.f);
        socket->setPosition({16.f, 35.f});
        block->addChild(socket, 2);
        auto tab = CCLayerColor::create(visualBlockColor(command), 34.f, 7.f);
        tab->setPosition({16.f, -5.f});
        block->addChild(tab, -1);
        auto textNode = label(visualBlockLabel(command), 12.f, 21.f, .27f);
        textNode->setColor({255, 255, 255});
        block->addChild(textNode);
        return block;
    }

    void refreshVisualCode() {
        if (!m_visualCanvas || !m_visualContent) return;
        m_visualContent->removeAllChildrenWithCleanup(true);
        m_visualBlockNodes.clear();
        auto size = m_visualContent->getContentSize();
        float y = size.height - 34.f;
        float width = std::max(130.f, size.width - 24.f);
        for (std::size_t i = 0; i < m_visualBlocks.size(); ++i) {
            auto block = createVisualBlock(m_visualBlocks[i], static_cast<int>(i), width);
            block->setPosition({12.f, y - 21.f});
            m_visualContent->addChild(block);
            m_visualBlockNodes.push_back(block);
            y -= 48.f;
        }
        if (m_visualBlocks.empty()) {
            auto hint = label("Drag blocks here and snap them together", 12.f, size.height - 30.f, .27f);
            m_visualContent->addChild(hint);
        }
        m_visualCanvas->forceCull();
    }

    void saveVisualCode() {
        m_script.clear();
        for (auto const& block : m_visualBlocks) {
            if (!m_script.empty()) m_script += "\n";
            m_script += block;
        }
        saveScript();
    }

    void addVisualBlock(std::string const& command) {
        m_visualBlocks.push_back(command);
        saveVisualCode();
        refreshVisualCode();
    }

    void onVisualCoding(CCObject*) {
        m_page = Page::VisualCode;
        clearPage();
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_pageRoot = CCLayer::create();
        addChild(m_pageRoot);
        card(m_pageRoot, 0, 0, win.width, win.height, {18, 36, 59, 255});
        header("VISUAL CODING", m_project.c_str());
        auto panel = card(m_pageRoot, 12.f, 58.f, win.width - 24.f, win.height - 136.f, {25, 48, 75, 255});
        panel->addChild(label("BLOCK PALETTE", 12.f, win.height - 104.f, .27f));
        panel->addChild(label("WORKSPACE — drag blocks to reorder and snap", win.width * .31f, win.height - 104.f, .25f));
        // Narrower tool columns give the block workspace most of the panel.
        float panelW = win.width - 24.f;
        float paletteW = panelW * .16f;
        float eventsX = panelW * .175f;
        float eventsW = panelW * .16f;
        float workspaceX = panelW * .345f;
        float workspaceW = panelW * .645f;
        auto palette = card(panel, 8.f, 10.f, paletteW, win.height - 170.f, {17, 34, 54, 255});
        palette->addChild(label("ACTIONS", 10.f, palette->getContentSize().height - 18.f, .25f));
        auto actionMenu = CCMenu::create();
        actionMenu->addChild(makeButton("+ Set value", menu_selector(BuildGeodeApp::onBlockSet), 0, .29f));
        actionMenu->addChild(makeButton("+ Rename", menu_selector(BuildGeodeApp::onBlockRename), 0, .29f));
        actionMenu->addChild(makeButton("+ Show", menu_selector(BuildGeodeApp::onBlockShow), 0, .29f));
        actionMenu->addChild(makeButton("+ Hide", menu_selector(BuildGeodeApp::onBlockHide), 0, .29f));
        actionMenu->addChild(makeButton("+ Redirect", menu_selector(BuildGeodeApp::onBlockRedirect), 0, .29f));
        actionMenu->addChild(makeButton("+ Boolean", menu_selector(BuildGeodeApp::onBlockBoolean), 0, .29f));
        actionMenu->addChild(makeButton("+ Object", menu_selector(BuildGeodeApp::onBlockObject), 0, .29f));
        actionMenu->alignItemsVerticallyWithPadding(8.f);
        actionMenu->setPosition({paletteW / 2.f, palette->getContentSize().height * .48f});
        palette->addChild(actionMenu);

        auto events = card(panel, eventsX, 10.f, eventsW, win.height - 170.f, {17, 34, 54, 255});
        events->addChild(label("EVENTS", 10.f, events->getContentSize().height - 18.f, .25f));
        auto eventMenu = CCMenu::create();
        eventMenu->addChild(makeButton("+ Button pressed", menu_selector(BuildGeodeApp::onBlockButtonPressed), 0, .27f));
        eventMenu->alignItemsVerticallyWithPadding(8.f);
        eventMenu->setPosition({events->getContentSize().width / 2.f, events->getContentSize().height * .48f});
        events->addChild(eventMenu);

        auto workspaceH = win.height - 170.f;
        m_visualCanvas = alpha::ui::AdvancedScrollLayer::create({workspaceW, workspaceH});
        m_visualCanvas->setPosition({workspaceX, 10.f});
        m_visualCanvas->setAnchorPoint({0.f, 0.f});
        m_visualCanvas->setVerticalScroll(true);
        m_visualCanvas->setHorizontalScroll(true);
        m_visualCanvas->setDraggingEnabled(true);
        m_visualCanvas->allowZoom(true);
        m_visualCanvas->setMinZoom(.5f);
        m_visualCanvas->setMaxZoom(2.5f);
        m_visualCanvas->setZoom(1.f);
        m_visualCanvas->setInnerContentSize({workspaceW * 2.5f, workspaceH * 2.5f});
        panel->addChild(m_visualCanvas);
        m_visualContent = m_visualCanvas->getContentLayer();
        // Keep zoom controls outside the clipped/scrollable workspace.
        auto zoomMenu = CCMenu::create();
        zoomMenu->addChild(makeButton("Zoom +", menu_selector(BuildGeodeApp::onVisualZoomIn), 0, .30f));
        zoomMenu->addChild(makeButton("Zoom -", menu_selector(BuildGeodeApp::onVisualZoomOut), 0, .30f));
        zoomMenu->alignItemsHorizontallyWithPadding(6.f);
        zoomMenu->setPosition({workspaceX + workspaceW - 55.f, panel->getContentSize().height - 28.f});
        panel->addChild(zoomMenu, 5);
        m_visualBlocks.clear();
        std::istringstream existing(m_script);
        std::string line;
        while (std::getline(existing, line)) {
            auto first = line.find_first_not_of(" \t\r");
            if (first != std::string::npos) m_visualBlocks.push_back(line.substr(first));
        }
        refreshVisualCode();
        auto actions = CCMenu::create();
        actions->addChild(makeButton("Edit block", menu_selector(BuildGeodeApp::onEditVisualBlock), 0, .34f));
        actions->addChild(makeButton("Delete last", menu_selector(BuildGeodeApp::onDeleteVisualBlock), 0, .34f));
        actions->addChild(makeButton("Open Script", menu_selector(BuildGeodeApp::onScript), 0, .34f));
        actions->addChild(makeButton("Back", menu_selector(BuildGeodeApp::onBackEditor), 0, .34f));
        actions->alignItemsHorizontallyWithPadding(10.f);
        actions->setPosition({win.width / 2.f, 28.f});
        m_pageRoot->addChild(actions);
        setTouchEnabled(true);
        setTouchMode(kCCTouchesOneByOne);
    }

    void onBlockSet(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) {
            FLAlertLayer::create("Select an element", "Select an element before adding this block.", "OK")->show(); return;
        }
        addVisualBlock("set " + std::to_string(m_selected) + " " + m_elements[m_selected].value);
    }
    void onBlockRename(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) {
            FLAlertLayer::create("Select an element", "Select an element before adding this block.", "OK")->show(); return;
        }
        addVisualBlock("rename " + std::to_string(m_selected) + " " + m_elements[m_selected].name);
    }
    void onBlockShow(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) {
            FLAlertLayer::create("Select an element", "Select an element before adding this block.", "OK")->show(); return;
        }
        addVisualBlock("visible " + std::to_string(m_selected) + " true");
    }
    void onBlockHide(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) {
            FLAlertLayer::create("Select an element", "Select an element before adding this block.", "OK")->show(); return;
        }
        addVisualBlock("visible " + std::to_string(m_selected) + " false");
    }
    void onBlockRedirect(CCObject*) { addVisualBlock("redirect " + m_activeScreen); }

    void onBlockBoolean(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) {
            FLAlertLayer::create("Select an element", "Select the element that will receive the Boolean value.", "OK")->show();
            return;
        }
        m_fieldTargetIndex = m_selected;
        m_fieldBoolean = m_elements[m_selected].value == "true";
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto overlay = CCLayerColor::create({0, 0, 0, 150});
        overlay->setContentSize(win);
        overlay->setZOrder(120);
        addChild(overlay);
        auto panelW = std::min(win.width * .72f, 330.f);
        auto panelH = std::min(win.height * .38f, 190.f);
        auto panel = card(overlay, (win.width - panelW) / 2.f, (win.height - panelH) / 2.f, panelW, panelH, {25, 48, 75, 255});
        panel->addChild(label("BOOLEAN FIELD", 16.f, panelH - 30.f, .34f));
        panel->addChild(label(m_elements[m_selected].name, 16.f, panelH - 62.f, .28f));
        auto offSprite = CCSprite::createWithSpriteFrameName("GJ_checkOff_001.png");
        auto onSprite = CCSprite::createWithSpriteFrameName("GJ_checkOn_001.png");
        if (offSprite && onSprite) {
            offSprite->setScale(.42f);
            onSprite->setScale(.42f);
            m_fieldBoolToggle = CCMenuItemToggler::create(offSprite, onSprite, this, menu_selector(BuildGeodeApp::onFieldBooleanToggle));
            m_fieldBoolToggle->toggle(m_fieldBoolean);
            auto toggleMenu = CCMenu::createWithItem(m_fieldBoolToggle);
            toggleMenu->setPosition({panelW * .5f, panelH * .52f});
            panel->addChild(toggleMenu);
        } else {
            panel->addChild(label(m_fieldBoolean ? "TRUE" : "FALSE", panelW * .5f - 18.f, panelH * .52f, .30f));
        }
        auto menu = CCMenu::create();
        menu->addChild(makeButton("Save", menu_selector(BuildGeodeApp::onSaveBooleanField), 0, .38f));
        menu->addChild(makeButton("Cancel", menu_selector(BuildGeodeApp::onCancelFieldPicker), 0, .38f));
        menu->alignItemsHorizontallyWithPadding(18.f);
        menu->setPosition({panelW * .5f, 28.f});
        panel->addChild(menu);
        m_dialog = overlay;
    }

    void onFieldBooleanToggle(CCObject*) {
        // CCMenuItemToggler updates its own visual state before invoking the
        // callback. Only update the model here; toggling it again would undo
        // the visual change and make the checkbox appear stuck.
        m_fieldBoolean = !m_fieldBoolean;
    }

    void onSaveBooleanField(CCObject*) {
        if (m_fieldTargetIndex >= 0 && static_cast<std::size_t>(m_fieldTargetIndex) < m_elements.size()) {
            addVisualBlock("bool " + std::to_string(m_fieldTargetIndex) + (m_fieldBoolean ? " true" : " false"));
        }
        onCancelFieldPicker(nullptr);
    }

    void onBlockObject(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size()) {
            FLAlertLayer::create("Select an element", "Select the element that will receive the object reference.", "OK")->show();
            return;
        }
        m_fieldTargetIndex = m_selected;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto overlay = CCLayerColor::create({0, 0, 0, 150});
        overlay->setContentSize(win);
        overlay->setZOrder(120);
        addChild(overlay);
        auto panelW = std::min(win.width * .78f, 360.f);
        auto panelH = std::min(win.height * .62f, 300.f);
        auto panel = card(overlay, (win.width - panelW) / 2.f, (win.height - panelH) / 2.f, panelW, panelH, {25, 48, 75, 255});
        panel->addChild(label("SELECT OBJECT", 16.f, panelH - 28.f, .34f));
        panel->addChild(label("For: " + m_elements[m_selected].name, 16.f, panelH - 55.f, .25f));
        auto listH = panelH - 100.f;
        auto list = geode::ScrollLayer::create({panelW - 24.f, listH});
        list->setPosition({panelW / 2.f, 54.f + listH / 2.f});
        list->setStealingTouches(true);
        list->setCancelTouchLimit(6.f);
        panel->addChild(list);
        float rowH = 34.f;
        auto contentH = std::max(listH, rowH * static_cast<float>(m_elements.size()));
        list->m_contentLayer->setContentSize({panelW - 30.f, contentH});
        // CCMenuItemSpriteExtra only receives touch input and press feedback
        // when it is a child of a CCMenu. Adding items straight to the ScrollLayer's
        // content layer made the rows look like buttons but left them non-interactive.
        auto objectMenu = CCMenu::create();
        objectMenu->setPosition({0.f, 0.f});
        list->m_contentLayer->addChild(objectMenu);
        for (std::size_t i = 0; i < m_elements.size(); ++i) {
            auto item = makeButton(m_elements[i].name.c_str(), menu_selector(BuildGeodeApp::onChooseObjectField), static_cast<int>(i), .30f);
            item->setPosition({(panelW - 30.f) / 2.f, contentH - rowH * (static_cast<float>(i) + .5f)});
            objectMenu->addChild(item);
        }
        list->scrollToTop();
        auto cancel = CCMenu::createWithItem(makeButton("Cancel", menu_selector(BuildGeodeApp::onCancelFieldPicker), 0, .36f));
        cancel->setPosition({panelW / 2.f, 25.f});
        panel->addChild(cancel);
        m_dialog = overlay;
    }

    void onChooseObjectField(CCObject* sender) {
        auto source = sender ? sender->getTag() : -1;
        if (m_fieldTargetIndex < 0 || source < 0 ||
            static_cast<std::size_t>(m_fieldTargetIndex) >= m_elements.size() ||
            static_cast<std::size_t>(source) >= m_elements.size()) return;
        addVisualBlock("object " + std::to_string(m_fieldTargetIndex) + " " + std::to_string(source));
        onCancelFieldPicker(nullptr);
    }

    void onCancelFieldPicker(CCObject*) {
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_fieldBoolToggle = nullptr;
        m_fieldTargetIndex = -1;
    }

    void onBlockButtonPressed(CCObject*) {
        if (m_selected < 0 || static_cast<std::size_t>(m_selected) >= m_elements.size() ||
            m_elements[m_selected].type != "Button") {
            FLAlertLayer::create("Select a Button", "Select a Button element first, then add this event.", "OK")->show();
            return;
        }
        addVisualBlock("event button_pressed " + std::to_string(m_selected));
    }

    void onVisualZoomIn(CCObject*) {
        if (!m_visualCanvas) return;
        m_visualZoom = std::min(2.5f, m_visualZoom + .15f);
        m_visualCanvas->setZoom(m_visualZoom);
    }

    void onVisualZoomOut(CCObject*) {
        if (!m_visualCanvas) return;
        m_visualZoom = std::max(.5f, m_visualZoom - .15f);
        m_visualCanvas->setZoom(m_visualZoom);
    }

    void onEditVisualBlock(CCObject*) {
        if (m_visualBlocks.empty()) {
            FLAlertLayer::create("Visual Coding", "Add a block first.", "OK")->show();
            return;
        }
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_visualEditingIndex = static_cast<int>(m_visualBlocks.size()) - 1;
        auto layer = CCLayerColor::create({10, 20, 32, 245});
        layer->setContentSize(win);
        layer->setZOrder(100);
        addChild(layer);
        auto title = CCLabelBMFont::create("EDIT BLOCK COMMAND", "bigFont.fnt");
        title->setPosition({win.width / 2.f, win.height * .65f});
        title->setScale(.42f);
        layer->addChild(title);
        m_visualInput = geode::TextInput::create(win.width * .65f, "set 0 value");
        m_visualInput->setPosition({win.width / 2.f, win.height * .52f});
        m_visualInput->setMaxCharCount(180);
        m_visualInput->setString(m_visualBlocks[m_visualEditingIndex]);
        layer->addChild(m_visualInput);
        auto menu = CCMenu::create();
        menu->addChild(makeButton("Save", menu_selector(BuildGeodeApp::onSaveVisualBlock), 0, .42f));
        menu->addChild(makeButton("Cancel", menu_selector(BuildGeodeApp::onCancelVisualBlock), 0, .42f));
        menu->alignItemsHorizontallyWithPadding(20.f);
        menu->setPosition({win.width / 2.f, win.height * .38f});
        layer->addChild(menu);
        m_dialog = layer;
        m_visualInput->focus();
    }

    void onSaveVisualBlock(CCObject*) {
        if (!m_visualInput || m_visualEditingIndex < 0 ||
            static_cast<std::size_t>(m_visualEditingIndex) >= m_visualBlocks.size()) return;
        auto command = m_visualInput->getString();
        auto first = command.find_first_not_of(" \t\r\n");
        if (first == std::string::npos) {
            FLAlertLayer::create("Invalid block", "The command cannot be empty.", "OK")->show();
            return;
        }
        command = command.substr(first);
        std::istringstream in(command);
        std::string op;
        in >> op;
        if (op != "set" && op != "rename" && op != "visible" && op != "redirect" && op != "event" && op != "bool" && op != "object" && op[0] != '#') {
            FLAlertLayer::create("Invalid block", "Use set, rename, visible, redirect, bool, object, event, or a # comment.", "OK")->show();
            return;
        }
        m_visualBlocks[m_visualEditingIndex] = command;
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_visualInput = nullptr;
        m_visualEditingIndex = -1;
        saveVisualCode();
        refreshVisualCode();
    }

    void onCancelVisualBlock(CCObject*) {
        if (m_dialog) { m_dialog->removeFromParentAndCleanup(true); m_dialog = nullptr; }
        m_visualInput = nullptr;
        m_visualEditingIndex = -1;
    }

    void onDeleteVisualBlock(CCObject*) {
        if (m_visualBlocks.empty()) return;
        m_visualBlocks.pop_back();
        saveVisualCode();
        refreshVisualCode();
    }

    bool ccTouchBegan(CCTouch* touch, CCEvent* event) override {
        if(m_page==Page::Editor&&m_editorCanvas){
            auto point=m_editorCanvas->convertToNodeSpace(touch->getLocation());
            for(int i=static_cast<int>(m_editorNodes.size())-1;i>=0;--i){
                auto* node=m_editorNodes[static_cast<std::size_t>(i)]; if(!node)continue;
                if(!CCRectMake(node->getPositionX(),node->getPositionY(),node->getContentSize().width,node->getContentSize().height).containsPoint(point))continue;
                auto local=node->convertToNodeSpace(touch->getLocation()); int chosen=-1;
                float w=node->getContentSize().width,h=node->getContentSize().height;
                const CCPoint hp[8]={{0,0},{w*.5f,0},{w,0},{0,h*.5f},{w,h*.5f},{0,h},{w*.5f,h},{w,h}};
                for(int k=0;k<8;k++)if(ccpDistance(local,hp[k])<=12.f){chosen=k;break;}
                m_selected=i; m_editorDragIndex=i; m_editorLastPoint=point; m_editorGestureMoved=false; m_editorGestureRecorded=false;
                showEditor(); m_editorDragIndex=i; m_editorResizeHandle=chosen; return true;
            }
            return false;
        }
        if(m_page!=Page::VisualCode||!m_visualCanvas||!m_visualContent)return false;
        auto point=m_visualContent->convertToNodeSpace(touch->getLocation());
        for(auto* block:m_visualBlockNodes)if(block&&CCRectMake(block->getPositionX(),block->getPositionY(),block->getContentSize().width,block->getContentSize().height).containsPoint(point)){m_visualDragNode=block;m_visualDragOffset=block->getPosition()-point;return true;}
        return false;
    }
    void ccTouchMoved(CCTouch* touch, CCEvent* event) override {
        if(m_page==Page::Editor&&m_editorCanvas&&m_editorDragIndex>=0&&static_cast<std::size_t>(m_editorDragIndex)<m_editorNodes.size()){
            auto point=m_editorCanvas->convertToNodeSpace(touch->getLocation()); auto* node=m_editorNodes[static_cast<std::size_t>(m_editorDragIndex)]; auto delta=point-m_editorLastPoint;
            if(ccpDistance(point,m_editorLastPoint)>1.f)m_editorGestureMoved=true;
            if(m_editorGestureMoved){
                if(!m_editorGestureRecorded){recordUndo();m_editorGestureRecorded=true;}
                auto& e=m_elements[static_cast<std::size_t>(m_editorDragIndex)]; float x=e.x,y=e.y,w=e.width,h=e.height; int k=m_editorResizeHandle;
                if(k<0){x+=delta.x;y+=delta.y;}else{
                    if(k==0||k==3||k==5){x+=delta.x;w-=delta.x;} if(k==2||k==4||k==7)w+=delta.x;
                    if(k==0||k==1||k==2){y+=delta.y;h-=delta.y;} if(k==5||k==6||k==7)h+=delta.y;
                    if(w<30.f){x-=30.f-w;w=30.f;} if(h<22.f){y-=22.f-h;h=22.f;}
                }
                auto cw=m_editorCanvas->getContentSize().width,ch=m_editorCanvas->getContentSize().height;
                e.x=std::max(0.f,std::min(x,cw-30.f));e.y=std::max(0.f,std::min(y,ch-22.f));
                e.width=std::max(30.f,std::min(w,cw-e.x));e.height=std::max(22.f,std::min(h,ch-e.y));
                node->setPosition({e.x,e.y});node->setContentSize({e.width,e.height});
            }
            m_editorLastPoint=point;return;
        }
        if(!m_visualDragNode||!m_visualContent)return;
        auto point=m_visualContent->convertToNodeSpace(touch->getLocation());auto size=m_visualContent->getContentSize();auto width=m_visualDragNode->getContentSize().width;
        auto x=std::max(0.f,std::min(size.width-width,point.x+m_visualDragOffset.x));auto y=std::max(21.f,std::min(size.height-21.f,point.y+m_visualDragOffset.y));m_visualDragNode->setPosition({x,y});
    }
    void ccTouchEnded(CCTouch* touch, CCEvent* event) override {
        if(m_page==Page::Editor&&m_editorDragIndex>=0){if(m_editorGestureMoved)saveElements();m_editorDragIndex=-1;m_editorResizeHandle=-1;showEditor();return;}
        if(!m_visualDragNode||!m_visualCanvas||!m_visualContent)return;
        std::sort(m_visualBlockNodes.begin(),m_visualBlockNodes.end(),[](CCLayerColor*a,CCLayerColor*b){return a->getPositionY()>b->getPositionY();});
        std::vector<std::string> reordered;for(std::size_t i=0;i<m_visualBlockNodes.size();++i){auto*node=m_visualBlockNodes[i];auto index=node->getTag();if(index>=0&&static_cast<std::size_t>(index)<m_visualBlocks.size())reordered.push_back(m_visualBlocks[index]);node->setPosition({12.f,m_visualContent->getContentSize().height-34.f-48.f*static_cast<float>(i)-21.f});node->setTag(static_cast<int>(i));}
        m_visualBlocks=std::move(reordered);m_visualDragNode=nullptr;saveVisualCode();refreshVisualCode();
    }
    void ccTouchCancelled(CCTouch* touch, CCEvent* event) override {m_visualDragNode=nullptr;m_editorDragIndex=-1;m_editorResizeHandle=-1;}

    void onUndo(CCObject*) {
        if (m_undoStack.empty()) {
            FLAlertLayer::create("Undo", "There are no more changes to undo.", "OK")->show();
            return;
        }
        m_redoStack.push_back(m_elements);
        m_elements = std::move(m_undoStack.back());
        m_undoStack.pop_back();
        saveElements();
        showEditor();
    }

    void onRedo(CCObject*) {
        if (m_redoStack.empty()) {
            FLAlertLayer::create("Redo", "There are no changes to redo.", "OK")->show();
            return;
        }
        m_undoStack.push_back(m_elements);
        m_elements = std::move(m_redoStack.back());
        m_redoStack.pop_back();
        saveElements();
        showEditor();
    }
    void onInstall(CCObject*) {
        FLAlertLayer::create("Install Latest", "Checking the latest Build.geode version...", "OK")->show();

        // Avoid the GitHub Releases API: unauthenticated API requests can return
        // HTTP 403 when the shared rate limit is exhausted. A tiny raw text file
        // in this repository provides the latest release tag without API calls.
        constexpr auto versionURL =
            "https://raw.githubusercontent.com/almofadaer/Mod-test/main/latest-version.txt";
        m_releaseTask.spawn(
            web::WebRequest()
                .userAgent(fmt::format("Build.geode/{}", Mod::get()->getVersion().toVString()))
                .header("Accept", "text/plain")
                .get(versionURL),
            [this](web::WebResponse response) {
                if (!response.ok()) {
                    auto detail = std::string(response.errorMessage());
                    if (detail.empty()) detail = "Check your internet connection and try again.";
                    FLAlertLayer::create(
                        "Update check failed",
                        fmt::format("Could not read the latest version (HTTP {}). {}", response.code(), detail),
                        "OK"
                    )->show();
                    return;
                }

                auto versionTextResult = response.string();
                if (versionTextResult.isErr()) {
                    FLAlertLayer::create("Update check failed", "The version file could not be read.", "OK")->show();
                    return;
                }

                auto tag = versionTextResult.unwrap();
                // Trim actual whitespace (including CR/LF) from the raw text file.
                auto first = tag.find_first_not_of(" \t\r\n");
                auto last = tag.find_last_not_of(" \t\r\n");
                if (first == std::string::npos) {
                    FLAlertLayer::create("Update check failed", "The latest version file is empty.", "OK")->show();
                    return;
                }
                tag = tag.substr(first, last - first + 1);

                // Geode's VersionInfo parser expects the numeric semver without
                // the Git tag's leading 'v'. Keep the original tag for release URLs.
                auto versionString = tag;
                if (!versionString.empty() && (versionString[0] == 'v' || versionString[0] == 'V')) {
                    versionString.erase(0, 1);
                }
                auto latestVersionResult = VersionInfo::parse(versionString);
                if (latestVersionResult.isErr()) {
                    FLAlertLayer::create(
                        "Update check failed",
                        fmt::format("The latest version file contains an invalid tag: '{}'.", tag),
                        "OK"
                    )->show();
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
                auto downloadURL =
                    "https://github.com/almofadaer/Mod-test/releases/download/" +
                    tag + "/" + expectedAsset;

                FLAlertLayer::create(
                    "Downloading update",
                    fmt::format("Downloading Build.geode {}...", tag),
                    "OK"
                )->show();

                m_packageTask.spawn(
                    web::WebRequest()
                        .userAgent(fmt::format("Build.geode/{}", Mod::get()->getVersion().toVString()))
                        .header("Accept", "application/octet-stream")
                        .get(downloadURL),
                    [this, tag, expectedAsset](web::WebResponse package) {
                        if (!package.ok()) {
                            auto detail = std::string(package.errorMessage());
                            if (detail.empty()) detail = "The release asset may not be available yet.";
                            FLAlertLayer::create(
                                "Download failed",
                                fmt::format("GitHub returned HTTP {} while downloading {}. {}",
                                    package.code(), expectedAsset, detail),
                                "OK"
                            )->show();
                            return;
                        }

                        if (package.data().empty()) {
                            FLAlertLayer::create("Download failed", "GitHub returned an empty .geode file.", "OK")->show();
                            return;
                        }

                        auto target = Mod::get()->getPackagePath();
                        auto saved = package.into(target);
                        if (saved.isErr()) {
                            FLAlertLayer::create(
                                "Install failed",
                                fmt::format("Could not save the update to the installed package path: {}", saved.unwrapErr()),
                                "OK"
                            )->show();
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
