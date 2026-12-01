#include "../core/bot.hpp"

#include <Geode/modify/RandTriggerGameObject.hpp>

namespace {

constexpr int kSeedFrameTolerance = 2;

}

class $modify(RecordSeedRandTrigger, RandTriggerGameObject) {
    void triggerObject(GJBaseGameLayer* layer, int uniqueID, std::vector<int> const* remapKeys) {
        auto& bot = Bot::get();

        if (!bot.recordSeed || bot.state == state::none || bot.creatingTrajectory ||
            !PlayLayer::get())
            return RandTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);

        int frame = Bot::getCurrentFrame();

        if (bot.state == state::recording) {
            uint64_t seed = GameToolbox::getfast_srand();

            RandTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);

            bot.replay.seedEvents.push_back({frame, seed});
            return;
        }

        auto& events = bot.replay.seedEvents;

        while (bot.currentSeedEvent < events.size() &&
               events[bot.currentSeedEvent].frame < frame - kSeedFrameTolerance)
            bot.currentSeedEvent++;

        if (bot.currentSeedEvent < events.size() &&
            events[bot.currentSeedEvent].frame <= frame + kSeedFrameTolerance) {
            GameToolbox::fast_srand(events[bot.currentSeedEvent].seed);
            bot.currentSeedEvent++;
        }

        RandTriggerGameObject::triggerObject(layer, uniqueID, remapKeys);
    }
};
