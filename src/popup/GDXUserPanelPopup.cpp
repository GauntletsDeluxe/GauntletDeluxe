#include <Geode/Geode.hpp>
#include "GDXUserPanelPopup.hpp"
#include "../include/GDXConstant.hpp"
#include "Geode/ui/General.hpp"
#include "Geode/ui/TextInput.hpp"
#include "Geode/ui/Button.hpp"
#include <Geode/ui/Label.hpp>
#include "Geode/utils/general.hpp"
#include <Geode/ui/ProcessPopup.hpp>
#include <dankmeme.argon/argon.hpp>

using namespace geode::prelude;

constexpr float kListWidth = 340.f;
constexpr float kListHeight = 180.f;
constexpr float kCellHeight = 28.f;

GDXUserPanelPopup* GDXUserPanelPopup::create() {
    auto ret = new GDXUserPanelPopup();
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GDXUserPanelPopup::init() {
    if (!Popup::init(400.f, 280.f)) {
        return false;
    }

    setTitle("Gauntlet Deluxe User Management");
    addSideArt(m_buttonMenu, SideArt::All, SideArtStyle::PopupGold, false);

    // look up a user by account id
    m_accountIdInput = TextInput::create(115.f, "Account ID", "chatFont.fnt");
    m_accountIdInput->setLabel("Target Account ID");
    m_accountIdInput->setCommonFilter(CommonFilter::Int);
    m_accountIdInput->setZOrder(2);
    m_mainLayer->addChildAtPosition(m_accountIdInput, Anchor::Top, {72.f, -60.f});

    // check button on the provided accountId
    auto findBtn = Button::createWithSpriteFrameName("gj_findBtn_001.png");
    findBtn->setActivateCallback([this](CCObject* sender) {
        GDXUserPanelPopup::onFindAccountID(sender);
    });
    findBtn->setScale(0.75f);
    findBtn->setZOrder(2);
    m_mainLayer->addChildAtPosition(findBtn, Anchor::Top, {152.f, -60.f}, false);

    // search the list by username
    m_usernameSearchInput = TextInput::create(170.f, "Username", "chatFont.fnt");
    m_usernameSearchInput->setLabel("Search Username");
    m_usernameSearchInput->setCommonFilter(CommonFilter::Alphanumeric);
    m_usernameSearchInput->setMaxCharCount(20);
    m_usernameSearchInput->setZOrder(2);
    m_usernameSearchInput->setCallback([this](std::string const& text) {
        m_searchQuery = text;
        fetchUsers(1);
    });
    m_mainLayer->addChildAtPosition(m_usernameSearchInput, Anchor::Top, {-85.f, -60.f});

    m_userList = cue::ListNode::create({kListWidth, kListHeight}, {191, 114, 62, 255}, cue::ListBorderStyle::Comments);
    m_userList->setCellHeight(kCellHeight);
    if (auto contentLayer = m_userList->getScrollLayer()->m_contentLayer) {
        auto layout = ColumnLayout::create();
        layout->setGap(0.f);
        layout->setAutoGrowAxis(0.f);
        layout->setAxisReverse(true);
        contentLayer->setLayout(layout);
    }
    m_mainLayer->addChildAtPosition(m_userList, Anchor::Bottom, {0.f, 115.f});

    auto scrollBar = Scrollbar::create(m_userList->getScrollLayer());
    m_userList->addChildAtPosition(scrollBar, Anchor::Right, {10.f, 0.f});

    m_listSpinner = LoadingSpinner::create(40.f);
    m_userList->addChildAtPosition(m_listSpinner, Anchor::Center, CCPointZero);

    // below the list: previous page, the totals, next page
    m_pageInfoLabel = Label::create("Loading users...", "goldFont.fnt");
    m_pageInfoLabel->setLimitLabelWidth(200.f, 0.35f, 0.15f);
    m_mainLayer->addChildAtPosition(m_pageInfoLabel, Anchor::Bottom, {0.f, 15.f});

    auto prevSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    m_prevPageBtn = Button::createWithNode(prevSpr, [this](Button*) {
        if (m_page > 1) fetchUsers(m_page - 1);
    });
    m_mainLayer->addChildAtPosition(m_prevPageBtn, Anchor::Left, {-20.f, 0.f});

    auto nextSpr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
    nextSpr->setFlipX(true);
    m_nextPageBtn = Button::createWithNode(nextSpr, [this](Button*) {
        if (m_page < m_totalPages) fetchUsers(m_page + 1);
    });
    m_mainLayer->addChildAtPosition(m_nextPageBtn, Anchor::Right, {20.f, 0.f});

    updatePageInfo();
    fetchUsers(1);

    return true;
};

void GDXUserPanelPopup::onFindAccountID(CCObject* sender) {
    auto accountIdStr = m_accountIdInput->getString();
    int accountId = numFromString<int>(accountIdStr).unwrapOr(0);
    if (accountId <= 0) {
        Notification::create("Please enter an account ID", NotificationIcon::Warning)->show();
        return;
    }

    auto upopup = ProcessPopup::create("Looking up user...");
    upopup->show();

    auto url = std::string(gdx::baseApiUrl()) + "/getUser";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = argon::getGameAccountData().accountId;
    body["targetAccountId"] = accountId;

    m_findAccountTask.spawn([self = gdx::mainThreadRef(this), upopupRef = gdx::mainThreadRef(upopup), accountId, url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto fail = [upopupRef](std::string message) -> arc::Future<> {
            co_await async::waitForMainThread([upopupRef, message = std::move(message)] {
                upopupRef->setFailure(message);
            });
        };

        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await fail("Authentication failed.");
            co_return;
        }

        body["argonToken"] = std::move(token);
        auto response = co_await utils::web::WebRequest()
                            .url(url)
                            .header("Content-Type", "application/json")
                            .bodyJSON(body)
                            .post(url);
        if (response.error() || response.cancelled() || !response.ok()) {
            co_await fail(gdx::getResponseMessage(response, "Request failed"));
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            co_await fail("Invalid response");
            co_return;
        }

        auto userData = std::move(jsonResult).unwrap();
        if (!userData.isObject() || !userData["success"].asBool().unwrapOr(false)) {
            co_await fail("User not found");
            co_return;
        }

        GDXUserSettings settings;
        settings.accountId = accountId;
        settings.username = userData["username"].asString().unwrapOr("Unknown");
        settings.isExcluded = userData["isExcluded"].asBool().unwrapOr(false);
        settings.isContributor = userData["isContributor"].asBool().unwrapOr(false);
        settings.isLeaderboardMod = userData["isLeaderboardMod"].asBool().unwrapOr(false);
        settings.gauntletPoints = userData["gauntletPoints"].asInt().unwrapOr(0);
        settings.levelPoints = userData["levelPoints"].asInt().unwrapOr(0);

        co_await async::waitForMainThread([self, upopupRef, settings = std::move(settings)] {
            // closing the progress popup cancels the lookup
            if (!upopupRef->getParent()) return;
            static_cast<Popup*>(upopupRef.get())->onClose(nullptr);
            self->openUserSettings(settings);
        });
        co_return; }, []() {});
}

