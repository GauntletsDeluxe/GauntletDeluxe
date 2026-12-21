#pragma once

#include <Geode/Geode.hpp>
#include <Geode/ui/Label.hpp>
#include <Geode/ui/ScrollLayer.hpp>
#include <Geode/ui/TextInput.hpp>

using namespace geode::prelude;

// a row in an options list, title on the left and its control on the right
class GDXOptionsCell : public CCNode {
public:
    static constexpr float PADDING = 8.f;

    static GDXOptionsCell* create(std::string title, CCNode* control, CCSize const& size);

    CCNode* getControl() const { return m_control; }

private:
    bool init(std::string title, CCNode* control, CCSize const& size);
    void update(float dt) override;

    CCNode* m_control = nullptr;
    TextInput* m_input = nullptr;
};
