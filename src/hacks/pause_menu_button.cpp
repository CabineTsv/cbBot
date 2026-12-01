// fixed crash on pause button click
#include "../ui/layers/record_layer.hpp"

#include <Geode/modify/PauseLayer.hpp>

class $modify(xdBotPauseLayerButton, PauseLayer) {
    void customSetup() {
        PauseLayer::customSetup();

#ifdef GEODE_IS_DESKTOP
        if (!Mod::get()->getSavedValue<bool>("menu_show_button"))
            return;
#endif

        auto* sprite = CCSprite::createWithSpriteFrameName("GJ_playBtn2_001.png");
        sprite->setScale(0.35f);

        auto* btn = CCMenuItemExt::createSpriteExtra(sprite, [this](CCMenuItemSpriteExtra* sender) {
            RecordLayer::openMenu(Mod::get()->getSettingValue<bool>("open_menu_instant"));
        });

        CCNode* menu = nullptr;
        if (Loader::get()->isModLoaded("geode.node-ids"))
            menu = this->getChildByID("right-button-menu");

        if (!menu) {
            auto winSize = CCDirector::sharedDirector()->getWinSize();

            auto* fallbackMenu = CCMenu::create();
            fallbackMenu->setID("button"_spr);
            fallbackMenu->setPosition({0.f, 0.f});
            fallbackMenu->setContentSize(winSize);
            addChild(fallbackMenu);

            float x = std::max(winSize.width - 70.5f, winSize.width * 0.5f);
            float y = std::max(winSize.height - 72.f, winSize.height * 0.5f);
            btn->setPosition({x, y});
            fallbackMenu->addChild(btn);
            return;
        }

        menu->addChild(btn);
        menu->updateLayout();
    }
};
