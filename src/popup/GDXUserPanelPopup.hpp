#pragma once

#include <Geode/Geode.hpp>
#include "Geode/ui/LoadingSpinner.hpp"
#include "Geode/ui/NineSlice.hpp"
#include <cue/ListNode.hpp>
#include <Geode/ui/Label.hpp>
#include "GDXUserSettingsPopup.hpp"

using namespace geode::prelude;

class GDXUserPanelPopup : public Popup {
public:
    static GDXUserPanelPopup* create();
    void refreshUsers();

private:
    static constexpr int kUsersPerPage = 20;

    bool init();
    TextInput* m_accountIdInput = nullptr;
    cue::ListNode* m_userList = nullptr;
    TextInput* m_usernameSearchInput = nullptr;
    std::string m_searchQuery;
    LoadingSpinner* m_listSpinner = nullptr;
    Label* m_pageInfoLabel = nullptr;
    Button* m_prevPageBtn = nullptr;
    Button* m_nextPageBtn = nullptr;
    int m_page = 1;
    int m_totalPages = 1;
    int m_totalUsers = 0;

    async::TaskHolder<> m_findAccountTask;
    async::TaskHolder<> m_fetchUsersTask;
    void onFindAccountID(CCObject* sender);
    void fetchUsers(int page);
    void updatePageInfo();
    void openUserSettings(GDXUserSettings settings);
    CCNode* createUserCell(matjson::Value const& entry, float width);
};
