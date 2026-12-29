#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <algorithm>
#include <string>
#include <vector>

using namespace geode::prelude;

namespace {
struct ProjectElement {
    std::string type;
    std::string name;
    std::string content;
    bool visible = true;
    std::string sprite = "Default";
    std::string event;
};

std::vector<std::string> split(std::string const& value, char delimiter) {
    std::vector<std::string> parts;
    std::string current;
    for (char c : value) {
        if (c == delimiter) { parts.push_back(current); current.clear(); }
        else current.push_back(c);
    }
    parts.push_back(current);
    return parts;
}

std::string cleanField(std::string value) {
    for (auto& c : value) if (c == '|' || c == '\n' || c == '\r' || c == '\t') c = ' ';
    return value;
}

std::string encodeElement(ProjectElement const& e) {
    return e.type + "|" + cleanField(e.name) + "|" + cleanField(e.content) + "|" +
        (e.visible ? "1" : "0") + "|" + cleanField(e.sprite) + "|" + cleanField(e.event);
}

ProjectElement decodeElement(std::string const& value) {
    auto p = split(value, '|');
    ProjectElement e;
    if (p.size() >= 6) {
        e.type = p[0]; e.name = p[1]; e.content = p[2];
        e.visible = p[3] != "0"; e.sprite = p[4]; e.event = p[5];
    } else {
        e.type = value.starts_with("Button") ? "Button" :
            value.starts_with("Popup") ? "Popup" : "Text";
        e.name = e.type;
        e.content = value;
    }
    return e;
}
}

class BuildGeodeWorkspace : public CCLayer {
    std::vector<std::string> m_projects;
    std::string m_openProject;
    std::vector<ProjectElement> m_elements;
    std::vector<std::vector<std::string>> m_undo;
    std::vector<std::vector<std::string>> m_redo;
    int m_selectedElement = -1;

    CCLayerColor* m_workspacePanel = nullptr;
    geode::ScrollLayer* m_projectList = nullptr;
    CCLayer* m_editorLayer = nullptr;
    CCLayer* m_previewLayer = nullptr;
    CCLayer* m_exportLayer = nullptr;
    CCLayerColor* m_newProjectDialog = nullptr;
    geode::TextInput* m_projectNameInput = nullptr;
    geode::TextInput* m_textEditorInput = nullptr;
    CCLayerColor* m_textEditorLayer = nullptr;
    int m_textEditorMode = 0;

    geode::TextInput* m_exportNameInput = nullptr;
    geode::TextInput* m_exportDescriptionInput = nullptr;
    geode::TextInput* m_exportIDInput = nullptr;
    geode::TextInput* m_exportRepoInput = nullptr;

    geode::async::TaskHolder<geode::utils::web::WebResponse> m_updateTask;
    CCMenuItemSpriteExtra* m_installButton = nullptr;
    bool m_installing = false;
    CCLayerColor* m_progressPanel = nullptr;
    CCLabelBMFont* m_progressLabel = nullptr;
    CCLabelBMFont* m_progressVersion = nullptr;
    CCLabelBMFont* m_progressBytes = nullptr;
    CCLabelBMFont* m_progressPercent = nullptr;
    CCLayerColor* m_progressFill = nullptr;
    float m_progressWidth = 0.f;

    std::string storageKey() const { return "project_" + m_openProject + "_elements"; }

    std::vector<std::string> serialized() const {
        std::vector<std::string> result;
        for (auto const& e : m_elements) result.push_back(encodeElement(e));
        return result;
    }

    void loadElements() {
        auto values = Mod::get()->getSavedValue<std::vector<std::string>>(
            storageKey(), std::vector<std::string>{}
        );
        m_elements.clear();
        for (auto const& value : values) m_elements.push_back(decodeElement(value));
        m_selectedElement = m_elements.empty() ? -1 : 0;
        m_undo.clear(); m_redo.clear();
    }

    void saveElements() {
        if (m_openProject.empty()) return;
        Mod::get()->setSavedValue(storageKey(), serialized());
        Mod::get()->saveData();
    }

    void recordUndo() {
        m_undo.push_back(serialized());
        if (m_undo.size() > 30) m_undo.erase(m_undo.begin());
        m_redo.clear();
    }

    void restore(std::vector<std::string> const& values) {
        m_elements.clear();
        for (auto const& value : values) m_elements.push_back(decodeElement(value));
        m_selectedElement = m_elements.empty() ? -1 :
            std::min(m_selectedElement, static_cast<int>(m_elements.size()) - 1);
        saveElements();
        rebuildEditor();
    }

    static std::string formatBytes(std::size_t bytes) {
        static char const* units[] = {"B", "KB", "MB", "GB"};
        double value = static_cast<double>(bytes);
        std::size_t unit = 0;
        while (value >= 1024.0 && unit < 3) { value /= 1024.0; ++unit; }
        if (unit == 0) return fmt::format("{} B", bytes);
        return fmt::format("{:.1f} {}", value, units[unit]);
    }

