#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/ui/TextInput.hpp>
#include <Geode/ui/Layout.hpp>
#include <Geode/ui/Scrollbar.hpp>
#include <Geode/ui/Button.hpp>
#include <cue/ListNode.hpp>

using namespace geode::prelude;

namespace geode {
    class ColorPickPopup;
}

class GDXManageTagsPopup;

class GDXAddTagsPopup : public Popup {
public:
    static GDXAddTagsPopup* create(GDXManageTagsPopup* parent);
    static GDXAddTagsPopup* create(GDXManageTagsPopup* parent, const matjson::Value& tag, int index);

private:
    bool init() override;
    void onSubmit(CCObject* sender);
    void onSelectColor(CCObject* sender);
    void onClose(CCObject* sender) override;
    GDXManageTagsPopup* m_parent = nullptr;
    cue::ListNode* m_optionsList = nullptr;
    TextInput* m_nameInput = nullptr;
    TextInput* m_descriptionInput = nullptr;
    Button* m_colorButton = nullptr;
    cocos2d::CCSprite* m_colorSpr = nullptr;
    int m_r = 255;
    int m_g = 255;
    int m_b = 255;
    int m_editIndex = -1;
    matjson::Value m_editTag;
    ColorPickPopup* m_colorPopup = nullptr;
    bool m_unsaved = true;
    async::TaskHolder<> m_requestTask;
};
