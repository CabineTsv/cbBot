#include "../bot.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>

#include <algorithm>
#include <cmath>

class $modify(FrameCounterGJBaseGameLayer, GJBaseGameLayer) {
    void processQueuedButtons(float dt, bool clearInputQueue) {
        auto& bot = Bot::get();
        auto* pl = PlayLayer::get();

        bool isPlaying =
            pl &&
            !pl->m_hasCompletedLevel &&
            !pl->m_isPaused &&
            pl->m_player1 &&
            !pl->m_player1->m_isDead &&
            (!pl->m_gameState.m_isDualMode || (pl->m_player2 && !pl->m_player2->m_isDead));

        Bot::ensurePlaybackTPS();

        GJBaseGameLayer::processQueuedButtons(dt, clearInputQueue);

        if (!isPlaying || bot.updater.isFrozenUpdate())
            return;

        double steps = pl->m_gameState.m_levelTime * static_cast<double>(Bot::getTPS());
        int frame = static_cast<int>(std::floor(steps * (1.0 + 1e-7) + 1e-6));
        bot.updater.frameCount = std::max(frame + 1, 0);
    }
};