    void setDownloadProgress(std::string const& version, std::size_t received, std::size_t total) {
        if (!m_progressPanel) return;
        float ratio = total > 0 ? std::clamp(
            static_cast<float>(received) / static_cast<float>(total), 0.f, 1.f
        ) : 0.f;
        m_progressLabel->setString("Downloading");
        m_progressVersion->setString(version.c_str());
        auto bytes = total > 0 ? fmt::format("{} / {}", formatBytes(received), formatBytes(total))
                               : fmt::format("{} / ?", formatBytes(received));
        m_progressBytes->setString(bytes.c_str());
        auto percent = total > 0 ? fmt::format("{}%", static_cast<int>(ratio * 100.f)) : "--%";
        m_progressPercent->setString(percent.c_str());
        m_progressFill->setContentSize({m_progressWidth * ratio, 8.f});
        m_progressPanel->setVisible(true);
    }

    void setUpdateProgress(char const* status, float progress) {
        if (!m_progressPanel) return;
        auto ratio = std::clamp(progress, 0.f, 1.f);
        m_progressLabel->setString(status);
        auto percent = fmt::format("{}%", static_cast<int>(ratio * 100.f));
        m_progressPercent->setString(percent.c_str());
        m_progressBytes->setString("Update process");
        m_progressFill->setContentSize({m_progressWidth * ratio, 8.f});
        m_progressPanel->setVisible(true);
    }

    void hideUpdateProgress() { if (m_progressPanel) m_progressPanel->setVisible(false); }

    void setInstallButtonText(char const* text) {
        if (!m_installButton) return;
        auto sprite = ButtonSprite::create(text);
        sprite->setScale(0.50f);
        m_installButton->setNormalImage(sprite);
    }

    void finishInstall() {
        m_installing = false;
        setInstallButtonText("Install Latest Build");
    }

    void updateError(char const* title, char const* message) {
        finishInstall(); hideUpdateProgress();
        FLAlertLayer::create(title, message, "OK")->show();
    }

    CCMenuItemSpriteExtra* button(char const* text, SEL_MenuHandler handler, float scale = 0.44f, int tag = 0) {
        auto sprite = ButtonSprite::create(text);
        sprite->setScale(scale);
        auto item = CCMenuItemSpriteExtra::create(sprite, this, handler);
        item->setTag(tag);
        return item;
    }

    void clearPage(CCLayer*& page) {
        if (page) { page->removeFromParentAndCleanup(true); page = nullptr; }
    }

    void buildWorkspace() {
        if (m_workspacePanel) {
            m_workspacePanel->removeFromParentAndCleanup(true);
            m_workspacePanel = nullptr;
        }
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto width = win.width * 0.90f;
        auto height = win.height * 0.84f;
        m_workspacePanel = CCLayerColor::create({18, 66, 126, 255}, width, height);
        m_workspacePanel->setPosition({(win.width - width) / 2.f, (win.height - height) / 2.f});
        addChild(m_workspacePanel, 1);

        auto title = CCLabelBMFont::create("BUILD.GEODE", "bigFont.fnt");
        title->setAnchorPoint({0, 0.5f}); title->setPosition({22.f, height - 28.f});
        title->setScale(0.60f); m_workspacePanel->addChild(title);
        auto subtitle = CCLabelBMFont::create("MOD DEVELOPMENT WORKSPACE", "goldFont.fnt");
        subtitle->setAnchorPoint({0, 0.5f}); subtitle->setPosition({24.f, height - 52.f});
        subtitle->setScale(0.32f); m_workspacePanel->addChild(subtitle);

        // Always provide a visible way to leave the workspace.
        auto close = button("Close", menu_selector(BuildGeodeWorkspace::onClose), 0.48f);
        auto closeMenu = CCMenu::createWithItem(close);
        closeMenu->setPosition({width - 48.f, height - 28.f});
        m_workspacePanel->addChild(closeMenu);

        auto section = CCLabelBMFont::create("PROJECTS", "bigFont.fnt");
        section->setAnchorPoint({0, 0.5f}); section->setPosition({24.f, height - 82.f});
        section->setScale(0.36f); m_workspacePanel->addChild(section);

        auto listWidth = width - 48.f;
        auto listHeight = std::max(90.f, height - 160.f);
        m_projectList = geode::ScrollLayer::create({listWidth, listHeight});
        m_projectList->setPosition({24.f, 58.f});
        m_workspacePanel->addChild(m_projectList);
        constexpr float rowHeight = 50.f;
        auto contentHeight = std::max(listHeight, rowHeight * static_cast<float>(m_projects.size()));
        m_projectList->m_contentLayer->setContentSize({listWidth - 8.f, contentHeight});

        for (std::size_t i = 0; i < m_projects.size(); ++i) {
            auto row = CCNode::create();
            row->setContentSize({listWidth - 12.f, rowHeight});
            auto bg = CCLayerColor::create({10, 47, 96, 255}, listWidth - 12.f, rowHeight - 4.f);
            bg->setPosition({0.f, 2.f}); row->addChild(bg);
            auto label = CCLabelBMFont::create(m_projects[i].c_str(), "goldFont.fnt");
            label->setAnchorPoint({0, 0.5f}); label->setPosition({12.f, rowHeight / 2.f});
            auto maxWidth = listWidth - 130.f;
            auto textWidth = label->getContentSize().width;
            label->setScale(textWidth > 0.f ? std::min(0.44f, maxWidth / textWidth) : 0.44f);
            row->addChild(label);
            auto edit = button("Edit", menu_selector(BuildGeodeWorkspace::onEditProject), 0.40f, static_cast<int>(i));
            auto editMenu = CCMenu::createWithItem(edit);
            editMenu->setPosition({listWidth - 52.f, rowHeight / 2.f}); row->addChild(editMenu);
            row->setPosition({0.f, contentHeight - rowHeight * static_cast<float>(i + 1)});
            m_projectList->m_contentLayer->addChild(row);
        }

        auto add = button("Add New Project", menu_selector(BuildGeodeWorkspace::onAddProject), 0.48f);
        auto addMenu = CCMenu::createWithItem(add);
        addMenu->setPosition({width * 0.22f, 28.f}); m_workspacePanel->addChild(addMenu);

        m_installButton = button("Install Latest Build", menu_selector(BuildGeodeWorkspace::onInstallLatest), 0.48f);
        auto installMenu = CCMenu::createWithItem(m_installButton);
        installMenu->setPosition({width * 0.73f, 28.f}); m_workspacePanel->addChild(installMenu);

        auto exportButton = button("Export Manager", menu_selector(BuildGeodeWorkspace::onOpenExport), 0.44f);
        auto exportMenu = CCMenu::createWithItem(exportButton);
        exportMenu->setPosition({width * 0.48f, 28.f}); m_workspacePanel->addChild(exportMenu);
    }

