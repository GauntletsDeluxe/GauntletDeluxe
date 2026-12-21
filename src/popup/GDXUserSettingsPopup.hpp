#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/Toggler.hpp>
#include <cue/ListNode.hpp>
#include <string>

using namespace geode::prelude;

class GDXUserPanelPopup;

struct GDXUserSettings {
    int accountId = 0;
    std::string username;
    bool isExcluded = false;
    bool isContributor = false;
    bool isLeaderboardMod = false;
    int gauntletPoints = 0;
    int levelPoints = 0;
};

// the options of one user, nothing is sent until they are applied
class GDXUserSettingsPopup : public Popup {
public:
    static GDXUserSettingsPopup* create(GDXUserPanelPopup* parent, GDXUserSettings settings);

private:
    bool init() override;
    void onApply(CCObject* sender);
    void onClose(CCObject* sender) override;
    // only the options that differ from what the user currently has
    matjson::Value getChanges();
    Ref<GDXUserPanelPopup> getPanel();

    // the header can only forward declare the panel, use getPanel() to reach it
    WeakRef<Popup> m_parent;
    GDXUserSettings m_settings;
    cue::ListNode* m_optionsList = nullptr;
    Toggler* m_excludeToggle = nullptr;
    Toggler* m_contributorToggle = nullptr;
    Toggler* m_leaderboardModToggle = nullptr;
    async::TaskHolder<> m_applyTask;
};
