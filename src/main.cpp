#include <Geode/Geode.hpp>
#include <Geode/modify/MenuLayer.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>

using namespace geode::prelude;

class BuildGeodeWorkspace : public CCLayer {
    geode::ScrollLayer* m_projectList = nullptr;
    unsigned int m_projectCount = 0;
    float m_projectRowWidth = 0.f;
    std::vector<std::string> m_projects;
    CCLayerColor* m_projectEditor = nullptr;
    CCLayerColor* m_editorCanvas = nullptr;
    unsigned int m_editorElementCount = 0;
    std::string m_openProject;
    std::vector<std::string> m_editorElements;
    int m_selectedElement = -1;
    CCLabelBMFont* m_inspectorLabel = nullptr;
    CCLabelBMFont* m_layersLabel = nullptr;
    CCLayerColor* m_newProjectDialog = nullptr;
    CCLayerColor* m_workspacePanel = nullptr;
    geode::TextInput* m_projectNameInput = nullptr;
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

    static std::string formatBytes(std::size_t bytes) {
        static char const* units[] = {"B", "KB", "MB", "GB"};
        double value = static_cast<double>(bytes);
        std::size_t unit = 0;
        while (value >= 1024.0 && unit < 3) {
            value /= 1024.0;
            ++unit;
        }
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
        auto byteText = total > 0
            ? fmt::format("{} / {}", formatBytes(received), formatBytes(total))
            : fmt::format("{} / ?", formatBytes(received));
        m_progressBytes->setString(byteText.c_str());
        auto percentText = total > 0 ? fmt::format("{}%", static_cast<int>(ratio * 100.f)) : "--%";
        m_progressPercent->setString(percentText.c_str());
        m_progressFill->setContentSize({m_progressWidth * ratio, 8.f});
        m_progressPanel->setVisible(true);
    }

    void addProjectEntry(char const* name, char const* detail) {
        auto rowWidth = m_projectRowWidth;
        constexpr float rowHeight = 54.f;
        auto entry = CCNode::create();
        entry->setContentSize({rowWidth, rowHeight});

        auto rowBackground = CCLayerColor::create({12, 48, 98, 255}, rowWidth, rowHeight - 4.f);
        rowBackground->setPosition({0.f, 2.f});
        entry->addChild(rowBackground);

        auto title = CCLabelBMFont::create(name, "bigFont.fnt");
        title->setAnchorPoint({0, 0.5f});
        title->setPosition({12.f, 34.f});
        auto titleWidth = title->getContentSize().width;
        auto titleMaxWidth = std::max(40.f, rowWidth - 112.f);
        auto titleScale = titleWidth > 0.f ? std::min(0.52f, titleMaxWidth / titleWidth) : 0.52f;
        title->setScale(titleScale);
        title->setColor({255, 255, 255});
        entry->addChild(title);

        auto subtitle = CCLabelBMFont::create(detail, "goldFont.fnt");
        subtitle->setAnchorPoint({0, 0.5f});
        subtitle->setPosition({12.f, 13.f});
        subtitle->setScale(0.30f);
        subtitle->setColor({210, 230, 255});
        entry->addChild(subtitle);

        auto editSprite = ButtonSprite::create("Edit");
        editSprite->setScale(0.48f);
        auto editButton = CCMenuItemSpriteExtra::create(
            editSprite,
            this,
            menu_selector(BuildGeodeWorkspace::onEditProject)
        );
        editButton->setTag(static_cast<int>(m_projectCount));
        auto editMenu = CCMenu::createWithItem(editButton);
        editMenu->setPosition({rowWidth - 36.f, rowHeight / 2.f});
        entry->addChild(editMenu);

        auto contentHeight = rowHeight * static_cast<float>(m_projectCount + 1);
        m_projectList->m_contentLayer->setContentSize({rowWidth, contentHeight});
        entry->setPosition({0.f, rowHeight * static_cast<float>(m_projectCount)});
        m_projectList->m_contentLayer->addChild(entry);
        ++m_projectCount;
    }

