#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/LevelManagerDelegate.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Toggler.hpp>
#include <Geode/binding/SelectArtDelegate.hpp>
#include <cue/ListNode.hpp>
#include <vector>

using namespace geode::prelude;

class SelectArtLayer;

struct LevelRewardEntry {
    int levelId = 0;
    std::string levelName;
    std::string creatorName;
    int reward = 0;
};

class GDXGauntletManagePopup;

class GDXAddGauntletPopup : public Popup, public LevelManagerDelegate, public SelectArtDelegate {
public:
    static GDXAddGauntletPopup* create(GDXGauntletManagePopup* owner, bool localMode = false);
    static GDXAddGauntletPopup* create(GDXGauntletManagePopup* owner, const matjson::Value& gauntlet, int index, bool localMode = false);

private:
    struct PendingLevelFetch {
        std::string key;
        std::string query;
        int levelId = 0;
        int reward = 0;
        size_t index = 0;
    };

    static constexpr size_t MAX_LEVELS = 5;

    bool init() override;
    void onClose(CCObject* sender) override;
    void onSave(CCObject* sender);
    void onCancel(CCObject* sender);
    void onAddLevel(CCObject* sender);
    void onPickColor(CCObject* sender);
    void onPickBackground(CCObject* sender);
    void onDeleteLevel(CCObject* sender);
    void onMoveLevelUp(CCObject* sender);
    void onMoveLevelDown(CCObject* sender);
    void onToggleFeatured(CCObject* sender);
    void onAddSprite(CCObject* sender);
    void updateLocalSpriteNameLabel();
    void refreshLevelList();
    void createAddLevelCell();
    void showTab(bool settings);
    void updateLevelIndexLabels();
    void applyEditMode();
    void updateBgIcon();
    void updateFeatureToggleState();
    void loadNextPendingLevel();
    LevelCell* createLevelCellFromLevel(GJGameLevel* level, int reward);
    void selectArtClosed(SelectArtLayer* layer) override;
    void configureLevelCell(LevelCell* cell, int reward);

    void loadLevelsFinished(cocos2d::CCArray* levels, char const* key, int type) override;
    void loadLevelsFailed(char const* key, int type) override;

    GDXGauntletManagePopup* m_owner = nullptr;
    int m_pendingLevelId = 0;
    bool m_searchingLevel = false;
    bool m_unsaved = true;
    std::string m_pendingSearchKey;
    TextInput* m_nameInput = nullptr;
    TextInput* m_gauntletReward = nullptr;
    TextInput* m_descriptionInput = nullptr;
    TextInput* m_suggestedByInput = nullptr;
    TextInput* m_spriteByInput = nullptr;
    int m_bgIndex = 14;
    Button* m_bgIndexButton = nullptr;
    cocos2d::CCSprite* m_bgIconSpr = nullptr;
    TextInput* m_levelInput = nullptr;
    // last cell of the level list, kept so its text survives list refreshes
    Ref<CCNode> m_addLevelCell;
    Toggler* m_levelsTab = nullptr;
    Toggler* m_settingsTab = nullptr;
    Button* m_addSpriteBtn = nullptr;
    cue::ListNode* m_optionsList = nullptr;
    cue::ListNode* m_levelList = nullptr;
    cocos2d::ccColor3B m_selectedColor = {255, 255, 255};
    cocos2d::CCSprite* m_colorSpr = nullptr;
    ColorPickPopup* m_colorPopup = nullptr;
    Toggler* m_featureToggle = nullptr;
    bool m_isFeatured = false;
    std::vector<LevelRewardEntry> m_levels;
    std::vector<LevelCell*> m_levelCells;
    std::vector<PendingLevelFetch> m_pendingLevelFetches;
    bool m_editMode = false;
    int m_editIndex = -1;
    bool m_localMode = false;
    matjson::Value m_editGauntlet;
    std::string m_spritePath;
    Label* m_spriteNameLabel = nullptr;
    cocos2d::CCMenu* m_settingsMenu = nullptr;
    async::TaskHolder<> m_addGauntletTask;
    async::TaskHolder<> m_addSpriteTask;
};