void GDXUserPanelPopup::openUserSettings(GDXUserSettings settings) {
    if (auto popup = GDXUserSettingsPopup::create(this, std::move(settings))) popup->show();
}

void GDXUserPanelPopup::refreshUsers() {
    fetchUsers(m_page);
}

CCNode* GDXUserPanelPopup::createUserCell(matjson::Value const& entry, float width) {
    auto username = entry["username"].asString().unwrapOr("Unknown");
    int accountId = entry["accountId"].asInt().unwrapOr(0);
    bool isManager = entry["isManager"].asBool().unwrapOr(false);
    bool isContributor = entry["isContributor"].asBool().unwrapOr(false);
    bool isLeaderboardMod = entry["isLeaderboardMod"].asBool().unwrapOr(false);
    bool isExcluded = entry["isExcluded"].asBool().unwrapOr(false);
    int gauntletPoints = entry["gauntletPoints"].asInt().unwrapOr(0);
    int levelPoints = entry["levelPoints"].asInt().unwrapOr(0);

    auto cell = CCLayer::create();
    cell->setContentSize({width, kCellHeight});

    GDXUserSettings settings{accountId, username, isExcluded, isContributor, isLeaderboardMod, gauntletPoints, levelPoints};

    // opens the settings of the user
    auto settingsBtn = Button::createWithSpriteFrameName("accountBtn_settings_001.png", [this, settings = std::move(settings)](Button*) {
        openUserSettings(settings);
    });
    settingsBtn->setScale(22.f / settingsBtn->getContentHeight());
    settingsBtn->setSwallowTouches(false);
    settingsBtn->setDragCancelDistance(5.f);
    settingsBtn->setPosition({width - 18.f, kCellHeight / 2.f});
    cell->addChild(settingsBtn);

    constexpr float textX = 10.f;
    auto nameLabel = Label::create(username, "goldFont.fnt");
    nameLabel->setAnchorPoint({0.f, 0.5f});
    nameLabel->setScale(0.5f);
    nameLabel->setPosition({textX, kCellHeight / 2.f + 5.f});
    cell->addChild(nameLabel);

    auto idLabel = Label::create(fmt::format("ID: {}", accountId), "chatFont.fnt");
    idLabel->setAnchorPoint({0.f, 0.5f});
    idLabel->setScale(0.45f);
    idLabel->setColor({0, 0, 0});
    idLabel->setPosition({textX, 6.f});
    cell->addChild(idLabel);

    // the user's points, each with its sprite on the left of the count
    auto pointsMenu = CCMenu::create();
    pointsMenu->setAnchorPoint({0.f, 0.5f});
    // ends right before the settings button
    pointsMenu->setContentSize({width - 116.f, 14.f});
    pointsMenu->setPosition({80.f, 14.f});
    pointsMenu->setLayout(RowLayout::create()
            ->setGap(4.f)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoScale(false));

    auto addPoints = [pointsMenu](char const* spriteFrame, float spriteScale, int points) {
        auto sprite = CCSprite::createWithSpriteFrameName(spriteFrame);
        if (sprite) {
            sprite->setScale(spriteScale);
            pointsMenu->addChild(sprite);
        }
        auto label = Label::create(GameToolbox::pointsToString(points).c_str(), "bigFont.fnt");
        label->setScale(0.3f);
        pointsMenu->addChild(label);
    };
    addPoints("GDX_gauntletPoint.png"_spr, 0.2f, gauntletPoints);
    addPoints("GDX_levelPoint.png"_spr, 0.15f, levelPoints);
    pointsMenu->updateLayout();
    cell->addChild(pointsMenu);

    // the user's roles as badges, on the right side of the username
    auto badgeMenu = CCMenu::create();
    badgeMenu->setAnchorPoint({0.f, 0.5f});
    badgeMenu->setContentSize({80.f, 14.f});
    badgeMenu->setPosition({textX + nameLabel->getScaledContentSize().width + 6.f, kCellHeight / 2.f});
    badgeMenu->setLayout(RowLayout::create()
            ->setGap(3.f)
            ->setAxisAlignment(AxisAlignment::Start)
            ->setAutoScale(false));

    auto addBadge = [badgeMenu](char const* spriteFrame) {
        auto badge = CCSprite::createWithSpriteFrameName(spriteFrame);
        if (!badge) {
            return;
        }
        badge->setScale(14.f / badge->getContentHeight());
        badgeMenu->addChild(badge);
    };
    if (isManager) addBadge("GDX_manager_badge.png"_spr);
    if (isContributor) addBadge("GDX_contributor_badge.png"_spr);
    if (isLeaderboardMod) addBadge("GDX_leaderboard_badge.png"_spr);
    if (isExcluded) addBadge("GJ_deleteIcon_001.png");  // no badge of its own, so a delete icon marks excluded users
    badgeMenu->updateLayout();
    cell->addChild(badgeMenu);

    return cell;
}

