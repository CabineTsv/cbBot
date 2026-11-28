#pragma once

#include <Geode/Geode.hpp>
#include <Geode/binding/CCTextInputNode.hpp>
#include <Geode/binding/TextInputDelegate.hpp>
#include <Geode/ui/NineSlice.hpp>
#include <Geode/utils/function.hpp>

#include <optional>
#include <string>

class XDTextInput : public cocos2d::CCNode, public TextInputDelegate {
    geode::NineSlice* m_bgSprite = nullptr;
    CCTextInputNode* m_input = nullptr;
    geode::Function<void(std::string const&)> m_onInput = nullptr;
    cocos2d::CCLabelBMFont* m_label = nullptr;
    bool m_callbackEnabled = true;

protected:
    ~XDTextInput() override;

    bool init(float width, std::string const& placeholder, std::string const& font);

    void textChanged(CCTextInputNode* input) override;

public:
    static XDTextInput* create(float width, std::string const& placeholder, std::string const& font = "bigFont.fnt");

    void setPlaceholder(std::string placeholder);
    void setLabel(std::string const& label);
    void setFilter(std::string allowedChars);
    void setMaxCharCount(size_t length);
    void setPasswordMode(bool enable);
    void setWidth(float width);
    void setDelegate(TextInputDelegate* delegate, std::optional<int> tag = std::nullopt);
    void setCallback(geode::Function<void(std::string const&)> onInput);
    void setCallbackEnabled(bool enabled);
    void setEnabled(bool enabled);
    void hideBG();
    void setString(std::string str, bool triggerCallback = false);
    std::string getString() const;
    bool isCallbackEnabled() const;
    void focus();
    void defocus();

    CCTextInputNode* getInputNode() const;
    geode::NineSlice* getBGSprite() const;
};
