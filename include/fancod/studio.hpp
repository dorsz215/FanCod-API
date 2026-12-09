#pragma once

#include "fancod/geode_gdlvl.hpp"

#include <Geode/cocos/include/cocos2d.h>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <asp/fs/Path.hpp>

#include <string>
#include <vector>

namespace fancod::runtime {

struct ProjectLevel {
    std::string fileName;
    std::string name;
    std::string difficulty = "Normal";
    unsigned stars = 1;
    unsigned page = 1;
};

struct StudioProject {
    std::string name = "My Fan Game";
    std::string modId = "example.my-fan-game";
    std::string developer = "Your Name";
    std::string mapName = "Main Levels";
    unsigned pageCount = 1;
    bool worldLevels = false;
    std::string iconFile;
    std::string logoFile;
    std::vector<ProjectLevel> levels;
};

class LevelStudio final : public cocos2d::CCLayer {
public:
    static cocos2d::CCScene* scene();

    bool init();
    void onButton(cocos2d::CCObject* sender);

private:
    bool loadProject();
    bool captureFields();
    bool saveProject();
    void importLevels();
    void pickImage(bool icon);
    void exportProject();
    void setStatus(std::string const& message);
    void buildActionButtons();
    void buildLevelRows();
    asp::fs::Path projectDirectory() const;

    StudioProject m_project;
    asp::fs::Path m_projectDirectory;
    geode::TextInput* m_nameInput = nullptr;
    geode::TextInput* m_modIdInput = nullptr;
    geode::TextInput* m_developerInput = nullptr;
    geode::TextInput* m_mapNameInput = nullptr;
    geode::TextInput* m_pageCountInput = nullptr;
    cocos2d::CCLabelBMFont* m_statusLabel = nullptr;
    geode::ScrollLayer* m_scrollLayer = nullptr;
    cocos2d::CCMenu* m_actionMenu = nullptr;
    cocos2d::CCMenu* m_levelMenu = nullptr;
    cocos2d::CCNode* m_levelRows = nullptr;
    float m_uiScale = 1.f;
    float m_contentWidth = 0.f;
    float m_contentHeight = 0.f;
    std::size_t m_listPage = 0;
};

} // namespace fancod::runtime