    void addElement(std::string const& type) {
        recordUndo();
        ProjectElement e;
        e.type = type;
        e.name = type + " " + std::to_string(m_elements.size() + 1);
        if (type == "Text") e.content = "Edit this text";
        else if (type == "Button") e.content = "Button";
        else if (type == "Popup") e.content = "Popup title";
        else if (type == "Toggle") e.content = "Toggle";
        else if (type == "Dropdown") e.content = "Option 1";
        else if (type == "Slider") e.content = "50";
        m_elements.push_back(e);
        m_selectedElement = static_cast<int>(m_elements.size()) - 1;
        saveElements(); rebuildEditor();
    }

    void updateInspector(CCLayerColor* panel, float width, float height) {
        auto heading = CCLabelBMFont::create("INSPECTOR", "bigFont.fnt");
        heading->setAnchorPoint({0, 0.5f}); heading->setPosition({10.f, height - 20.f});
        heading->setScale(0.32f); panel->addChild(heading);
        std::string info = "Select an element";
        if (m_selectedElement >= 0 && static_cast<std::size_t>(m_selectedElement) < m_elements.size()) {
            auto const& e = m_elements[m_selectedElement];
            info = "TYPE: " + e.type + "\nNAME: " + e.name + "\nCONTENT: " + e.content +
                "\nVISIBLE: " + std::string(e.visible ? "YES" : "NO") +
                "\nSPRITE: " + e.sprite + "\nEVENT: " + (e.event.empty() ? "None" : e.event);
        }
        auto label = CCLabelBMFont::create(info.c_str(), "goldFont.fnt");
        label->setAnchorPoint({0, 1}); label->setPosition({10.f, height - 42.f});
        label->setScale(0.25f); panel->addChild(label);

        auto actions = CCMenu::create();
        actions->addChild(button("Visible", menu_selector(BuildGeodeWorkspace::onToggleVisible), 0.32f));
        actions->addChild(button("Sprite", menu_selector(BuildGeodeWorkspace::onChangeSprite), 0.32f));
        actions->addChild(button("Event", menu_selector(BuildGeodeWorkspace::onSetEvent), 0.32f));
        actions->addChild(button("Delete", menu_selector(BuildGeodeWorkspace::onDeleteElement), 0.32f));
        actions->alignItemsVerticallyWithPadding(4.f);
        actions->setPosition({width / 2.f, 66.f}); panel->addChild(actions);
    }