    void openProjectEditor(std::string const& projectName) {
        if (m_projectEditor) {
            m_projectEditor->removeFromParentAndCleanup(true);
            m_projectEditor = nullptr;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto panelWidth = winSize.width * 0.82f;
        auto panelHeight = winSize.height * 0.76f;
        m_projectEditor = CCLayerColor::create({12, 16, 26, 248});
        m_projectEditor->setContentSize(winSize);
        m_projectEditor->setZOrder(80);
        this->addChild(m_projectEditor);

        auto panel = CCLayerColor::create({18, 66, 126, 255}, panelWidth, panelHeight);
        panel->setPosition({(winSize.width - panelWidth) / 2.f, (winSize.height - panelHeight) / 2.f});
        m_projectEditor->addChild(panel);

        auto heading = CCLabelBMFont::create("PROJECT EDITOR", "bigFont.fnt");
        heading->setAnchorPoint({0, 0.5f});
        heading->setScale(0.62f);
        heading->setPosition({22.f, panelHeight - 30.f});
        panel->addChild(heading);

        auto projectLabel = CCLabelBMFont::create(projectName.c_str(), "goldFont.fnt");
        projectLabel->setAnchorPoint({0, 0.5f});
        projectLabel->setScale(0.42f);
        projectLabel->setPosition({24.f, panelHeight - 58.f});
        panel->addChild(projectLabel);

        auto canvasHeight = panelHeight - 112.f;
        m_editorCanvas = CCLayerColor::create({19, 25, 38, 255}, panelWidth - 44.f, canvasHeight);
        m_editorCanvas->setPosition({22.f, 58.f});
        panel->addChild(m_editorCanvas);

        auto canvasTitle = CCLabelBMFont::create("VISUAL EDITOR", "bigFont.fnt");
        canvasTitle->setScale(0.42f);
        canvasTitle->setPosition({(panelWidth - 44.f) / 2.f, canvasHeight - 24.f});
        m_editorCanvas->addChild(canvasTitle);

        auto hint = CCLabelBMFont::create("Add an element using the tools below", "goldFont.fnt");
        hint->setScale(0.32f);
        hint->setPosition({(panelWidth - 44.f) / 2.f, canvasHeight - 49.f});
        m_editorCanvas->addChild(hint);

        m_editorElements = geode::Mod::get()->getSavedValue<std::vector<std::string>>(
            "elements_" + projectName, std::vector<std::string>{}
        );
        m_selectedElement = -1;

        auto makeTool = [&](char const* text, SEL_MenuHandler handler) {
            auto sprite = ButtonSprite::create(text);
            sprite->setScale(0.42f);
            return CCMenuItemSpriteExtra::create(sprite, this, handler);
        };
        auto toolsMenu = CCMenu::create();
        toolsMenu->addChild(makeTool("+ Button", menu_selector(BuildGeodeWorkspace::onAddButtonElement)));
        toolsMenu->addChild(makeTool("+ Text", menu_selector(BuildGeodeWorkspace::onAddTextElement)));
        toolsMenu->addChild(makeTool("+ Popup", menu_selector(BuildGeodeWorkspace::onAddPopupElement)));
        toolsMenu->alignItemsHorizontallyWithPadding(8.f);
        toolsMenu->setPosition({panelWidth * 0.34f, 30.f});
        panel->addChild(toolsMenu);

        m_inspectorLabel = CCLabelBMFont::create("INSPECTOR\\nSelect a layer to inspect it", "goldFont.fnt");
        m_inspectorLabel->setAnchorPoint({0, 1});
        m_inspectorLabel->setScale(0.30f);
        m_inspectorLabel->setPosition({panelWidth - 126.f, canvasHeight + 42.f});
        panel->addChild(m_inspectorLabel);

        m_layersLabel = CCLabelBMFont::create("LAYERS", "goldFont.fnt");
        m_layersLabel->setAnchorPoint({0, 1});
        m_layersLabel->setScale(0.30f);
        m_layersLabel->setPosition({panelWidth - 126.f, canvasHeight - 18.f});
        panel->addChild(m_layersLabel);

        auto toggleSprite = ButtonSprite::create("Hide");
        toggleSprite->setScale(0.40f);
        auto toggleButton = CCMenuItemSpriteExtra::create(
            toggleSprite, this, menu_selector(BuildGeodeWorkspace::onToggleSelectedElement)
        );
        auto deleteSprite = ButtonSprite::create("Delete");
        deleteSprite->setScale(0.40f);
        auto deleteButton = CCMenuItemSpriteExtra::create(
            deleteSprite, this, menu_selector(BuildGeodeWorkspace::onDeleteSelectedElement)
        );
        auto inspectorMenu = CCMenu::create();
        inspectorMenu->addChild(toggleButton);
        inspectorMenu->addChild(deleteButton);
        inspectorMenu->alignItemsHorizontallyWithPadding(6.f);
        inspectorMenu->setPosition({panelWidth - 78.f, 30.f});
        panel->addChild(inspectorMenu);

        for (std::size_t i = 0; i < m_editorElements.size(); ++i) {
            auto const& element = m_editorElements[i];
            auto item = CCLabelBMFont::create(element.c_str(), "goldFont.fnt");
            item->setScale(0.38f);
            item->setPosition({
                m_editorCanvas->getContentSize().width / 2.f,
                m_editorCanvas->getContentSize().height - 92.f - 30.f * static_cast<float>(i)
            });
            item->setTag(static_cast<int>(i));
            m_editorCanvas->addChild(item);
        }
        refreshEditorPanels();

        auto closeSprite = ButtonSprite::create("Back to Projects");
        closeSprite->setScale(0.55f);
        auto closeButton = CCMenuItemSpriteExtra::create(
            closeSprite, this, menu_selector(BuildGeodeWorkspace::onCloseProjectEditor)
        );
        auto closeMenu = CCMenu::createWithItem(closeButton);
        closeMenu->setPosition({panelWidth - 82.f, panelHeight - 30.f});
        panel->addChild(closeMenu);

        m_openProject = projectName;
        m_editorElementCount = static_cast<unsigned int>(m_editorElements.size());
    }


    std::string elementStorageKey() const {
        return "elements_" + m_openProject;
    }

    void saveEditorElements() {
        if (m_openProject.empty()) return;
        geode::Mod::get()->setSavedValue(elementStorageKey(), m_editorElements);
        geode::Mod::get()->saveData();
    }

    void refreshEditorPanels() {
        if (m_layersLabel) {
            std::string layers = "LAYERS";
            for (std::size_t i = 0; i < m_editorElements.size(); ++i) {
                layers += "\\n" + std::to_string(i + 1) + ". " + m_editorElements[i];
            }
            m_layersLabel->setString(layers.c_str());
        }
        if (m_inspectorLabel) {
            std::string info = m_selectedElement >= 0 &&
                static_cast<std::size_t>(m_selectedElement) < m_editorElements.size()
                ? "SELECTED: " + m_editorElements[m_selectedElement] + "\\nVisible: Yes"
                : "INSPECTOR\\nSelect a layer to inspect it";
            m_inspectorLabel->setString(info.c_str());
        }
    }

    void addEditorElement(std::string const& type) {
        if (!m_editorCanvas) return;
        m_editorElements.push_back(type);
        auto index = static_cast<int>(m_editorElements.size() - 1);
        auto labelText = type == "Button" ? "[ Button ]" :
            type == "Text" ? "Text Element" : "Popup Preview";
        auto item = CCLabelBMFont::create(labelText, "goldFont.fnt");
        item->setScale(0.42f);
        item->setPosition({
            m_editorCanvas->getContentSize().width / 2.f,
            m_editorCanvas->getContentSize().height - 92.f - 30.f * index
        });
        item->setTag(index);
        m_editorCanvas->addChild(item);
        m_selectedElement = index;
        saveEditorElements();
        refreshEditorPanels();
    }

    void onAddButtonElement(CCObject*) { addEditorElement("Button"); }
    void onAddTextElement(CCObject*) { addEditorElement("Text"); }
    void onAddPopupElement(CCObject*) { addEditorElement("Popup"); }

    void onToggleSelectedElement(CCObject*) {
        if (m_selectedElement < 0 ||
            static_cast<std::size_t>(m_selectedElement) >= m_editorElements.size()) return;
        m_editorElements[m_selectedElement] += " (hidden)";
        saveEditorElements();
        refreshEditorPanels();
        FLAlertLayer::create("Visibility Updated", "The selected layer is marked hidden in the project data.", "OK")->show();
    }

    void onDeleteSelectedElement(CCObject*) {
        if (m_selectedElement < 0 ||
            static_cast<std::size_t>(m_selectedElement) >= m_editorElements.size()) return;
        m_editorElements.erase(m_editorElements.begin() + m_selectedElement);
        m_selectedElement = -1;
        saveEditorElements();

        if (m_editorCanvas) {
            std::vector<CCNode*> oldItems;
            for (CCNode* node : m_editorCanvas->getChildrenExt()) {
                if (node && node->getTag() >= 0) oldItems.push_back(node);
            }
            for (auto node : oldItems) {
                node->removeFromParentAndCleanup(true);
            }

            for (std::size_t i = 0; i < m_editorElements.size(); ++i) {
                auto const& element = m_editorElements[i];
                auto labelText = element.starts_with("Button") ? "[ Button ]" :
                    element.starts_with("Text") ? "Text Element" : "Popup Preview";
                auto item = CCLabelBMFont::create(labelText, "goldFont.fnt");
                item->setScale(0.38f);
                item->setPosition({
                    m_editorCanvas->getContentSize().width / 2.f,
                    m_editorCanvas->getContentSize().height - 92.f - 30.f * static_cast<float>(i)
                });
                item->setTag(static_cast<int>(i));
                m_editorCanvas->addChild(item);
            }
        }
        refreshEditorPanels();
    }

    void onEditProject(CCObject* sender) {
        auto index = static_cast<std::size_t>(sender->getTag());
        if (index >= m_projects.size()) return;
        openProjectEditor(m_projects[index]);
    }

    void onCloseProjectEditor(CCObject*) {
        if (m_projectEditor) {
            m_projectEditor->removeFromParentAndCleanup(true);
            m_projectEditor = nullptr;
            m_editorCanvas = nullptr;
            m_inspectorLabel = nullptr;
            m_layersLabel = nullptr;
        }
        m_openProject.clear();
    }

    void setUpdateProgress(char const* status, float progress) {
        if (!m_progressPanel) return;
        auto ratio = std::clamp(progress, 0.f, 1.f);
        m_progressLabel->setString(status);
        auto percentText = fmt::format("{}%", static_cast<int>(ratio * 100.f));
        m_progressPercent->setString(percentText.c_str());
        m_progressBytes->setString("Update process");
        m_progressFill->setContentSize({m_progressWidth * ratio, 8.f});
        m_progressPanel->setVisible(true);
    }

    void hideUpdateProgress() {
        if (m_progressPanel) m_progressPanel->setVisible(false);
    }

    void setInstallButtonText(char const* text) {
        if (m_installButton) {
            auto sprite = ButtonSprite::create(text);
            sprite->setScale(0.62f);
            m_installButton->setNormalImage(sprite);
        }
    }

    void finishInstallOperation() {
        m_installing = false;
        setInstallButtonText("Install Latest Build");
    }

    void showUpdateError(char const* title, char const* message) {
        finishInstallOperation();
        hideUpdateProgress();
        FLAlertLayer::create(title, message, "OK")->show();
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
        if (!CCLayer::init()) {
            return false;
        }

        // Dedicated full-screen workspace layer with a clear blue background.
        auto background = CCLayerColor::create({35, 112, 205, 255});
        background->setContentSize(winSize);
        background->setPosition({0.f, 0.f});
        this->addChild(background, -10);

        auto panelWidth = winSize.width * 0.86f;
        auto panelHeight = winSize.height * 0.78f;
        auto panel = CCLayerColor::create({18, 66, 126, 255}, panelWidth, panelHeight);
        panel->setPosition({
            (winSize.width - panelWidth) / 2,
            (winSize.height - panelHeight) / 2
        });
        m_workspacePanel = panel;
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
        auto projectListWidth = panelWidth - 60.f;
        m_projectList = geode::ScrollLayer::create({
            projectListWidth,
            scrollHeight
        });
        m_projectRowWidth = projectListWidth - 12.f;
        m_projectList->setPosition({30.f, 64.f});
        panel->addChild(m_projectList);

        m_projects = geode::Mod::get()->getSavedValue<std::vector<std::string>>(
            "projects", std::vector<std::string>{"Mod Test"}
        );
        if (m_projects.empty()) {
            m_projects.push_back("Mod Test");
            geode::Mod::get()->setSavedValue("projects", m_projects);
            geode::Mod::get()->saveData();
        }
        m_projectCount = 0;
        m_projectList->m_contentLayer->setContentSize({
            m_projectRowWidth, 54.f
        });
        for (auto const& project : m_projects) {
            addProjectEntry(project.c_str(), project == "Mod Test" ? "GitHub repository: almofadaer/Mod-test" : "Local project");
        }

        auto addSprite = ButtonSprite::create("Add New Project");
        addSprite->setScale(0.62f);
        auto addButton = CCMenuItemSpriteExtra::create(
            addSprite,
            this,
            menu_selector(BuildGeodeWorkspace::onAddProject)
        );
        auto addMenu = CCMenu::createWithItem(addButton);
        addMenu->setPosition({panelWidth * 0.25f, 30.f});
        panel->addChild(addMenu);

        auto installSprite = ButtonSprite::create("Install Latest Build");
        installSprite->setScale(0.62f);
        m_installButton = CCMenuItemSpriteExtra::create(
            installSprite,
            this,
            menu_selector(BuildGeodeWorkspace::onInstallLatest)
        );
        auto installMenu = CCMenu::createWithItem(m_installButton);
        installMenu->setPosition({panelWidth * 0.75f, 30.f});
        panel->addChild(installMenu);

        auto closeSprite = ButtonSprite::create("Close");
        closeSprite->setScale(0.62f);
        auto closeButton = CCMenuItemSpriteExtra::create(
            closeSprite,
            this,
            menu_selector(BuildGeodeWorkspace::onClose)
        );
        auto closeMenu = CCMenu::createWithItem(closeButton);
        closeMenu->setPosition({panelWidth - 54.f, panelHeight - 34.f});
        panel->addChild(closeMenu);

        auto progressPanelWidth = panelWidth * 0.78f;
        m_progressPanel = CCLayerColor::create(
            {18, 66, 126, 250},
            progressPanelWidth,
            104.f
        );
        m_progressPanel->setPosition({
            (winSize.width - progressPanelWidth) / 2,
            (winSize.height - 104.f) / 2
        });
        this->addChild(m_progressPanel, 20);

        m_progressLabel = CCLabelBMFont::create("Preparing", "bigFont.fnt");
        m_progressLabel->setAnchorPoint({0, 0.5f});
        m_progressLabel->setScale(0.52f);
        m_progressLabel->setPosition({20.f, 82.f});
        m_progressPanel->addChild(m_progressLabel);

        m_progressVersion = CCLabelBMFont::create("v0.2.5", "goldFont.fnt");
        m_progressVersion->setAnchorPoint({0, 0.5f});
        m_progressVersion->setScale(0.34f);
        m_progressVersion->setPosition({20.f, 57.f});
        m_progressPanel->addChild(m_progressVersion);

        m_progressBytes = CCLabelBMFont::create("0 B / ?", "goldFont.fnt");
        m_progressBytes->setAnchorPoint({0, 0.5f});
        m_progressBytes->setScale(0.34f);
        m_progressBytes->setPosition({105.f, 57.f});
        m_progressPanel->addChild(m_progressBytes);

        m_progressPercent = CCLabelBMFont::create("0%", "goldFont.fnt");
        m_progressPercent->setAnchorPoint({1, 0.5f});
        m_progressPercent->setScale(0.34f);
        m_progressPercent->setPosition({progressPanelWidth - 20.f, 57.f});
        m_progressPanel->addChild(m_progressPercent);

        auto progressTrack = CCLayerColor::create(
            {8, 42, 86, 255},
            progressPanelWidth - 40.f,
            8.f
        );
        progressTrack->setPosition({20.f, 28.f});
        m_progressPanel->addChild(progressTrack);

        m_progressWidth = progressPanelWidth - 40.f;
        m_progressFill = CCLayerColor::create({110, 220, 255, 255}, 1.f, 8.f);
        m_progressFill->setAnchorPoint({0, 0});
        m_progressFill->setPosition({20.f, 28.f});
        m_progressPanel->addChild(m_progressFill);
        m_progressPanel->setVisible(false);

        return true;
    }

    void onAddProject(CCObject*) {
        if (m_newProjectDialog) {
            m_newProjectDialog->removeFromParentAndCleanup(true);
            m_newProjectDialog = nullptr;
            m_projectNameInput = nullptr;
        }

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        if (m_workspacePanel) m_workspacePanel->setVisible(false);

        // Full-screen page inside the dedicated Build.geode scene.
        m_newProjectDialog = CCLayerColor::create({28, 34, 49, 255});
        m_newProjectDialog->setContentSize(winSize);
        m_newProjectDialog->setPosition({0.f, 0.f});
        m_newProjectDialog->setZOrder(100);
        this->addChild(m_newProjectDialog);

        auto title = CCLabelBMFont::create("CREATE NEW PROJECT", "bigFont.fnt");
        title->setScale(0.72f);
        title->setPosition({winSize.width / 2.f, winSize.height * 0.78f});
        m_newProjectDialog->addChild(title);

        auto subtitle = CCLabelBMFont::create("Choose a name for your project", "goldFont.fnt");
        subtitle->setScale(0.48f);
        subtitle->setPosition({winSize.width / 2.f, winSize.height * 0.68f});
        m_newProjectDialog->addChild(subtitle);

        auto inputWidth = std::min(winSize.width * 0.72f, 420.f);
        m_projectNameInput = geode::TextInput::create(inputWidth, "Project name");
        m_projectNameInput->setPosition({winSize.width / 2.f, winSize.height * 0.56f});
        m_projectNameInput->setMaxCharCount(32);
        m_projectNameInput->setCommonFilter(geode::CommonFilter::Name);
        m_projectNameInput->setTextColor({255, 255, 255, 255});
        m_projectNameInput->setPlaceholderColor({190, 200, 215, 255});
        m_projectNameInput->setCaretColor({255, 255, 255, 255});
        m_projectNameInput->setLabel("PROJECT NAME");
        m_projectNameInput->setFontScale(0.8f);
        m_projectNameInput->setPlaceholderScale(0.8f);
        m_newProjectDialog->addChild(m_projectNameInput);

        auto createSprite = ButtonSprite::create("Create Project");
        createSprite->setScale(0.72f);
        auto createButton = CCMenuItemSpriteExtra::create(
            createSprite, this, menu_selector(BuildGeodeWorkspace::onConfirmCreateProject)
        );
        auto cancelSprite = ButtonSprite::create("Back");
        cancelSprite->setScale(0.72f);
        auto cancelButton = CCMenuItemSpriteExtra::create(
            cancelSprite, this, menu_selector(BuildGeodeWorkspace::onCancelCreateProject)
        );
        auto actions = CCMenu::create();
        actions->addChild(createButton);
        actions->addChild(cancelButton);
        actions->alignItemsHorizontallyWithPadding(30.f);
        actions->setPosition({winSize.width / 2.f, winSize.height * 0.40f});
        m_newProjectDialog->addChild(actions);

        m_projectNameInput->focus();
    }

    void onConfirmCreateProject(CCObject*) {
        if (!m_projectNameInput) return;
        auto name = m_projectNameInput->getString();
        if (name.empty()) {
            FLAlertLayer::create("Project Name Required", "Enter a name before creating the project.", "OK")->show();
            return;
        }
        for (auto const& existing : m_projects) {
            if (existing == name) {
                FLAlertLayer::create("Project Exists", "A project with this name already exists.", "OK")->show();
                return;
            }
        }
        m_projects.push_back(name);
        geode::Mod::get()->setSavedValue("projects", m_projects);
        auto saved = geode::Mod::get()->saveData();
        addProjectEntry(name.c_str(), "Local project");
        onCancelCreateProject(nullptr);
        if (!saved) {
            FLAlertLayer::create("Save Warning", "The project was created in this session, but Geode could not confirm saving it to disk.", "OK")->show();
        }
    }

    void onCancelCreateProject(CCObject*) {
        if (m_newProjectDialog) {
            m_newProjectDialog->removeFromParentAndCleanup(true);
            m_newProjectDialog = nullptr;
            m_projectNameInput = nullptr;
        }
        if (m_workspacePanel) m_workspacePanel->setVisible(true);
    }

    void onInstallLatest(CCObject*) {
        using namespace geode::utils::web;

        if (m_installing) {
            m_updateTask.cancel();
            finishInstallOperation();
            hideUpdateProgress();
            FLAlertLayer::create("Download Cancelled", "The current download or update request was cancelled.", "OK")->show();
            return;
        }

        m_installing = true;
        setInstallButtonText("Cancel");
        setUpdateProgress("Preparing", 0.08f);
        setUpdateProgress("Contacting GitHub", 0.28f);

        auto request = WebRequest()
            .header("Accept", "application/vnd.github+json")
            .userAgent("Build.geode-Updater")
            .get("https://api.github.com/repos/almofadaer/Mod-test/releases/latest");

        m_updateTask.spawn(std::move(request), [this](WebResponse response) {
            if (!response.ok()) {
                showUpdateError(
                    "Update Failed",
                    "Could not contact GitHub. Check your Internet connection and try again."
                );
                return;
            }

            auto parsed = response.json();
            if (!parsed) {
                showUpdateError("Update Failed", "GitHub returned an invalid release response.");
                return;
            }

            auto versionValue = parsed.unwrap()["tag_name"].asString();
            std::string releaseVersion = versionValue ? versionValue.unwrap() : "Latest";

            auto assets = parsed.unwrap()["assets"].asArray();
            if (!assets) {
                showUpdateError("Update Failed", "The latest GitHub release has no downloadable assets.");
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
                showUpdateError(
                    "Update Failed",
                    "No Android .geode package was found in the latest GitHub release."
                );
                return;
            }

            Ref<BuildGeodeWorkspace> self(this);
            setDownloadProgress(releaseVersion, 0, 0);
            auto download = WebRequest()
                .userAgent("Build.geode-Updater")
                .onProgress([self, releaseVersion](WebProgress const& progress) {
                    auto received = progress.downloaded();
                    auto total = progress.downloadTotal();
                    geode::queueInMainThread([self, releaseVersion, received, total] {
                        if (self) self->setDownloadProgress(releaseVersion, received, total);
                    });
                })
                .get(downloadURL);

            m_updateTask.spawn(std::move(download), [this](WebResponse package) {
                if (!package.ok()) {
                    showUpdateError("Update Failed", "The latest .geode package could not be downloaded.");
                    return;
                }

                setUpdateProgress("Installing", 0.88f);
                auto packagePath = geode::Mod::get()->getPackagePath();
                if (packagePath.empty()) {
                    showUpdateError(
                        "Install Failed",
                        "Geode did not provide the current mod package path."
                    );
                    return;
                }

                auto installed = package.into(packagePath);
                if (!installed) {
                    showUpdateError(
                        "Install Failed",
                        "The new package could not replace the installed mod. Check Geode's folder permissions."
                    );
                    return;
                }

                setUpdateProgress("Installing", 1.f);
                FLAlertLayer::create(
                    "Update Installed",
                    "Build.geode was updated successfully. Geometry Dash will restart to load the new version.",
                    "OK"
                )->show();

                geode::utils::game::restart(true);
            });
        });
    }

    void onClose(CCObject*) {
        CCDirector::sharedDirector()->popScene();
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

        auto buildSprite = ButtonSprite::create("Build");
        buildSprite->setScale(0.68f);
        auto button = CCMenuItemSpriteExtra::create(
            buildSprite,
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
            auto workspaceScene = CCScene::create();
            workspaceScene->addChild(workspace);
            CCDirector::sharedDirector()->pushScene(workspaceScene);
        }
    }
};
