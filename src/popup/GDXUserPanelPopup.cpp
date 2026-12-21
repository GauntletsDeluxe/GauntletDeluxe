#include <Geode/Geode.hpp>
#include "GDXUserPanelPopup.hpp"
#include "GDXOptionsCell.hpp"
#include "../include/GDXConstant.hpp"
#include "Geode/ui/General.hpp"
#include "Geode/ui/TextInput.hpp"
#include "Geode/ui/Button.hpp"
#include <Geode/ui/Label.hpp>
#include <Geode/ui/Toggler.hpp>
#include "Geode/utils/general.hpp"
#include <Geode/ui/ProcessPopup.hpp>
#include <dankmeme.argon/argon.hpp>

using namespace geode::prelude;

constexpr float kLeftColumnWidth = 175.f;
constexpr float kRightColumnX = 350.f;
constexpr float kListWidth = 280.f;
constexpr float kListHeight = 180.f;
constexpr float kCellHeight = 28.f;
constexpr float kManageCellHeight = 32.f;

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
    if (!Popup::init(530.f, 280.f, "GJ_square02.png")) {
        return false;
    }

    setTitle("Gauntlet Deluxe User Management");
    addSideArt(m_buttonMenu, SideArt::All, SideArtStyle::PopupGold, false);

    // left side: the options of the looked up user, hidden until one is looked up
    m_manageList = cue::ListNode::create({kLeftColumnWidth, 210.f}, {191, 114, 62, 255}, cue::ListBorderStyle::CommentsBlue);
    m_manageList->setID("manage-list");
    m_manageList->getScrollLayer()->m_disableMovement = true;
    m_manageList->getScrollLayer()->setVisible(false);
    m_mainLayer->addChildAtPosition(m_manageList, Anchor::Left, {kLeftColumnWidth / 2.f + 15.f, -10.f});

    m_loadingSpinner = LoadingSpinner::create(40.f);
    m_loadingSpinner->setVisible(false);
    m_loadingSpinner->setZOrder(3);
    m_manageList->addChildAtPosition(m_loadingSpinner, Anchor::Center, CCPointZero);

    auto addToggle = [this](char const* title, bool const& state, auto onToggle) {
        auto toggle = Toggler::createWithSpriteFrameNames(
            "GDX_emptyBox.png"_spr,
            "GDX_checkBox.png"_spr,
            0.6f,
            [this, &state, onToggle](Toggler* sender, bool) {
                // Toggler flips its state before invoking this callback; snap it back to the
                // confirmed state so it only changes once the server request succeeds
                sender->setToggled(state);
                (this->*onToggle)(sender);
            });
        m_manageList->addCell(GDXOptionsCell::create(title, toggle, {kLeftColumnWidth, kManageCellHeight}));
        return toggle;
    };
    m_excludeToggle = addToggle("Excluded", m_isExcluded, &GDXUserPanelPopup::onExclude);
    // only managers can change roles
    if (gdx::isManager()) {
        m_contributorToggle = addToggle("Contributor", m_isContributor, &GDXUserPanelPopup::onPromote);
        m_leaderboardModToggle = addToggle("Leaderboard Mod", m_isLeaderboardMod, &GDXUserPanelPopup::onPromoteMod);
    }

    // right side: account id lookup and the list of every user
    m_accountIdInput = TextInput::create(110.f, "Account ID", "chatFont.fnt");
    m_accountIdInput->setLabel("Target Account ID");
    m_accountIdInput->setCommonFilter(CommonFilter::Int);
    m_accountIdInput->setZOrder(2);
    m_mainLayer->addChildAtPosition(m_accountIdInput, Anchor::TopRight, {-100.f, -60.f});

    // check button on the provided accountId
    auto findBtn = Button::createWithSpriteFrameName("gj_findBtn_001.png");
    findBtn->setActivateCallback([this](CCObject* sender) {
        GDXUserPanelPopup::onFindAccountID(sender);
    });
    findBtn->setScale(0.75f);
    findBtn->setZOrder(2);
    m_mainLayer->addChildAtPosition(findBtn, Anchor::TopRight, {-25.f, -60.f}, false);

    // search the list by username, narrower than the left column so both inputs fit side by side
    m_usernameSearchInput = TextInput::create(kLeftColumnWidth - 10.f, "Username", "chatFont.fnt");
    m_usernameSearchInput->setLabel("Search Username");
    m_usernameSearchInput->setCommonFilter(CommonFilter::Alphanumeric);
    m_usernameSearchInput->setMaxCharCount(20);
    m_usernameSearchInput->setZOrder(2);
    m_usernameSearchInput->setCallback([this](std::string const& text) {
        m_searchQuery = text;
        fetchUsers(1);
    });
    m_mainLayer->addChildAtPosition(m_usernameSearchInput, Anchor::TopRight, {-240.f, -60.f});

    m_userList = cue::ListNode::create({kListWidth, kListHeight}, {191, 114, 62, 255}, cue::ListBorderStyle::CommentsBlue);
    m_userList->setCellHeight(kCellHeight);
    if (auto contentLayer = m_userList->getScrollLayer()->m_contentLayer) {
        auto layout = ColumnLayout::create();
        layout->setGap(0.f);
        layout->setAutoGrowAxis(0.f);
        layout->setAxisReverse(true);
        contentLayer->setLayout(layout);
    }
    m_mainLayer->addChildAtPosition(m_userList, Anchor::BottomLeft, {kRightColumnX, 115.f});

    m_listSpinner = LoadingSpinner::create(40.f);
    m_userList->addChildAtPosition(m_listSpinner, Anchor::Center, CCPointZero);

    // below the list: previous page, the totals, next page
    m_pageInfoLabel = Label::create("Loading users...", "goldFont.fnt");
    m_pageInfoLabel->setLimitLabelWidth(200.f, 0.35f, 0.15f);
    m_mainLayer->addChildAtPosition(m_pageInfoLabel, Anchor::BottomLeft, {kRightColumnX, 15.f});

    auto prevSpr = CCSprite::createWithSpriteFrameName("navArrowBtn_001.png");
    prevSpr->setFlipX(true);
    prevSpr->setScale(0.5f);
    m_prevPageBtn = Button::createWithNode(prevSpr, [this](Button*) {
        if (m_page > 1) fetchUsers(m_page - 1);
    });
    m_mainLayer->addChildAtPosition(m_prevPageBtn, Anchor::BottomLeft, {m_userList->getPositionX() - 150.f, m_userList->getPositionY()});

    auto nextSpr = CCSprite::createWithSpriteFrameName("navArrowBtn_001.png");
    nextSpr->setScale(0.5f);
    m_nextPageBtn = Button::createWithNode(nextSpr, [this](Button*) {
        if (m_page < m_totalPages) fetchUsers(m_page + 1);
    });
    m_mainLayer->addChildAtPosition(m_nextPageBtn, Anchor::BottomLeft, {m_userList->getPositionX() + 150.f, m_userList->getPositionY()});

    updatePageInfo();
    fetchUsers(1);

    return true;
};