    void rebuildEditor() {
        clearPage(m_editorLayer);
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_editorLayer = CCLayer::create(); addChild(m_editorLayer, 30);
        auto background = CCLayerColor::create({25, 96, 174, 255});
        background->setContentSize(win); m_editorLayer->addChild(background);

        auto width = win.width * 0.92f, height = win.height * 0.86f;
        auto panel = CCLayerColor::create({18, 66, 126, 255}, width, height);
        panel->setPosition({(win.width - width) / 2.f, (win.height - height) / 2.f});
        m_editorLayer->addChild(panel);

        auto heading = CCLabelBMFont::create("VISUAL EDITOR", "bigFont.fnt");
        heading->setAnchorPoint({0, 0.5f}); heading->setPosition({16.f, height - 24.f});
        heading->setScale(0.46f); panel->addChild(heading);
        auto project = CCLabelBMFont::create(m_openProject.c_str(), "goldFont.fnt");
        project->setAnchorPoint({0, 0.5f}); project->setPosition({18.f, height - 47.f});
        project->setScale(0.32f); panel->addChild(project);

        auto sideWidth = width * 0.30f;
        auto canvasWidth = width - sideWidth - 40.f;
        auto canvasHeight = height - 136.f;
        auto canvas = CCLayerColor::create({12, 42, 82, 255}, canvasWidth, canvasHeight);
        canvas->setPosition({16.f, 70.f}); panel->addChild(canvas);
        auto canvasTitle = CCLabelBMFont::create("CANVAS", "goldFont.fnt");
        canvasTitle->setPosition({canvasWidth / 2.f, canvasHeight - 16.f});
        canvasTitle->setScale(0.28f); canvas->addChild(canvasTitle);

        auto elementMenu = CCMenu::create();
        elementMenu->setPosition({canvasWidth / 2.f, canvasHeight - 48.f});
        for (std::size_t i = 0; i < m_elements.size(); ++i) {
            auto const& e = m_elements[i];
            std::string text = e.visible ? e.name : e.name + " (hidden)";
            if (static_cast<int>(i) == m_selectedElement) text = "> " + text;
            auto item = button(text.c_str(), menu_selector(BuildGeodeWorkspace::onSelectElement), 0.34f, static_cast<int>(i));
            elementMenu->addChild(item);
            item->setPosition({0.f, -32.f * static_cast<float>(i)});
        }
        canvas->addChild(elementMenu);

        auto inspector = CCLayerColor::create({12, 48, 98, 255}, sideWidth, canvasHeight);
        inspector->setPosition({canvasWidth + 24.f, 70.f}); panel->addChild(inspector);
        updateInspector(inspector, sideWidth, canvasHeight);

        auto top = CCMenu::create();
        top->addChild(button("+ Button", menu_selector(BuildGeodeWorkspace::onAddButton), 0.32f));
        top->addChild(button("+ Text", menu_selector(BuildGeodeWorkspace::onAddText), 0.32f));
        top->addChild(button("+ Popup", menu_selector(BuildGeodeWorkspace::onAddPopup), 0.32f));
        top->addChild(button("+ Toggle", menu_selector(BuildGeodeWorkspace::onAddToggle), 0.32f));
        top->addChild(button("+ Dropdown", menu_selector(BuildGeodeWorkspace::onAddDropdown), 0.32f));
        top->addChild(button("+ Slider", menu_selector(BuildGeodeWorkspace::onAddSlider), 0.32f));
        top->alignItemsHorizontallyWithPadding(3.f);
        top->setPosition({width / 2.f, 46.f}); panel->addChild(top);

        auto bottom = CCMenu::create();
        bottom->addChild(button("Script", menu_selector(BuildGeodeWorkspace::onOpenScript), 0.30f));
        bottom->addChild(button("Undo", menu_selector(BuildGeodeWorkspace::onUndo), 0.30f));
        bottom->addChild(button("Redo", menu_selector(BuildGeodeWorkspace::onRedo), 0.30f));
        bottom->addChild(button("Preview", menu_selector(BuildGeodeWorkspace::onPreview), 0.30f));
        bottom->addChild(button("Export", menu_selector(BuildGeodeWorkspace::onOpenExport), 0.30f));
        bottom->addChild(button("Back", menu_selector(BuildGeodeWorkspace::onCloseEditor), 0.30f));
        bottom->alignItemsHorizontallyWithPadding(5.f);
        bottom->setPosition({width / 2.f, 20.f}); panel->addChild(bottom);
    }

    void showTextEditor(std::string const& titleText, std::string const& current) {
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_textEditorLayer = CCLayerColor::create({12, 25, 46, 245});
        m_textEditorLayer->setContentSize(win);
        addChild(m_textEditorLayer, 90);
        auto title = CCLabelBMFont::create(titleText.c_str(), "bigFont.fnt");
        title->setPosition({win.width / 2.f, win.height * 0.72f});
        title->setScale(0.48f); m_textEditorLayer->addChild(title);
        m_textEditorInput = geode::TextInput::create(std::min(win.width * 0.76f, 460.f), "Enter text or script");
        m_textEditorInput->setPosition({win.width / 2.f, win.height * 0.53f});
        m_textEditorInput->setMaxCharCount(240);
        m_textEditorInput->setString(current);
        m_textEditorLayer->addChild(m_textEditorInput);
        auto actions = CCMenu::create();
        actions->addChild(button("Save", menu_selector(BuildGeodeWorkspace::onTextEditorSave), 0.46f));
        actions->addChild(button("Cancel", menu_selector(BuildGeodeWorkspace::onTextEditorCancel), 0.46f));
        actions->alignItemsHorizontallyWithPadding(18.f);
        actions->setPosition({win.width / 2.f, win.height * 0.37f});
        m_textEditorLayer->addChild(actions);
        m_textEditorInput->focus();
    }

