#include "GDXAddTagsPopup.hpp"
#include "GDXManageTagsPopup.hpp"
#include "GDXOptionsCell.hpp"
#include "../include/GDXConstant.hpp"
#include "Geode/ui/Layout.hpp"
#include <Geode/ui/General.hpp>
#include <Geode/ui/Button.hpp>
#include <Geode/ui/ColorPickPopup.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ProcessPopup.hpp>
#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>

using namespace geode::prelude;

GDXAddTagsPopup* GDXAddTagsPopup::create(GDXManageTagsPopup* parent) {
    auto ret = new GDXAddTagsPopup();
    ret->m_parent = parent;
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

GDXAddTagsPopup* GDXAddTagsPopup::create(GDXManageTagsPopup* parent, const matjson::Value& tag, int index) {
    auto ret = new GDXAddTagsPopup();
    ret->m_parent = parent;
    ret->m_editTag = tag;
    ret->m_editIndex = index;
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GDXAddTagsPopup::init() {
    if (!Popup::init(280.f, 205.f)) {
        return false;
    }

    setTitle(m_editIndex >= 0 ? "Edit Tag" : "Add Tag");
    addSideArt(m_mainLayer, SideArt::BottomLeft, SideArtStyle::PopupGold, false);
    addSideArt(m_mainLayer, SideArt::BottomRight, SideArtStyle::PopupGold, false);
    addSideArt(m_mainLayer, SideArt::TopRight, SideArtStyle::PopupGold, false);

    // tall enough for every row, so the list never has to scroll
    constexpr float listWidth = 230.f;
    constexpr float rowHeight = 32.f;
    constexpr float descriptionHeight = 53.f;
    m_optionsList = cue::ListNode::create({listWidth, rowHeight * 2.f + descriptionHeight});
    m_optionsList->setID("options-list");
    m_optionsList->getScrollLayer()->m_disableMovement = true;
    m_mainLayer->addChildAtPosition(m_optionsList, Anchor::Center, {0.f, 2.f});

    m_nameInput = TextInput::create(160.f, "Tag Name", "chatFont.fnt");
    m_nameInput->setCommonFilter(CommonFilter::Any);
    m_nameInput->setScale(0.75f);
    m_optionsList->addCell(GDXOptionsCell::create("Name", m_nameInput, {listWidth, rowHeight}));

    m_descriptionInput = TextInput::createMultiline({160.f, 60.f}, "Tag Description", "chatFont.fnt");
    m_descriptionInput->setCommonFilter(CommonFilter::Any);
    m_descriptionInput->setScale(0.75f);
    m_optionsList->addCell(GDXOptionsCell::create("Description", m_descriptionInput, {listWidth, descriptionHeight}));

    m_r = m_editTag["r"].asInt().unwrapOr(m_r);
    m_g = m_editTag["g"].asInt().unwrapOr(m_g);
    m_b = m_editTag["b"].asInt().unwrapOr(m_b);

    // @geode-ignore(unknown-resource)
    m_colorSpr = CCSprite::createWithSpriteFrameName("geode.loader/tab-bg.png");
    if (m_colorSpr) {
        limitNodeSize(m_colorSpr, {24.f, 24.f}, 1.f, 0.1f);
        m_colorSpr->setColor({static_cast<GLubyte>(std::clamp(m_r, 0, 255)),
            static_cast<GLubyte>(std::clamp(m_g, 0, 255)),
            static_cast<GLubyte>(std::clamp(m_b, 0, 255))});
    }
    auto colorBtn = Button::createWithNode(
        m_colorSpr,
        [this](Button* sender) { this->onSelectColor(sender); });
    colorBtn->setScaleMultiplier(1.05f);
    m_optionsList->addCell(GDXOptionsCell::create("Color", colorBtn, {listWidth, rowHeight}));

    auto submitBtn = Button::createWithNode(
        ButtonSprite::create(m_editIndex >= 0 ? "Update" : "Add", "goldFont.fnt", "GJ_button_01.png"),
        [this](Button* sender) { this->onSubmit(sender); });
    m_buttonMenu->addChildAtPosition(submitBtn, Anchor::Bottom, {0.f, 25.f}, false);

    if (m_editIndex >= 0 && m_editTag.isObject()) {
        m_nameInput->setString(m_editTag["name"].asString().unwrapOr(""));
        m_descriptionInput->setString(m_editTag["description"].asString().unwrapOr(""));
        m_r = m_editTag["r"].asInt().unwrapOr(m_r);
        m_g = m_editTag["g"].asInt().unwrapOr(m_g);
        m_b = m_editTag["b"].asInt().unwrapOr(m_b);
    }

    return true;
}

void GDXAddTagsPopup::onSelectColor(CCObject* sender) {
    auto color = cocos2d::ccColor3B{
        static_cast<GLubyte>(std::clamp(m_r, 0, 255)),
        static_cast<GLubyte>(std::clamp(m_g, 0, 255)),
        static_cast<GLubyte>(std::clamp(m_b, 0, 255))};

    m_colorPopup = ColorPickPopup::create(color);
    if (m_colorPopup) {
        m_colorPopup->setCallback([this](const cocos2d::ccColor4B& selectedColor) {
            m_r = selectedColor.r;
            m_g = selectedColor.g;
            m_b = selectedColor.b;
            if (m_colorSpr) {
                m_colorSpr->setColor({selectedColor.r, selectedColor.g, selectedColor.b});
            }
        });
        m_colorPopup->show();
    }
}

void GDXAddTagsPopup::onSubmit(CCObject* sender) {
    auto name = m_nameInput ? m_nameInput->getString() : std::string();
    auto description = m_descriptionInput ? m_descriptionInput->getString() : std::string();
    if (name.empty()) {
        Notification::create("Tag name cannot be empty.", NotificationIcon::Warning)->show();
        return;
    }

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + (m_editIndex >= 0 ? "/editTag" : "/addTag");
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["argonToken"] = "";
    body["name"] = std::string(name);
    body["description"] = std::string(description);
    body["r"] = m_r;
    body["g"] = m_g;
    body["b"] = m_b;
    if (m_editIndex >= 0 && m_editTag.isObject()) {
        body["index"] = m_editTag["index"].asInt().unwrapOr(m_editIndex);
    }

    auto upopup = ProcessPopup::create(m_editIndex >= 0 ? "Updating tag..." : "Adding tag...");
    upopup->show();

    auto self = Ref<GDXAddTagsPopup>(this);
    auto upopupRef = Ref<ProcessPopup>(upopup);
    m_requestTask.spawn([self = std::move(self), upopupRef = std::move(upopupRef), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)] {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Authentication failed.");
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
            auto errMsg = gdx::getResponseMessage(response, "Request failed.");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)] {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self)] {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure("Failed to parse response.");
            });
            co_return;
        }

        auto result = std::move(jsonResult).unwrap();
        if (!result["success"].asBool().unwrapOr(false)) {
            auto errMsg = gdx::getResponseMessage(response, "Request was not successful.");
            co_await async::waitForMainThread([upopupRef = std::move(upopupRef), self = std::move(self), errMsg = std::move(errMsg)] {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        co_await async::waitForMainThread([self = std::move(self), upopupRef = std::move(upopupRef)] {
            if (self) {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setSuccess(self->m_editIndex >= 0 ? "Tag updated." : "Tag added.");
                if (self->m_parent) {
                    self->m_parent->refreshTags();
                }
                self->m_unsaved = false;
                self->onClose(nullptr);
            }
        });
        co_return; }, []() {});
}

void GDXAddTagsPopup::onClose(CCObject* sender) {
    if (m_unsaved) {
        createQuickPopup(
            "Cancel Adding Tag?",
            fmt::format("Are you sure you want to <cr>cancel adding this tag</c>?\n<cy>All progress will be lost</c>."),
            "No",
            "Yes",
            [this](auto, bool yes) {
                if (!yes) return;

                this->removeFromParent();
            });
    } else {
        Popup::onClose(sender);
    }
}