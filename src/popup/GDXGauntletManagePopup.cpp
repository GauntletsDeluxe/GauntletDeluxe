#include "GDXGauntletManagePopup.hpp"
#include "GDXAddGauntletPopup.hpp"
#include "GDXManageTagsPopup.hpp"
#include "../include/GDXConstant.hpp"
#include <asp/fs.hpp>
#include "GDXUserPanelPopup.hpp"
#include "Geode/ui/Layout.hpp"
#include <Geode/ui/Button.hpp>
#include <Geode/binding/ButtonSprite.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/binding/MultilineBitmapFont.hpp>
#include <Geode/ui/ProcessPopup.hpp>
#include <Geode/ui/LoadingSpinner.hpp>
#include <Geode/ui/LazySprite.hpp>
#include <Geode/utils/web.hpp>
#include <dankmeme.argon/argon.hpp>
#include <Geode/ui/Scrollbar.hpp>

using namespace geode;
using namespace geode::prelude;
using namespace gdx;

GDXGauntletManagePopup* GDXGauntletManagePopup::create() {
    return create(false);
}

GDXGauntletManagePopup* GDXGauntletManagePopup::create(bool localMode) {
    // the online manager is staff only, the local one is for everyone
    if (!localMode && !gdx::hasAnyRole()) return nullptr;

    auto ret = new GDXGauntletManagePopup();
    ret->m_localMode = localMode;
    if (ret && ret->init()) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GDXGauntletManagePopup::init() {
    if (!Popup::init(400.f, 280.f)) {
        return false;
    }

    setTitle(m_localMode ? "Manage Local Gauntlets" : "Manage Gauntlets Deluxe");
    addSideArt(m_buttonMenu, SideArt::Top, SideArtStyle::PopupGold, false);
    addSideArt(m_buttonMenu, SideArt::BottomLeft, SideArtStyle::PopupGold, false);

    auto listSize = CCSizeMake(356.f, 170.f);
    m_list = cue::ListNode::create(listSize);
    m_list->getScrollLayer()->m_contentLayer->setLayout(
        ColumnLayout::create()
            ->setGap(0.f)
            ->setAxisReverse(true)
            ->setAxisAlignment(AxisAlignment::End)
            ->setAutoGrowAxis(0.f));
    m_mainLayer->addChildAtPosition(m_list, Anchor::Bottom, {0.f, 97.f});
    m_scrollbar = Scrollbar::create(m_list->getScrollLayer());
    m_list->addChildAtPosition(m_scrollbar, Anchor::Right, {10.f, 0.f});

    m_searchInput = TextInput::create(listSize.width, "Search gauntlets", "bigFont.fnt");
    if (m_searchInput) {
        m_searchInput->setAnchorPoint({0.5f, 1.f});
        m_mainLayer->addChildAtPosition(m_searchInput, Anchor::Top, {0.f, -67.f});
    }

    this->scheduleUpdate();

    // the actions, one page of buttons at a time
    m_actionList = CCNode::create();
    m_actionList->setID("action-list");
    m_actionList->setAnchorPoint({0.5f, 0.5f});
    m_actionList->setContentSize({360.f, 30.f});
    m_actionList->setScale(0.9f);
    m_actionList->setLayout(RowLayout::create()
            ->setGap(8.f)
            ->setAxisAlignment(AxisAlignment::Center)
            ->setAutoScale(false)
            ->ignoreInvisibleChildren(true));
    m_mainLayer->addChildAtPosition(m_actionList, Anchor::Top, {0.f, -47.f});

    auto addAction = [this](Button* button) {
        button->setScaleMultiplier(1.1f);
        m_actionList->addChild(button);
        m_actionButtons.push_back(button);
    };

    if (m_localMode) {
        auto addBtn = Button::createWithNode(
            ButtonSprite::create("Add Gauntlet", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_01.png"),
            [this](Button* sender) { this->onAdd(sender); });
        addAction(addBtn);

        auto importBtn = Button::createWithNode(
            ButtonSprite::create("Import Gauntlet", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_05.png"),
            [this](Button* sender) { this->onImport(sender); });
        addAction(importBtn);
    } else {
        // manager only
        if (gdx::isManager()) {
            auto addBtn = Button::createWithNode(
                ButtonSprite::create("Add Gauntlet", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_01.png"),
                [this](Button* sender) { this->onAdd(sender); });
            addAction(addBtn);
        }

        if (gdx::isLeaderboardMod()) {
            auto userBtn = Button::createWithNode(
                ButtonSprite::create("User Panel", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_04.png"),
                [this](Button* sender) { this->onUserPanel(sender); });
            addAction(userBtn);
        }

        // manager and contributor
        if (gdx::isManager() || gdx::isContributor()) {
            auto showTagsBtn = Button::createWithNode(
                ButtonSprite::create("View Tags", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_04.png"),
                [this](Button* sender) { this->onShowTags(sender); });
            addAction(showTagsBtn);

            auto openManageBtn = Button::createWithNode(
                ButtonSprite::create("Image Manager", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_05.png"),
                [this](Button* sender) { this->onManageAssets(sender); });
            addAction(openManageBtn);
        }

        // argon token copyable
        if (gdx::isManager() || gdx::isContributor() || gdx::isLeaderboardMod()) {
            auto argonBtn = Button::createWithNode(
                ButtonSprite::create("Copy Token", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_05.png"),
                [this](Button* sender) {
                    m_manageAssetsTask.spawn([]() -> arc::Future<> {
                        auto token = co_await gdx::argonToken();
                        if (token.empty()) {
                            co_return;
                        }
                        co_await async::waitForMainThread([token]() {
                            utils::clipboard::write(token);
                            Notification::create("Copied Argon Token!", NotificationIcon::Success)->show();
                        }); }, []() {});
                });
            addAction(argonBtn);

            auto unlinkArgonBtn = Button::createWithNode(
                ButtonSprite::create("Unlink Discord", 100.f, 80.f, 1.f, true, "bigFont.fnt", "GJ_button_06.png"),
                [this](Button* sender) {
                    createQuickPopup(
                        "Unlink Discord",
                        "Are you sure you want to <cr>unlink</c> your Discord account from Argon?",
                        "No",
                        "Yes",
                        [this](FLAlertLayer*, bool yes) {
                            if (!yes) return;
                            m_manageAssetsTask.spawn([selfW = gdx::mainThreadWeakRef(this)]() -> arc::Future<> {
                                auto result = co_await argon::discord::unlink();
                                if (!result) {
                                    co_await async::waitForMainThread([] {
                                        Notification::create("Failed to unlink Discord", NotificationIcon::Error)->show();
                                    });
                                    co_return;
                                }
                                co_await async::waitForMainThread([selfW] {
                                    Notification::create("Successfully unlinked Discord!", NotificationIcon::Success)->show();
                                    if (auto self = selfW->lock()) self->onClose(nullptr);
                                });
                                co_return; }, []() {});
                        });
                });
            addAction(unlinkArgonBtn);
        }
    }

    // arrows on both sides, only needed when the buttons don't fit on one page
    if (m_actionButtons.size() > kActionsPerPage) {
        auto addArrow = [this](bool next) {
            auto spr = CCSprite::createWithSpriteFrameName("GJ_arrow_01_001.png");
            spr->setFlipX(next);
            spr->setScale(0.5f);
            auto btn = Button::createWithNode(spr, [this, next](Button*) { this->showActionPage(m_actionPage + (next ? 1 : -1)); });
            m_mainLayer->addChildAtPosition(btn, Anchor::Top, {next ? 180.f : -180.f, -47.f});
            return btn;
        };
        m_prevActionsBtn = addArrow(false);
        m_nextActionsBtn = addArrow(true);
    }
    showActionPage(0);

    refreshListItems();
    fetchGauntlets();
    return true;
}

void GDXGauntletManagePopup::showActionPage(int page) {
    int count = static_cast<int>(m_actionButtons.size());
    int lastPage = std::max(0, (count - 1) / kActionsPerPage);
    m_actionPage = std::clamp(page, 0, lastPage);

    for (int i = 0; i < count; ++i) {
        m_actionButtons[i]->setVisible(i / kActionsPerPage == m_actionPage);
    }
    m_actionList->updateLayout();

    if (m_prevActionsBtn) m_prevActionsBtn->setVisible(m_actionPage > 0);
    if (m_nextActionsBtn) m_nextActionsBtn->setVisible(m_actionPage < lastPage);
}

void GDXGauntletManagePopup::onUserPanel(CCObject* sender) {
    GDXUserPanelPopup::create()->show();
}

void GDXGauntletManagePopup::onManageAssets(CCObject* sender) {
    auto accountData = argon::getGameAccountData();
    m_manageAssetsTask.spawn([accountData]() -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_return;
        }

        auto url = fmt::format(
            "{}/gauntletImageManage?accountId={}&argonToken={}",
            std::string(gdx::baseApiUrl()),
            accountData.accountId,
            token);
        co_await async::waitForMainThread([url = std::move(url)]() {
            utils::web::openLinkInBrowser(url);
        });
        co_return; }, []() {});
}

void GDXGauntletManagePopup::onManageTags(CCObject* sender) {
    auto accountData = argon::getGameAccountData();
    m_manageAssetsTask.spawn([accountData]() -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_return;
        }

        auto url = fmt::format(
            "{}/gauntletTagsManage?accountId={}&argonToken={}",
            std::string(gdx::baseApiUrl()),
            accountData.accountId,
            token);
        co_await async::waitForMainThread([url = std::move(url)]() {
            utils::web::openLinkInBrowser(url);
        });
        co_return; }, []() {});
}

void GDXGauntletManagePopup::onAdd(CCObject* sender) {
    GDXAddGauntletPopup::create(this, m_localMode)->show();
}

void GDXGauntletManagePopup::onImport(CCObject* sender) {
    auto self = Ref(this);
    async::spawn([self = std::move(self)]() mutable -> arc::Future<> {
        utils::file::FilePickOptions options;
        utils::file::FilePickOptions::Filter filter;
        filter.description = "JSON Files";
        filter.files = {"*.json"};
        options.filters.push_back(std::move(filter));

        auto result = co_await utils::file::pick(
            utils::file::PickMode::OpenFile,
            std::move(options));

        if (!result) {
            co_return;
        }

        auto maybePath = std::move(result).unwrap();
        if (!maybePath.has_value()) {
            co_return;
        }

        auto targetPath = maybePath.value();
        auto contentRes = asp::fs::readToString(targetPath);
        if (!contentRes) {
            co_await async::waitForMainThread([self = std::move(self)]() {
                Notification::create("Failed to read JSON file.", NotificationIcon::Error)->show();
            });
            co_return;
        }

        auto jsonRes = matjson::parse(contentRes.unwrap());
        if (!jsonRes) {
            co_await async::waitForMainThread([self = std::move(self)]() {
                Notification::create("Invalid JSON format.", NotificationIcon::Error)->show();
            });
            co_return;
        }

        auto importedData = std::move(jsonRes).unwrap();
        if (!importedData.isObject()) {
            co_await async::waitForMainThread([self = std::move(self)]() {
                Notification::create("Invalid gauntlet JSON file.", NotificationIcon::Error)->show();
            });
            co_return;
        }

        auto gauntlets = loadLocalGauntlets();
        if (!gauntlets.isArray()) {
            gauntlets = matjson::Value::array();
        }

        importedData["index"] = static_cast<int>(gauntlets.size());
        if (!importedData.contains("levelIds") && importedData.contains("levels")) {
            importedData["levelIds"] = importedData["levels"];
        }
        gauntlets.push(std::move(importedData));

        bool success = saveLocalGauntlets(gauntlets);
        co_await async::waitForMainThread([self = std::move(self), success]() {
            if (success) {
                self->refreshList();
                Notification::create("Imported 1 gauntlet!", NotificationIcon::Success)->show();
            } else {
                Notification::create("Failed to save imported gauntlet.", NotificationIcon::Error)->show();
            }
        });

        co_return;
    });
}

void GDXGauntletManagePopup::onShowTags(CCObject* sender) {
    GDXManageTagsPopup::create()->show();
}

void GDXGauntletManagePopup::refreshList() {
    refreshListItems();
    fetchGauntlets();
}

void GDXGauntletManagePopup::clearListContent() {
    if (!m_list) {
        return;
    }

    m_list->clear();
    if (m_list->getScrollLayer() && m_list->getScrollLayer()->m_contentLayer) {
        m_list->getScrollLayer()->m_contentLayer->removeAllChildrenWithCleanup(true);
    }
    if (m_emptyLabel) {
        m_emptyLabel->setVisible(false);
    }
}

void GDXGauntletManagePopup::refreshListItems() {
    if (!m_list) {
        return;
    }

    clearListContent();

    auto cell = CCLayer::create();
    cell->setContentSize(m_list->getListSize());

    auto spinner = LoadingSpinner::create(60.f);
    if (spinner) {
        spinner->setAnchorPoint({0.5f, 0.5f});
        spinner->setPosition({cell->getContentSize().width / 2.f, cell->getContentSize().height / 2.f});
        cell->addChild(spinner);
    }

    m_list->addCell(cell);
    if (m_list->getScrollLayer() && m_list->getScrollLayer()->m_contentLayer) {
        m_list->getScrollLayer()->m_contentLayer->updateLayout();
    }
    m_list->scrollToTop();
}

void GDXGauntletManagePopup::fetchGauntlets() {
    if (m_localMode) {
        auto gauntlets = loadLocalGauntlets();
        m_allGauntlets = gauntlets;
        rebuildGauntletList();
        return;
    }

    auto url = std::string(gdx::baseApiUrl()) + "/getGauntlets";
    auto self = Ref<GDXGauntletManagePopup>(this);
    m_fetchGauntletsTask.spawn([self = std::move(self), url = std::move(url)]() mutable -> arc::Future<> {
        auto response = co_await utils::web::WebRequest()
                            .get(url);
        if (response.error() || response.cancelled() || !response.ok()) {
            co_await async::waitForMainThread([self = std::move(self)]() {});
            co_return;
        }

        auto jsonResult = response.json();
        if (!jsonResult) {
            co_await async::waitForMainThread([self = std::move(self)]() {});
            co_return;
        }

        auto gauntlets = std::move(jsonResult).unwrap();
        co_await async::waitForMainThread([self = std::move(self), gauntlets = std::move(gauntlets)]() mutable {
            if (self) self->createGauntletList(gauntlets);
        });
        co_return; }, []() {});
}

void GDXGauntletManagePopup::createGauntletList(const matjson::Value& gauntlets) {
    m_allGauntlets = gauntlets;
    rebuildGauntletList();
}

void GDXGauntletManagePopup::rebuildGauntletList() {
    if (!m_list) {
        return;
    }

    auto filteredGauntlets = filterGauntletsByName(m_allGauntlets, m_searchFilter);
    m_gauntlets = filteredGauntlets;
    m_list->clear();

    if (!filteredGauntlets.isArray() || filteredGauntlets.size() == 0) {
        if (!m_emptyLabel) {
            m_emptyLabel = Label::create("", "goldFont.fnt");
            if (m_emptyLabel) {
                m_emptyLabel->setAnchorPoint({0.5f, 0.5f});
                m_emptyLabel->setScale(0.8f);
                m_list->addChild(m_emptyLabel);
            }
        }
        if (m_emptyLabel) {
            m_emptyLabel->setText(m_localMode ? "No local gauntlets saved." : "No gauntlets available.");
            m_emptyLabel->setPosition({m_list->getListSize().width / 2.f, m_list->getListSize().height / 2.f});
            m_emptyLabel->setVisible(true);
        }
        return;
    }

    for (auto i = 0u; i < filteredGauntlets.size(); ++i) {
        auto const& gauntlet = filteredGauntlets[i];
        if (!gauntlet.isObject()) {
            continue;
        }
        auto cell = createGauntletCell(gauntlet, static_cast<int>(i));
        if (cell) {
            m_list->addCell(cell);
        }
    }
    if (m_emptyLabel) {
        m_emptyLabel->setVisible(false);
    }
    m_list->getScrollLayer()->m_contentLayer->updateLayout();
    m_list->scrollToTop();
}

void GDXGauntletManagePopup::update(float dt) {
    Popup::update(dt);
    if (!m_searchInput) {
        return;
    }

    auto query = m_searchInput->getString();
    if (query != m_searchFilter) {
        m_searchFilter = query;
        rebuildGauntletList();
    }
}

CCNode* GDXGauntletManagePopup::createGauntletCell(const matjson::Value& gauntlet, int index) {
    auto cell = CCLayer::create();
    cell->setContentSize({356.f, 90.f});

    auto r = static_cast<int>(gauntlet["r"].asInt().unwrapOr(200));
    auto g = static_cast<int>(gauntlet["g"].asInt().unwrapOr(120));
    auto b = static_cast<int>(gauntlet["b"].asInt().unwrapOr(40));
    auto startColor = cocos2d::ccColor4B{
        static_cast<GLubyte>(std::clamp(r, 0, 255)),
        static_cast<GLubyte>(std::clamp(g, 0, 255)),
        static_cast<GLubyte>(std::clamp(b, 0, 255)),
        255};
    auto endColor = cocos2d::ccColor4B{
        static_cast<GLubyte>(std::clamp(r / 2, 0, 255)),
        static_cast<GLubyte>(std::clamp(g / 2, 0, 255)),
        static_cast<GLubyte>(std::clamp(b / 2, 0, 255)),
        255};

    if (auto gradient = CCLayerGradient::create(startColor, endColor, {1.f, 0.f})) {
        gradient->setContentSize(cell->getContentSize());
        gradient->setAnchorPoint({0.f, 0.f});
        gradient->setPosition({0.f, 0.f});
        cell->addChild(gradient);
    }

    auto name = gauntlet["name"].asString().unwrapOr("Unknown");
    auto description = gauntlet["description"].asString().unwrapOr("");
    auto reward = gauntlet["reward"].asInt().unwrapOr(0);
    auto gauntletIndex = gauntlet["index"].asInt().unwrapOr(index);

    auto cellMenu = CCMenu::create();
    if (cellMenu) {
        cellMenu->setPosition({cell->getContentSize().width - 30, cell->getContentSize().height / 2.f});
        cellMenu->setContentSize({50, cell->getContentSize().height});
        cellMenu->setLayout(ColumnLayout::create()
                ->setGap(10.f)
                ->setAxisAlignment(AxisAlignment::Center));
        cell->addChild(cellMenu);
    }

    auto tagValue = m_localMode ? index : gauntletIndex;

    if (m_localMode || gdx::isManager()) {
        auto deleteSpr = CCSprite::createWithSpriteFrameName("GJ_deleteBtn_001.png");
        deleteSpr->setScale(0.7f);

        auto deleteBtn = Button::createWithNode(deleteSpr, [this](Button* sender) { this->onDelete(sender); });
        deleteBtn->setSwallowTouches(false);
        deleteBtn->setDragCancelDistance(5.f);
        deleteBtn->setTag(tagValue);
        cellMenu->addChild(deleteBtn);
    }

    if (m_localMode || gdx::isManager() || gdx::isContributor()) {
        auto editSpr = CCSprite::createWithSpriteFrameName("GJ_editBtn_001.png");
        editSpr->setScale(0.4f);
        auto editBtn = Button::createWithNode(editSpr, [this](Button* sender) { this->onEdit(sender); });
        editBtn->setSwallowTouches(false);
        editBtn->setDragCancelDistance(5.f);
        editBtn->setTag(tagValue);
        cellMenu->addChild(editBtn);
    }

    cellMenu->updateLayout();

    auto const gauntletSpritePosition = ccp(40.f, cell->getContentSize().height / 2.f);
    auto fallbackSprite = CCSprite::createWithSpriteFrameName("GDX_gauntletUnknown.png"_spr);

    auto gauntletImage = LazySprite::create({50.f, 120.f}, false);
    if (gauntletImage) {
        gauntletImage->setAutoResize(true);
        gauntletImage->setPosition(gauntletSpritePosition);
        gauntletImage->setLoadCallback([fallbackSprite](Result<> const& result) {
            if (result && fallbackSprite) {
                fallbackSprite->removeFromParent();
            }
        });

        bool usedCache = false;
        if (m_localMode && gauntlet["spritePath"].isString()) {
            auto spritePath = gauntlet["spritePath"].asString().unwrapOr("");
            if (!spritePath.empty()) {
                gauntletImage->loadFromFile(spritePath, CCImage::kFmtPng, true);
            } else {
                auto imageUrl = std::string(gdx::baseApiUrl()) + "/gauntlet/gauntlet_" + numToString(gauntletIndex) + ".png?v2=true";
                auto cached = createCachedGauntletSprite(cell, imageUrl, gauntletSpritePosition, {50.f, 120.f}, 3);
                if (cached) {
                    usedCache = true;
                } else {
                    gauntletImage->loadFromUrl(imageUrl, CCImage::kFmtPng, true);
                }
            }
        } else {
            auto imageUrl = std::string(gdx::baseApiUrl()) + "/gauntlet/gauntlet_" + numToString(gauntletIndex) + ".png?v2=true";
            auto cached = createCachedGauntletSprite(cell, imageUrl, gauntletSpritePosition, {50.f, 120.f}, 3);
            if (cached) {
                usedCache = true;
            } else {
                gauntletImage->loadFromUrl(imageUrl, CCImage::kFmtPng, true);
            }
        }

        if (!usedCache) {
            cell->addChild(gauntletImage, 1);
            if (fallbackSprite) {
                fallbackSprite->setScale(0.65f);
                fallbackSprite->setPosition(gauntletSpritePosition);
                cell->addChild(fallbackSprite, 2);
            }
        } else if (fallbackSprite) {
            fallbackSprite->removeFromParent();
        }
    }

    auto nameLabel = Label::create(name, "goldFont.fnt");
    nameLabel->setAnchorPoint({0.f, .5f});
    nameLabel->setPosition({80.f, cell->getContentSize().height - 10.f});
    nameLabel->setLimitLabelWidth(200.f, 0.8f, 0.35f);
    cell->addChild(nameLabel);

    if (gauntlet["isFeatured"].asBool().unwrapOr(false)) {
        auto featuredLabel = Label::create("Featured", "goldFont.fnt");
        featuredLabel->setAnchorPoint({0.f, .5f});
        featuredLabel->setScale(0.35f);
        featuredLabel->setColor({255, 215, 0});
        featuredLabel->setPosition({5.f, 5.f});
        cell->addChild(featuredLabel, 2);
    }

    if (!description.empty()) {
        auto descriptionLabel = SimpleTextArea::create(
            description,
            "chatFont.fnt",
            .5f,
            200.f);
        if (descriptionLabel) {
            descriptionLabel->setAnchorPoint({0.f, 1.f});
            descriptionLabel->setPosition({85.f, cell->getContentSize().height - 30.f});
            descriptionLabel->setMaxLines(4);
            cell->addChild(descriptionLabel, 1);
        }
        auto descriptionBg = NineSlice::create("square02_small.png");
        descriptionBg->setContentSize({220, 40});
        descriptionBg->setInsets({5, 5, 5, 5});
        descriptionBg->setOpacity(100);

        cell->addChildAtPosition(descriptionBg, Anchor::Center, {12.f, 0.f}, false);
    }

    if (!m_localMode) {
        auto rewardSpr = CCSprite::createWithSpriteFrameName("GDX_gauntletPoint.png"_spr);
        if (rewardSpr) {
            rewardSpr->setScale(0.25f);
            rewardSpr->setAnchorPoint({1.f, 0.5f});
            rewardSpr->setPosition({95.f, 13.f});
            cell->addChild(rewardSpr);
        }

        auto rewardLabel = Label::create(numToString(reward), "bigFont.fnt");
        rewardLabel->setAnchorPoint({0.f, 0.5f});
        rewardLabel->setPosition({100.f, 13.f});
        rewardLabel->setLimitLabelWidth(180.f, 0.35f, 0.2f);
        cell->addChild(rewardLabel);
    }

    return cell;
}

void GDXGauntletManagePopup::onDelete(CCObject* sender) {
    auto btn = static_cast<Button*>(sender);
    if (!btn) {
        return;
    }

    auto gauntletIndex = btn->getTag();
    createQuickPopup(
        "Delete Gauntlet?",
        fmt::format("Are you sure you want to <cr>delete this gauntlet</c>?"),
        "No",
        "Yes",
        [this, gauntletIndex](auto, bool yes) {
            if (!yes) {
                return;
            }
            this->deleteGauntletAtIndex(gauntletIndex);
        });
}

void GDXGauntletManagePopup::onEdit(CCObject* sender) {
    auto btn = static_cast<Button*>(sender);
    if (!btn) {
        return;
    }

    auto gauntletIndex = btn->getTag();
    if (!m_gauntlets.isArray()) {
        return;
    }

    if (m_localMode) {
        if (gauntletIndex < 0 || static_cast<size_t>(gauntletIndex) >= m_gauntlets.size()) {
            return;
        }
        auto const& gauntlet = m_gauntlets[static_cast<size_t>(gauntletIndex)];
        auto popup = GDXAddGauntletPopup::create(this, gauntlet, gauntletIndex, true);
        if (popup) {
            popup->show();
        }
        return;
    }

    for (auto i = 0u; i < m_gauntlets.size(); ++i) {
        auto const& gauntlet = m_gauntlets[i];
        if (!gauntlet.isObject()) {
            continue;
        }
        auto index = gauntlet["index"].asInt().unwrapOr(static_cast<int>(i));
        if (index == gauntletIndex) {
            auto popup = GDXAddGauntletPopup::create(this, gauntlet, index);
            if (popup) {
                popup->show();
            }
            return;
        }
    }
}

void GDXGauntletManagePopup::deleteGauntletAtIndex(int index) {
    if (m_localMode) {
        auto gauntlets = loadLocalGauntlets();
        if (!gauntlets.isArray() || index < 0 || static_cast<size_t>(index) >= gauntlets.size()) {
            return;
        }
        matjson::Value updated = matjson::Value::array();
        for (auto i = 0u; i < gauntlets.size(); ++i) {
            if (static_cast<int>(i) == index) {
                continue;
            }
            updated.push(gauntlets[i]);
        }
        if (saveLocalGauntlets(updated)) {
            refreshList();
        }
        return;
    }

    auto accountData = argon::getGameAccountData();
    auto url = std::string(gdx::baseApiUrl()) + "/deleteGauntlet";
    matjson::Value body = matjson::Value::object();
    body["accountId"] = accountData.accountId;
    body["argonToken"] = "";
    body["gauntletIndex"] = index;

    auto upopup = ProcessPopup::create("Deleting Gauntlet...");
    upopup->show();
    auto self = Ref<GDXGauntletManagePopup>(this);
    auto upopupRef = Ref<ProcessPopup>(upopup);
    m_deleteGauntletTask.spawn([self = std::move(self), upopupRef = std::move(upopupRef), url = std::move(url), body = std::move(body)]() mutable -> arc::Future<> {
        auto token = co_await gdx::argonToken();
        if (token.empty()) {
            co_await async::waitForMainThread([self = std::move(self), upopupRef = std::move(upopupRef)] {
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
            auto errMsg = gdx::getResponseMessage(response, "Failed to delete gauntlet.");
            co_await async::waitForMainThread([self = std::move(self), upopupRef = std::move(upopupRef), errMsg = std::move(errMsg)] {
                if (!upopupRef) return;
                if (upopupRef) upopupRef->setFailure(errMsg);
            });
            co_return;
        }

        co_await async::waitForMainThread([self = std::move(self), upopupRef = std::move(upopupRef)] {
            if (self) self->refreshList();
            if (!upopupRef) return;
            if (upopupRef) upopupRef->setSuccess("Gauntlet deleted successfully.");
        });
        co_return; }, []() {});
}