    void buildPreview() {
        clearPage(m_previewLayer);
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_previewLayer = CCLayer::create(); addChild(m_previewLayer, 60);
        auto bg = CCLayerColor::create({20, 75, 135, 255});
        bg->setContentSize(win); m_previewLayer->addChild(bg);
        auto panel = CCLayerColor::create({12, 42, 82, 255}, win.width * 0.84f, win.height * 0.78f);
        panel->setPosition({win.width * 0.08f, win.height * 0.11f}); m_previewLayer->addChild(panel);
        auto title = CCLabelBMFont::create("LIVE PREVIEW", "bigFont.fnt");
        title->setPosition({panel->getContentSize().width / 2.f, panel->getContentSize().height - 28.f});
        title->setScale(0.46f); panel->addChild(title);

        auto menu = CCMenu::create();
        menu->setPosition({panel->getContentSize().width / 2.f, panel->getContentSize().height - 70.f});
        int visibleIndex = 0;
        for (std::size_t i = 0; i < m_elements.size(); ++i) {
            auto const& e = m_elements[i];
            if (!e.visible) continue;
            auto text = e.type == "Text" ? e.content : e.name + ": " + e.content;
            auto item = button(text.c_str(), menu_selector(BuildGeodeWorkspace::onPreviewElement), 0.38f, static_cast<int>(i));
            menu->addChild(item);
            item->setPosition({0.f, -38.f * static_cast<float>(visibleIndex++)});
        }
        panel->addChild(menu);
        auto back = button("Back to Editor", menu_selector(BuildGeodeWorkspace::onClosePreview), 0.44f);
        auto backMenu = CCMenu::createWithItem(back);
        backMenu->setPosition({panel->getContentSize().width / 2.f, 24.f}); panel->addChild(backMenu);
    }

    void buildExportManager() {
        clearPage(m_exportLayer);
        auto win = CCDirector::sharedDirector()->getWinSize();
        m_exportLayer = CCLayer::create(); addChild(m_exportLayer, 70);
        auto bg = CCLayerColor::create({24, 91, 166, 255});
        bg->setContentSize(win); m_exportLayer->addChild(bg);
        auto width = win.width * 0.86f, height = win.height * 0.82f;
        auto panel = CCLayerColor::create({14, 54, 108, 255}, width, height);
        panel->setPosition({(win.width - width) / 2.f, (win.height - height) / 2.f});
        m_exportLayer->addChild(panel);
        auto title = CCLabelBMFont::create("EXPORT MANAGER", "bigFont.fnt");
        title->setPosition({width / 2.f, height - 25.f}); title->setScale(0.46f); panel->addChild(title);

        auto addField = [&](char const* label, float y, geode::TextInput*& input, char const* placeholder, std::string const& value) {
            auto caption = CCLabelBMFont::create(label, "goldFont.fnt");
            caption->setAnchorPoint({0, 0.5f}); caption->setPosition({18.f, y + 15.f});
            caption->setScale(0.27f); panel->addChild(caption);
            input = geode::TextInput::create(width - 36.f, placeholder);
            input->setPosition({width / 2.f, y - 5.f});
            input->setMaxCharCount(180); input->setString(value); panel->addChild(input);
        };
        addField("MOD NAME", height - 62.f, m_exportNameInput, "Mod Name",
            Mod::get()->getSavedValue<std::string>("export-name", m_openProject));
        addField("DESCRIPTION", height - 128.f, m_exportDescriptionInput, "Description",
            Mod::get()->getSavedValue<std::string>("export-description", "Created with Build.geode"));
        addField("MOD ID", height - 194.f, m_exportIDInput, "author.mod-name",
            Mod::get()->getSavedValue<std::string>("export-id", "author." + m_openProject));
        addField("GITHUB REPOSITORY (RECOMMENDED)", height - 260.f, m_exportRepoInput, "https://github.com/owner/repository",
            Mod::get()->getSavedValue<std::string>("export-repository", "https://github.com/almofadaer/Mod-test"));

        auto actions = CCMenu::create();
        actions->addChild(button("Save Settings", menu_selector(BuildGeodeWorkspace::onSaveExport), 0.38f));
        actions->addChild(button("Back", menu_selector(BuildGeodeWorkspace::onCloseExport), 0.38f));
        actions->alignItemsHorizontallyWithPadding(16.f);
        actions->setPosition({width / 2.f, 22.f}); panel->addChild(actions);
    }

public:
    static BuildGeodeWorkspace* create() {
        auto layer = new BuildGeodeWorkspace();
        if (layer && layer->init()) { layer->autorelease(); return layer; }
        CC_SAFE_DELETE(layer);
        return nullptr;
    }