void GDXUserPanelPopup::onExclude(CCObject* sender) {
    if (m_selectedAccountId <= 0) {
        Notification::create("Please select a user")->show();
        return;
    }

    if (m_loadingSpinner) {
        m_loadingSpinner->setVisible(true);
    }

    auto upopup = ProcessPopup::create("Updating user...");
    upopup->show();

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + "/setUser";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["targetAccountId"] = m_selectedAccountId;
    body["isExcluded"] = !m_isExcluded;  // Toggle the state
    body["argonToken"] = "";             // Will be set later after fetching the token

    auto self = Ref<GDXUserPanelPopup>(this);
    auto upopupRef = Ref<ProcessPopup>(upopup);
    m_excludeTask.spawn([upopupRef = std::move(upopupRef), self = std::move(self), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Failed to get access.");
            });
            co_return;
        }

        body["argonToken"] = std::move(token);

        auto response = co_await utils::web::WebRequest()
                            .url(url)
                            .header("Content-Type", "application/json")
                            .bodyJSON(body)
                            .post(url);

        if (response.error() || response.cancelled() || !response.ok()) {
            auto errMsg = gdx::getResponseMessage(response, "Failed to update exclusion status");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            auto errMsg = gdx::getResponseMessage(response, "Invalid response");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        auto data = std::move(jsonResult).unwrap();
        if (!data.isObject() || !data["success"].asBool().unwrapOr(false)) {
            auto errMsg = gdx::getResponseMessage(response, "Failed to update user");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
            if (self) {
                self->m_isExcluded = !self->m_isExcluded;
                self->m_excludeToggle->setToggled(self->m_isExcluded);
                if (self->m_loadingSpinner) {
                    self->m_loadingSpinner->setVisible(false);
                }
                self->fetchUsers(self->m_page);
            }
            if (!upopupRef) return;
            if (upopupRef) {
                std::string message = (self && self->m_isExcluded) ? "User excluded" : "User included";
                upopupRef->setSuccess(message);
            }
        });

        co_return; }, []() {});
}

