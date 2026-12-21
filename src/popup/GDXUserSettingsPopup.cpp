#include "GDXUserSettingsPopup.hpp"
#include "GDXOptionsCell.hpp"
#include "GDXUserPanelPopup.hpp"
#include "../include/GDXConstant.hpp"
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ProcessPopup.hpp>
#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>

GDXUserSettingsPopup* GDXUserSettingsPopup::create(GDXUserPanelPopup* parent, GDXUserSettings settings) {
    auto ret = new GDXUserSettingsPopup();
    ret->m_parent = WeakRef<Popup>(parent);
    ret->m_settings = std::move(settings);
    if (ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GDXUserSettingsPopup::init() {
    constexpr float listWidth = 230.f;
    constexpr float rowHeight = 32.f;
    // only managers can change roles
    bool canChangeRoles = gdx::isManager();
    float listHeight = rowHeight * (canChangeRoles ? 3.f : 1.f);

    if (!Popup::init(280.f, listHeight + 110.f, "GJ_square02.png")) {
        return false;
    }

    setTitle(m_settings.username);
    addSideArt(m_buttonMenu, SideArt::All, SideArtStyle::PopupGold, false);

    // the user's points, each with its sprite on the left of the count
    auto pointsRow = CCNode::create();
    pointsRow->setID("points-row");
    pointsRow->setAnchorPoint({0.5f, 0.5f});
    pointsRow->setContentSize({listWidth, 16.f});
    pointsRow->setLayout(RowLayout::create()->setGap(5.f)->setAutoScale(false));
    auto addPoints = [pointsRow](char const* spriteFrame, float spriteScale, int points) {
        if (auto sprite = CCSprite::createWithSpriteFrameName(spriteFrame)) {
            sprite->setScale(spriteScale);
            pointsRow->addChild(sprite);
        }
        auto label = Label::create(GameToolbox::pointsToString(points).c_str(), "bigFont.fnt");
        label->setScale(0.4f);
        pointsRow->addChild(label);
    };
    addPoints("GDX_gauntletPoint.png"_spr, 0.27f, m_settings.gauntletPoints);
    addPoints("GDX_levelPoint.png"_spr, 0.2f, m_settings.levelPoints);
    pointsRow->updateLayout();
    m_mainLayer->addChildAtPosition(pointsRow, Anchor::Top, {0.f, -44.f});

    // tall enough for every row, so the list never has to scroll
    m_optionsList = cue::ListNode::create({listWidth, listHeight}, {191, 114, 62, 255}, cue::ListBorderStyle::CommentsBlue);
    m_optionsList->setID("options-list");
    m_optionsList->getScrollLayer()->m_disableMovement = true;
    m_mainLayer->addChildAtPosition(m_optionsList, Anchor::Center, {0.f, -5.f});

    auto addToggle = [&](char const* title, bool state) {
        auto toggle = Toggler::createWithSpriteFrameNames(
            "GDX_emptyBox.png"_spr,
            "GDX_checkBox.png"_spr,
            0.6f,
            [](Toggler*, bool) {});
        toggle->setToggled(state);
        m_optionsList->addCell(GDXOptionsCell::create(title, toggle, {listWidth, rowHeight}));
        return toggle;
    };
    m_excludeToggle = addToggle("Excluded", m_settings.isExcluded);
    if (canChangeRoles) {
        m_contributorToggle = addToggle("Contributor", m_settings.isContributor);
        m_leaderboardModToggle = addToggle("Leaderboard Mod", m_settings.isLeaderboardMod);
    }

    auto applyBtn = Button::createWithNode(
        ButtonSprite::create("Apply", "goldFont.fnt", "GJ_button_01.png"),
        [this](Button* sender) { this->onApply(sender); });
    m_buttonMenu->addChildAtPosition(applyBtn, Anchor::Bottom, {0.f, 23.f}, false);

    return true;
}

matjson::Value GDXUserSettingsPopup::getChanges() {
    auto changes = matjson::Value::object();
    auto add = [&changes](char const* key, Toggler* toggle, bool current) {
        if (toggle && toggle->isToggled() != current) changes[key] = toggle->isToggled();
    };
    add("isExcluded", m_excludeToggle, m_settings.isExcluded);
    add("isContributor", m_contributorToggle, m_settings.isContributor);
    add("isLeaderboardMod", m_leaderboardModToggle, m_settings.isLeaderboardMod);
    return changes;
}

void GDXUserSettingsPopup::onApply(CCObject* sender) {
    auto body = getChanges();
    if (body.size() == 0) {
        Notification::create("There are no changes to apply.", NotificationIcon::Info)->show();
        return;
    }

    body["accountId"] = argon::getGameAccountData().accountId;
    body["targetAccountId"] = m_settings.accountId;
    auto url = std::string(gdx::baseApiUrl()) + "/setUser";

    auto upopup = ProcessPopup::create("Updating user...");
    upopup->show();

    m_applyTask.spawn([self = gdx::mainThreadRef(this), upopupRef = gdx::mainThreadRef(upopup), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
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
            co_await fail(gdx::getResponseMessage(response, "Failed to update user."));
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult || !jsonResult.unwrap()["success"].asBool().unwrapOr(false)) {
            co_await fail("Failed to update user.");
            co_return;
        }

        co_await async::waitForMainThread([self, upopupRef] {
            upopupRef->setSuccess("User updated.");
            if (auto parent = self->getPanel()) parent->refreshUsers();
            self->Popup::onClose(nullptr);
        });
        co_return; }, []() {});
}

void GDXUserSettingsPopup::onClose(CCObject* sender) {
    if (getChanges().size() == 0) {
        Popup::onClose(sender);
        return;
    }

    createQuickPopup(
        "Discard Changes?",
        "Are you sure you want to <cr>close without applying</c>?\n<cy>Your changes will be lost</c>.",
        "No",
        "Yes",
        [this](auto, bool yes) {
            if (yes) Popup::onClose(nullptr);
        });
}

Ref<GDXUserPanelPopup> GDXUserSettingsPopup::getPanel() {
    return Ref<GDXUserPanelPopup>(static_cast<GDXUserPanelPopup*>(m_parent.lock().data()));
}