    bool init() {
        if (!CCLayer::init()) return false;
        auto win = CCDirector::sharedDirector()->getWinSize();
        auto bg = CCLayerColor::create({35, 112, 205, 255});
        bg->setContentSize(win); addChild(bg, -10);
        m_projects = Mod::get()->getSavedValue<std::vector<std::string>>(
            "projects", std::vector<std::string>{"Mod Test"}
        );
        if (m_projects.empty()) m_projects.push_back("Mod Test");
        Mod::get()->setSavedValue("projects", m_projects);
        Mod::get()->saveData();
        buildWorkspace();

        auto progressWidth = win.width * 0.62f;
        m_progressPanel = CCLayerColor::create({18, 66, 126, 250}, progressWidth, 94.f);
        m_progressPanel->setPosition({(win.width - progressWidth) / 2.f, (win.height - 94.f) / 2.f});
        addChild(m_progressPanel, 100);
        m_progressLabel = CCLabelBMFont::create("Preparing", "bigFont.fnt");
        m_progressLabel->setAnchorPoint({0, 0.5f}); m_progressLabel->setScale(0.44f);
        m_progressLabel->setPosition({14.f, 72.f}); m_progressPanel->addChild(m_progressLabel);
        m_progressVersion = CCLabelBMFont::create("Latest", "goldFont.fnt");
        m_progressVersion->setAnchorPoint({0, 0.5f}); m_progressVersion->setScale(0.28f);
        m_progressVersion->setPosition({14.f, 47.f}); m_progressPanel->addChild(m_progressVersion);
        m_progressBytes = CCLabelBMFont::create("Update process", "goldFont.fnt");
        m_progressBytes->setAnchorPoint({0, 0.5f}); m_progressBytes->setScale(0.28f);
        m_progressBytes->setPosition({96.f, 47.f}); m_progressPanel->addChild(m_progressBytes);
        m_progressPercent = CCLabelBMFont::create("0%", "goldFont.fnt");
        m_progressPercent->setAnchorPoint({1, 0.5f}); m_progressPercent->setScale(0.28f);
        m_progressPercent->setPosition({progressWidth - 14.f, 47.f}); m_progressPanel->addChild(m_progressPercent);
        auto track = CCLayerColor::create({8, 42, 86, 255}, progressWidth - 28.f, 8.f);
        track->setPosition({14.f, 20.f}); m_progressPanel->addChild(track);
        m_progressWidth = progressWidth - 28.f;
        m_progressFill = CCLayerColor::create({110, 220, 255, 255}, 1.f, 8.f);
        m_progressFill->setAnchorPoint({0, 0}); m_progressFill->setPosition({14.f, 20.f});
        m_progressPanel->addChild(m_progressFill); m_progressPanel->setVisible(false);
        return true;
    }

    void onAddProject(CCObject*) {
        auto win = CCDirector::sharedDirector()->getWinSize();
        if (m_newProjectDialog) m_newProjectDialog->removeFromParentAndCleanup(true);
        m_newProjectDialog = CCLayerColor::create({20, 72, 132, 255});
        m_newProjectDialog->setContentSize(win); addChild(m_newProjectDialog, 50);
        auto title = CCLabelBMFont::create("CREATE NEW PROJECT", "bigFont.fnt");
        title->setPosition({win.width / 2.f, win.height * 0.72f}); title->setScale(0.56f);
        m_newProjectDialog->addChild(title);
        m_projectNameInput = geode::TextInput::create(std::min(win.width * 0.72f, 420.f), "Project name");
        m_projectNameInput->setPosition({win.width / 2.f, win.height * 0.54f});
        m_projectNameInput->setMaxCharCount(32);
        m_projectNameInput->setCommonFilter(geode::CommonFilter::Name);
        m_newProjectDialog->addChild(m_projectNameInput); m_projectNameInput->focus();
        auto actions = CCMenu::create();
        actions->addChild(button("Create", menu_selector(BuildGeodeWorkspace::onConfirmCreateProject), 0.48f));
        actions->addChild(button("Cancel", menu_selector(BuildGeodeWorkspace::onCancelCreateProject), 0.48f));
        actions->alignItemsHorizontallyWithPadding(20.f);
        actions->setPosition({win.width / 2.f, win.height * 0.38f});
        m_newProjectDialog->addChild(actions);
    }

    void onConfirmCreateProject(CCObject*) {
        if (!m_projectNameInput) return;
        auto name = cleanField(m_projectNameInput->getString());
        if (name.empty()) { FLAlertLayer::create("Project Name Required", "Enter a project name.", "OK")->show(); return; }
        if (std::find(m_projects.begin(), m_projects.end(), name) != m_projects.end()) {
            FLAlertLayer::create("Project Exists", "A project with this name already exists.", "OK")->show(); return;
        }
        m_projects.push_back(name);
        Mod::get()->setSavedValue("projects", m_projects); Mod::get()->saveData();
        onCancelCreateProject(nullptr); buildWorkspace();
    }

    void onCancelCreateProject(CCObject*) {
        if (m_newProjectDialog) {
            m_newProjectDialog->removeFromParentAndCleanup(true); m_newProjectDialog = nullptr;
            m_projectNameInput = nullptr;
        }
    }

