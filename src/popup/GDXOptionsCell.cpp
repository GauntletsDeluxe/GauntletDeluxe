#include "GDXOptionsCell.hpp"

GDXOptionsCell* GDXOptionsCell::create(std::string title, CCNode* control, CCSize const& size) {
    auto ret = new GDXOptionsCell();
    if (ret->init(std::move(title), control, size)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

bool GDXOptionsCell::init(std::string title, CCNode* control, CCSize const& size) {
    if (!CCNode::init() || !control) {
        return false;
    }

    this->setContentSize(size);
    m_control = control;
    m_input = typeinfo_cast<TextInput*>(control);

    // keep the control's own anchor so buttons still scale from their center
    auto controlSize = control->getScaledContentSize();
    auto anchor = control->getAnchorPoint();
    control->setPosition({
        size.width - PADDING - controlSize.width * (1.f - anchor.x),
        size.height / 2.f + controlSize.height * (anchor.y - 0.5f)
    });
    this->addChild(control);

    auto label = Label::create(std::move(title), "goldFont.fnt");
    label->setAnchorPoint({0.f, 0.5f});
    label->setPosition({PADDING, size.height / 2.f});
    label->setLimitLabelWidth(size.width - controlSize.width - PADDING * 3.f, 0.45f, 0.1f);
    this->addChild(label);

    if (m_input) {
        this->scheduleUpdate();
    }
    return true;
}

void GDXOptionsCell::update(float dt) {
    // text inputs ignore the list clipping and swallow touches,
    // so turn them off unless they are fully inside the visible area
    auto scroll = this->getParentByType<ScrollLayer>();
    if (!scroll) {
        return;
    }

    auto size = m_input->getContentSize();
    auto bottom = scroll->convertToNodeSpace(m_input->convertToWorldSpace({0.f, 0.f})).y;
    auto top = scroll->convertToNodeSpace(m_input->convertToWorldSpace({0.f, size.height})).y;
    bool inView = bottom >= -1.f && top <= scroll->getContentHeight() + 1.f;

    if (m_input->isEnabled() != inView) {
        m_input->setEnabled(inView);
    }
}
