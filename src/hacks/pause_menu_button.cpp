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
            auto* fallbackMenu = CCMenu::create();
            fallbackMenu->setID("button"_spr);
            addChild(fallbackMenu);
            btn->setPosition({214, 88});
            fallbackMenu->addChild(btn);
            return;
        }

        menu->addChild(btn);
        menu->updateLayout();
    }
};