    void onEditProject(CCObject* sender) {
        auto index = static_cast<std::size_t>(sender->getTag());
        if (index >= m_projects.size()) return;
        m_openProject = m_projects[index]; loadElements(); rebuildEditor();
    }

    void onCloseEditor(CCObject*) {
        clearPage(m_editorLayer); m_openProject.clear(); buildWorkspace();
    }

    void onSelectElement(CCObject* sender) { m_selectedElement = sender->getTag(); rebuildEditor(); }
    void onAddButton(CCObject*) { addElement("Button"); }
    void onAddText(CCObject*) { addElement("Text"); }
    void onAddPopup(CCObject*) { addElement("Popup"); }
    void onAddToggle(CCObject*) { addElement("Toggle"); }
    void onAddDropdown(CCObject*) { addElement("Dropdown"); }
    void onAddSlider(CCObject*) { addElement("Slider"); }

    void onToggleVisible(CCObject*) {
        if (m_selectedElement < 0 || static_cast<std::size_t>(m_selectedElement) >= m_elements.size()) return;
        recordUndo(); m_elements[m_selectedElement].visible = !m_elements[m_selectedElement].visible;
        saveElements(); rebuildEditor();
    }

    void onChangeSprite(CCObject*) {
        if (m_selectedElement < 0 || static_cast<std::size_t>(m_selectedElement) >= m_elements.size()) return;
        static std::vector<std::string> sprites = {"Default", "GJ_button_01.png", "GJ_button_02.png", "GJ_button_03.png", "GJ_playBtn_001.png"};
        recordUndo();
        auto& current = m_elements[m_selectedElement].sprite;
        auto it = std::find(sprites.begin(), sprites.end(), current);
        current = it == sprites.end() || ++it == sprites.end() ? sprites.front() : *it;
        saveElements(); rebuildEditor();
    }

    void onSetEvent(CCObject*) {
        if (m_selectedElement < 0 || static_cast<std::size_t>(m_selectedElement) >= m_elements.size()) return;
        recordUndo();
        auto& event = m_elements[m_selectedElement].event;
        event = event.empty() ? "onClick" : "";
        saveElements(); rebuildEditor();
    }

    void onDeleteElement(CCObject*) {
        if (m_selectedElement < 0 || static_cast<std::size_t>(m_selectedElement) >= m_elements.size()) return;
        recordUndo(); m_elements.erase(m_elements.begin() + m_selectedElement);
        m_selectedElement = m_elements.empty() ? -1 : std::min(m_selectedElement, static_cast<int>(m_elements.size()) - 1);
        saveElements(); rebuildEditor();
    }

    void onUndo(CCObject*) {
        if (m_undo.empty()) return;
        m_redo.push_back(serialized());
        auto state = m_undo.back(); m_undo.pop_back(); restore(state);
    }

    void onRedo(CCObject*) {
        if (m_redo.empty()) return;
        m_undo.push_back(serialized());
        auto state = m_redo.back(); m_redo.pop_back(); restore(state);
    }

    void onOpenScript(CCObject*) {
        if (m_selectedElement < 0 || static_cast<std::size_t>(m_selectedElement) >= m_elements.size()) {
            FLAlertLayer::create("Script Editor", "Select an element first.", "OK")->show(); return;
        }
        m_textEditorMode = 1;
        showTextEditor("SCRIPT / CONTENT EDITOR", m_elements[m_selectedElement].content);
    }

    void onTextEditorSave(CCObject*) {
        if (!m_textEditorInput) return;
        auto value = cleanField(m_textEditorInput->getString());
        if (m_textEditorMode == 1 && m_selectedElement >= 0 &&
            static_cast<std::size_t>(m_selectedElement) < m_elements.size()) {
            recordUndo(); m_elements[m_selectedElement].content = value; saveElements();
        }
        if (m_textEditorLayer) {
            m_textEditorLayer->removeFromParentAndCleanup(true);
            m_textEditorLayer = nullptr; m_textEditorInput = nullptr;
        }
        rebuildEditor();
    }

    void onTextEditorCancel(CCObject*) {
        if (m_textEditorLayer) {
            m_textEditorLayer->removeFromParentAndCleanup(true);
            m_textEditorLayer = nullptr; m_textEditorInput = nullptr;
        }
    }

    void onPreview(CCObject*) { buildPreview(); }
    void onPreviewElement(CCObject* sender) {
        auto index = static_cast<std::size_t>(sender->getTag());
        if (index >= m_elements.size()) return;
        auto const& e = m_elements[index];
        FLAlertLayer::create(e.name.c_str(), e.content.c_str(), "OK")->show();
    }
    void onClosePreview(CCObject*) { clearPage(m_previewLayer); }

    void onOpenExport(CCObject*) { buildExportManager(); }

