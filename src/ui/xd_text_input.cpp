#include "xd_text_input.hpp"

#include <Geode/modify/CCTextInputNode.hpp>

using namespace geode::prelude;

class $modify(XDTextInputNodeFix, CCTextInputNode) {
    bool ccTouchBegan(CCTouch* touch, CCEvent* event) {
        if (!this->getUserObject("xd-fix-text-input"))
            return CCTextInputNode::ccTouchBegan(touch, event);

        if (!nodeIsVisible(this)) {
            this->onClickTrackNode(false);
            return false;
        }

        auto touchPos = touch->getLocation();
        auto const size = this->getContentSize();
        auto const pos = this->convertToNodeSpace(touchPos) + m_textField->getAnchorPoint() * size;

        float parentScale = 1.f;
        CCNode* currentParent = this;

        while ((currentParent = currentParent->getParent()))
            parentScale *= currentParent->getScale();

        CCPoint nodeSpace = this->convertToNodeSpace(touchPos);
        nodeSpace = nodeSpace / parentScale;
        touchPos = this->convertToWorldSpace(nodeSpace);

        if (pos.x < 0 || pos.x > size.width || pos.y < 0 || pos.y > size.height) {
            this->onClickTrackNode(false);
            return false;
        }
        if (m_delegate && !m_delegate->allowTextInput(this)) {
            this->onClickTrackNode(false);
            return false;
        }

        this->onClickTrackNode(true);
        this->updateCursorPosition(touchPos, {{0, 0}, size});

        return true;
    }
};

bool XDTextInput::init(float width, std::string const& placeholder, std::string const& font) {
    if (!CCNode::init())
        return false;

    constexpr float HEIGHT = 30.f;

    this->setContentSize({width, HEIGHT});
    this->setAnchorPoint({.5f, .5f});

    m_bgSprite = NineSlice::create("square02b_001.png", {0, 0, 80, 80});
    m_bgSprite->setScale(.5f);
    m_bgSprite->setColor({0, 0, 0});
    m_bgSprite->setOpacity(90);
    m_bgSprite->setContentSize({width * 2, HEIGHT * 2});
    this->addChildAtPosition(m_bgSprite, Anchor::Center);

    m_input = CCTextInputNode::create(width - 10.f, HEIGHT, placeholder.c_str(), 24, font.c_str());
    m_input->setLabelPlaceholderColor({150, 150, 150});
    m_input->setLabelPlaceholderScale(.5f);
    m_input->setMaxLabelScale(.6f);
    m_input->setUserObject("xd-fix-text-input", CCBool::create(true));
    this->addChildAtPosition(m_input, Anchor::Center);

    return true;
}

XDTextInput* XDTextInput::create(float width, std::string const& placeholder, std::string const& font) {
    auto ret = new XDTextInput();
    if (ret->init(width, placeholder, font)) {
        ret->autorelease();
        return ret;
    }
    delete ret;
    return nullptr;
}

void XDTextInput::textChanged(CCTextInputNode* input) {
    if (m_onInput && m_callbackEnabled)
        m_onInput(input->getString());
}

void XDTextInput::setPlaceholder(std::string placeholder) {
    m_input->m_caption = std::move(placeholder);
    m_input->refreshLabel();
    m_input->updateLabel(m_input->getString());
}

void XDTextInput::setLabel(std::string const& label) {
    if (!label.empty()) {
        if (m_label) {
            m_label->setString(label.c_str());
        } else {
            m_label = CCLabelBMFont::create(label.c_str(), "goldFont.fnt");
            this->addChildAtPosition(m_label, Anchor::TopLeft, ccp(3, 2), ccp(0, 0));
        }
        m_label->limitLabelWidth(m_bgSprite->getScaledContentWidth() - 6, .4f, .1f);
    } else if (m_label) {
        m_label->removeFromParent();
        m_label = nullptr;
    }
}

void XDTextInput::setFilter(std::string allowedChars) {
    m_input->m_allowedChars = std::move(allowedChars);
}

void XDTextInput::setMaxCharCount(size_t length) {
    m_input->m_maxLabelLength = length == 0 ? 9999999 : length;
}

void XDTextInput::setPasswordMode(bool enable) {
    m_input->m_usePasswordChar = enable;
    m_input->refreshLabel();
}

void XDTextInput::setWidth(float width) {
    this->setContentWidth(width);
    m_input->m_maxLabelWidth = width - 10.f;
    m_input->setContentWidth(width);
    m_bgSprite->setContentWidth(width * 2);
    m_input->setPositionX(width / 2.f);
    m_bgSprite->setPositionX(width / 2.f);
}

void XDTextInput::setDelegate(TextInputDelegate* delegate, std::optional<int> tag) {
    m_input->m_delegate = delegate;
    m_onInput = nullptr;
    if (tag.has_value())
        m_input->setTag(tag.value());
}

void XDTextInput::setCallback(geode::Function<void(std::string const&)> onInput) {
    this->setDelegate(this);
    m_onInput = std::move(onInput);
}

void XDTextInput::setCallbackEnabled(bool enabled) {
    m_callbackEnabled = enabled;
}

void XDTextInput::setEnabled(bool enabled) {
    m_input->setTouchEnabled(enabled);
    m_input->m_textLabel->setOpacity(enabled ? 255 : 150);
}

void XDTextInput::hideBG() {
    m_bgSprite->setVisible(false);
}

void XDTextInput::setString(std::string str, bool triggerCallback) {
    auto oldDelegate = m_input->m_delegate;
    m_input->m_delegate = nullptr;
    m_input->setString(std::move(str));
    m_input->m_delegate = oldDelegate;
    if (triggerCallback && m_input->m_delegate)
        m_input->m_delegate->textChanged(m_input);
}

std::string XDTextInput::getString() const {
    return m_input->getString();
}

bool XDTextInput::isCallbackEnabled() const {
    return m_callbackEnabled;
}

void XDTextInput::focus() {
    m_input->onClickTrackNode(true);
}

void XDTextInput::defocus() {
    m_input->detachWithIME();
}

CCTextInputNode* XDTextInput::getInputNode() const {
    return m_input;
}

NineSlice* XDTextInput::getBGSprite() const {
    return m_bgSprite;
}

XDTextInput::~XDTextInput() {
    if (m_input) {
        m_input->onClickTrackNode(false);
        m_input->m_delegate = nullptr;
    }
}