void GDXUserPanelPopup::onFindAccountID(CCObject* sender) {
    auto accountIdStr = m_accountIdInput->getString();

    if (accountIdStr.empty()) {
        Notification::create("Please enter an account ID", NotificationIcon::Warning)->show();
        return;
    }

    selectUser(numFromString<int>(accountIdStr).unwrapOr(0));

    // hides the options but keeps the list background
    if (m_manageList) m_manageList->getScrollLayer()->setVisible(false);

    if (m_loadingSpinner != nullptr) {
        m_loadingSpinner->setVisible(true);
    }

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + "/getUser";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["targetAccountId"] = m_selectedAccountId;
    body["argonToken"] = "";  // Will be set later after fetching the token

    auto self = Ref<GDXUserPanelPopup>(this);
    m_findAccountTask.spawn([self = std::move(self), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await async::waitForMainThread([self = std::move(self)]() {});
            co_return;
        }

        body["argonToken"] = std::move(token);

        auto response = co_await utils::web::WebRequest()
                            .url(url)
                            .header("Content-Type", "application/json")
                            .bodyJSON(body)
                            .post(url);

        if (response.error() || response.cancelled() || !response.ok()) {
            auto errMsg = gdx::getResponseMessage(response, "Request failed");
            co_await async::waitForMainThread([self = std::move(self), errMsg = std::move(errMsg)]() {
                Notification::create(errMsg, NotificationIcon::Error)->show();
            });
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            auto errMsg = gdx::getResponseMessage(response, "Invalid response");
            co_await async::waitForMainThread([self = std::move(self), errMsg = std::move(errMsg)]() {
                Notification::create(errMsg, NotificationIcon::Error)->show();
            });
            co_return;
        }

        auto userData = std::move(jsonResult).unwrap();
        if (!userData.isObject() || !userData["success"].asBool().unwrapOr(false)) {
            auto errMsg = gdx::getResponseMessage(response, "User not found");
            co_await async::waitForMainThread([self = std::move(self), errMsg = std::move(errMsg)]() {
                Notification::create(errMsg, NotificationIcon::Warning)->show();
            });
            co_return;
        }

        bool isExcluded = userData["isExcluded"].asBool().unwrapOr(false);
        bool isContributor = userData["isContributor"].asBool().unwrapOr(false);
        bool isLeaderboardMod = userData["isLeaderboardMod"].asBool().unwrapOr(false);

        co_await async::waitForMainThread([self = std::move(self), isExcluded, isContributor, isLeaderboardMod]() {
            if (self) {
                self->m_isExcluded = isExcluded;
                self->m_isContributor = isContributor;
                self->m_isLeaderboardMod = isLeaderboardMod;
                self->m_excludeToggle->setToggled(isExcluded);
                if (self->m_contributorToggle) self->m_contributorToggle->setToggled(isContributor);
                if (self->m_leaderboardModToggle) self->m_leaderboardModToggle->setToggled(isLeaderboardMod);
                if (self->m_manageList) {
                    self->m_manageList->getScrollLayer()->setVisible(true);
                }
                if (self->m_loadingSpinner) {
                    self->m_loadingSpinner->setVisible(false);
                }
            }
        });

        co_return; }, []() {});
}

void GDXUserPanelPopup::onPromote(CCObject* sender) {
    if (m_selectedAccountId <= 0) {
        Notification::create("Please select a user")->show();
        return;
    }

    if (m_loadingSpinner) {
        m_loadingSpinner->setVisible(true);
    }

    auto upopup = ProcessPopup::create("Updating user...");
    upopup->show();

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + "/setUser";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["targetAccountId"] = m_selectedAccountId;
    body["isContributor"] = !m_isContributor;  // toggle
    body["argonToken"] = "";                   // Will be set later after fetching the token

    auto self = Ref<GDXUserPanelPopup>(this);
    auto upopupRef = Ref<ProcessPopup>(upopup);
    m_promoteTask.spawn([upopupRef = std::move(upopupRef), self = std::move(self), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Failed to get access.");
            });
            co_return;
        }

        body["argonToken"] = std::move(token);

        auto response = co_await utils::web::WebRequest()
                            .url(url)
                            .header("Content-Type", "application/json")
                            .bodyJSON(body)
                            .post(url);

        if (response.error() || response.cancelled() || !response.ok()) {
            auto errMsg = gdx::getResponseMessage(response, "Failed to update contributor status");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Invalid response");
            });
            co_return;
        }

        auto data = std::move(jsonResult).unwrap();
        if (!data.isObject() || !data["success"].asBool().unwrapOr(false)) {
            auto errMsg = gdx::getResponseMessage(response, "Failed to update user");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
            if (self) {
                self->m_isContributor = !self->m_isContributor;
                self->m_contributorToggle->setToggled(self->m_isContributor);
                if (self->m_loadingSpinner) {
                    self->m_loadingSpinner->setVisible(false);
                }
                self->fetchUsers(self->m_page);
            }
            if (!upopupRef) return;
            if (upopupRef) {
                std::string message = (self && self->m_isContributor) ? "User promoted to contributor" : "User demoted from contributor";
                upopupRef->setSuccess(message);
            }
        });

        co_return; }, []() {});
}