void GDXUserPanelPopup::updatePageInfo() {
    if (m_pageInfoLabel) {
        if (m_totalUsers <= 0) {
            m_pageInfoLabel->setText("No users found");
        } else {
            int first = (m_page - 1) * kUsersPerPage + 1;
            int last = std::min(m_page * kUsersPerPage, m_totalUsers);
            m_pageInfoLabel->setText(fmt::format("Page {}/{} | {}-{} of {} users", m_page, m_totalPages, first, last, m_totalUsers));
        }
    }
    if (m_prevPageBtn) m_prevPageBtn->setVisible(m_page > 1);
    if (m_nextPageBtn) m_nextPageBtn->setVisible(m_page < m_totalPages);
}

void GDXUserPanelPopup::fetchUsers(int page) {
    if (!m_userList) return;

    if (m_listSpinner) m_listSpinner->setVisible(true);
    m_userList->clear();

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + "/getUsers";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["argonToken"] = "";
    body["page"] = page;
    body["perPage"] = kUsersPerPage;
    body["search"] = m_searchQuery;

    auto self = Ref<GDXUserPanelPopup>(this);
    m_fetchUsersTask.spawn([self = std::move(self), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto fail = [](Ref<GDXUserPanelPopup> self, std::string message) -> arc::Future<> {
            co_await async::waitForMainThread([self = std::move(self), message = std::move(message)]() {
                if (!self) return;
                if (self->m_listSpinner) self->m_listSpinner->setVisible(false);
                if (self->m_pageInfoLabel) {
                    self->m_pageInfoLabel->setText("Failed to load users");
                }
                Notification::create(message, NotificationIcon::Error)->show();
            });
        };

        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await fail(self, "Authentication failed.");
            co_return;
        }

        body["argonToken"] = std::move(token);
        auto response = co_await utils::web::WebRequest()
                            .url(url)
                            .header("Content-Type", "application/json")
                            .bodyJSON(body)
                            .post(url);

        if (response.error() || response.cancelled() || !response.ok()) {
            co_await fail(self, gdx::getResponseMessage(response, "Failed to load users"));
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            co_await fail(self, "Invalid response");
            co_return;
        }

        auto data = std::move(jsonResult).unwrap();
        if (!data.isObject() || !data["success"].asBool().unwrapOr(false) || !data["users"].isArray()) {
            co_await fail(self, "Failed to load users");
            co_return;
        }

        co_await async::waitForMainThread([self = std::move(self), data = std::move(data)]() mutable {
            if (!self || !self->m_userList) return;

            self->m_page = data["page"].asInt().unwrapOr(1);
            self->m_totalPages = std::max(static_cast<int>(data["totalPages"].asInt().unwrapOr(1)), 1);
            self->m_totalUsers = static_cast<int>(data["total"].asInt().unwrapOr(0));

            for (auto const& entry : data["users"]) {
                if (entry.isObject()) {
                    self->m_userList->addCell(self->createUserCell(entry, kListWidth));
                }
            }
            self->m_userList->updateLayout();
            self->m_userList->scrollToTop();

            if (self->m_listSpinner) self->m_listSpinner->setVisible(false);
            self->updatePageInfo();
        });

        co_return; }, []() {});
}