    void onSaveExport(CCObject*) {
        if (!m_exportNameInput || !m_exportDescriptionInput || !m_exportIDInput || !m_exportRepoInput) return;
        auto name = cleanField(m_exportNameInput->getString());
        auto description = cleanField(m_exportDescriptionInput->getString());
        auto id = cleanField(m_exportIDInput->getString());
        auto repo = cleanField(m_exportRepoInput->getString());
        if (name.empty() || id.empty()) {
            FLAlertLayer::create("Export Settings", "Mod Name and Mod ID are required.", "OK")->show(); return;
        }
        if (id.find(' ') != std::string::npos || id.find('.') == std::string::npos) {
            FLAlertLayer::create("Invalid Mod ID", "Use a Geode ID such as author.mod-name.", "OK")->show(); return;
        }
        Mod::get()->setSavedValue("export-name", name);
        Mod::get()->setSavedValue("export-description", description);
        Mod::get()->setSavedValue("export-id", id);
        Mod::get()->setSavedValue("export-repository", repo);
        Mod::get()->saveData();
        FLAlertLayer::create("Export Settings Saved", "Export metadata was saved. Remote builds still require a secure GitHub build integration.", "OK")->show();
    }

    void onCloseExport(CCObject*) {
        clearPage(m_exportLayer);
        if (m_editorLayer) rebuildEditor();
    }

    void onInstallLatest(CCObject*) {
        using namespace geode::utils::web;
        if (m_installing) {
            m_updateTask.cancel(); finishInstall(); hideUpdateProgress();
            FLAlertLayer::create("Download Cancelled", "The current update request was cancelled.", "OK")->show();
            return;
        }
        m_installing = true; setInstallButtonText("Cancel");
        setUpdateProgress("Preparing", 0.08f);
        setUpdateProgress("Contacting GitHub", 0.22f);
        auto request = WebRequest().header("Accept", "application/vnd.github+json")
            .userAgent("Build.geode-Updater")
            .get("https://api.github.com/repos/almofadaer/Mod-test/releases/latest");

        m_updateTask.spawn(std::move(request), [this](WebResponse response) {
            if (!response.ok()) { updateError("Update Failed", "Could not contact GitHub. Check your Internet connection."); return; }
            auto parsed = response.json();
            if (!parsed) { updateError("Update Failed", "GitHub returned an invalid release response."); return; }
            auto versionValue = parsed.unwrap()["tag_name"].asString();
            std::string version = versionValue ? versionValue.unwrap() : "Latest";
            auto assets = parsed.unwrap()["assets"].asArray();
            if (!assets) { updateError("Update Failed", "The latest release has no downloadable assets."); return; }
            std::string url;
            for (auto const& asset : assets.unwrap()) {
                auto name = asset["name"].asString();
                auto download = asset["browser_download_url"].asString();
                if (name && download && name.unwrap().ends_with(".geode")) { url = download.unwrap(); break; }
            }
            if (url.empty()) { updateError("Update Failed", "No .geode package was found in the latest release."); return; }

            Ref<BuildGeodeWorkspace> self(this);
            setDownloadProgress(version, 0, 0);
            auto task = WebRequest().userAgent("Build.geode-Updater")
                .onProgress([self, version](WebProgress const& progress) {
                    auto received = progress.downloaded(), total = progress.downloadTotal();
                    geode::queueInMainThread([self, version, received, total] {
                        if (self) self->setDownloadProgress(version, received, total);
                    });
                }).get(url);

            m_updateTask.spawn(std::move(task), [this](WebResponse package) {
                if (!package.ok()) { updateError("Update Failed", "The latest .geode package could not be downloaded."); return; }
                setUpdateProgress("Installing", 0.88f);
                auto path = Mod::get()->getPackagePath();
                if (path.empty()) { updateError("Install Failed", "Geode did not provide the current package path."); return; }
                auto installed = package.into(path);
                if (!installed) { updateError("Install Failed", "The new package could not replace the installed mod."); return; }
                setUpdateProgress("Installing", 1.f);
                finishInstall();
                FLAlertLayer::create("Update Installed", "Build.geode was updated. Geometry Dash will restart to load the new version.", "OK")->show();
                geode::utils::game::restart(true);
            });
        });
    }

    void onClose(CCObject*) { CCDirector::sharedDirector()->popScene(); }
};

class $modify(BuildGeodeMenuLayer, MenuLayer) {
    bool init() {
        if (!MenuLayer::init()) return false;
        auto menu = this->getChildByID("bottom-menu");
        if (!menu) { log::error("Build.geode: bottom-menu was not found"); return true; }
        auto sprite = ButtonSprite::create("Build");
        sprite->setScale(0.62f);
        auto item = CCMenuItemSpriteExtra::create(
            sprite, this, menu_selector(BuildGeodeMenuLayer::onBuildGeode)
        );
        item->setID("build-geode-button"_spr);
        menu->addChild(item); menu->updateLayout();
        return true;
    }

    void onBuildGeode(CCObject*) {
        auto scene = CCScene::create();
        auto workspace = BuildGeodeWorkspace::create();
        if (workspace) {
            scene->addChild(workspace);
            CCDirector::sharedDirector()->pushScene(scene);
        }
    }
};