void GDXUserPanelPopup::onPromoteMod(CCObject* sender) {
    if (m_selectedAccountId <= 0) {
        Notification::create("Please select a user")->show();
        return;
    }

    if (m_loadingSpinner) {
        m_loadingSpinner->setVisible(true);
    }

    auto upopup = ProcessPopup::create("Updating user...");
    upopup->show();

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + "/setUser";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["targetAccountId"] = m_selectedAccountId;
    body["isLeaderboardMod"] = !m_isLeaderboardMod;  // toggle
    body["argonToken"] = "";                         // Will be set later after fetching the token

    auto self = Ref<GDXUserPanelPopup>(this);
    auto upopupRef = Ref<ProcessPopup>(upopup);
    m_promoteModTask.spawn([upopupRef = std::move(upopupRef), self = std::move(self), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Failed to get access.");
            });
            co_return;
        }

        body["argonToken"] = std::move(token);

        auto response = co_await utils::web::WebRequest()
                            .url(url)
                            .header("Content-Type", "application/json")
                            .bodyJSON(body)
                            .post(url);

        if (response.error() || response.cancelled() || !response.ok()) {
            auto errMsg = gdx::getResponseMessage(response, "Failed to update leaderboard mod status");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Invalid response");
            });
            co_return;
        }

        auto data = std::move(jsonResult).unwrap();
        if (!data.isObject() || !data["success"].asBool().unwrapOr(false)) {
            auto errMsg = gdx::getResponseMessage(response, "Failed to update user");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)]() {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)]() {
            if (self) {
                self->m_isLeaderboardMod = !self->m_isLeaderboardMod;
                self->m_leaderboardModToggle->setToggled(self->m_isLeaderboardMod);
                if (self->m_loadingSpinner) {
                    self->m_loadingSpinner->setVisible(false);
                }
                self->fetchUsers(self->m_page);
            }
            if (!upopupRef) return;
            if (upopupRef) {
                std::string message = (self && self->m_isLeaderboardMod) ? "User promoted to Leaderboard Mod" : "User demoted from Leaderboard Mod";
                upopupRef->setSuccess(message);
            }
        });

        co_return; }, []() {});
}

void GDXUserPanelPopup::selectUser(int accountId) {
    m_selectedAccountId = accountId;
    // only one user can be selected at a time
    for (auto const& [id, toggle] : m_userToggles) {
        toggle->setToggled(id == accountId);
    }
}

CCNode* GDXUserPanelPopup::createUserCell(matjson::Value const& entry, float width) {
    auto username = entry["username"].asString().unwrapOr("Unknown");
    int accountId = entry["accountId"].asInt().unwrapOr(0);
    bool isManager = entry["isManager"].asBool().unwrapOr(false);
    bool isContributor = entry["isContributor"].asBool().unwrapOr(false);
    bool isLeaderboardMod = entry["isLeaderboardMod"].asBool().unwrapOr(false);
    bool isExcluded = entry["isExcluded"].asBool().unwrapOr(false);

    auto cell = CCLayer::create();
    cell->setContentSize({width, kCellHeight});

    // selecting a user fills in the account id and looks them up
    auto selectToggle = Toggler::createWithSpriteFrameNames(
        "GDX_emptyBox.png"_spr,
        "GDX_checkBox.png"_spr,
        0.5f,
        [this, accountId](Toggler*, bool) {
            m_accountIdInput->setString(numToString(accountId));
            onFindAccountID(nullptr);
        });
    selectToggle->setSwallowTouches(false);
    selectToggle->setDragCancelDistance(5.f);
    selectToggle->setToggled(accountId == m_selectedAccountId);
    selectToggle->setPosition({15.f, kCellHeight / 2.f});
    cell->addChild(selectToggle);
    m_userToggles.emplace_back(accountId, selectToggle);

    constexpr float textX = 28.f;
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
    int gauntletPoints = entry["gauntletPoints"].asInt().unwrapOr(0);
    int levelPoints = entry["levelPoints"].asInt().unwrapOr(0);

    auto pointsMenu = CCMenu::create();
    pointsMenu->setAnchorPoint({0.f, 0.5f});
    pointsMenu->setContentSize({width - 90.f, 14.f});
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
    badgeMenu->setPosition({textX + nameLabel->getScaledContentSize().width + 6.f, kCellHeight / 2.f + 5.f});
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
    m_userToggles.clear();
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
