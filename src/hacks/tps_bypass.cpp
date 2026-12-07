// credits to Eclipse Menu

#include "../core/bot.hpp"
#include "../utils/assembler.hpp"

#include <Geode/modify/GJBaseGameLayer.hpp>
#include <Geode/modify/PlayLayer.hpp>

#include <sinaps.hpp>

#include <ranges>
#include <vector>

#ifdef GEODE_IS_WINDOWS
#include <Psapi.h>
#endif

#ifdef GEODE_IS_MACOS
#define REQUIRE_MODIFIED_DELTA_PATCH
#elif defined(GEODE_IS_ANDROID)
#include <dlfcn.h>
#endif

using TicksType = GEODE_WINDOWS(uint32_t) GEODE_ANDROID64(uint32_t) GEODE_ANDROID32(float)
    GEODE_IOS(float) GEODE_ARM_MAC(float) GEODE_INTEL_MAC(float);

static TicksType g_expectedTicks = 0;
#ifdef GEODE_IS_IOS
// iOS launcher has a secret space to store data, and it's located at 0xa4c000
// 8 bytes are reserved for geode itself, so we can just skip 8 bytes
constexpr uintptr_t g_jitlessSpace = 0xa4c008;
static TicksType* g_expectedTicksPtr = &g_expectedTicks;

TicksType& expectedTicks() {
    return *g_expectedTicksPtr;
}
#else
TicksType& expectedTicks() {
    return g_expectedTicks;
}
#endif

void resetTPSBypassState() {
    g_expectedTicks = 0;
}

static std::vector<geode::Hook*> g_tpsHooks;

static void syncTpsHooks() {
    auto& bot = Bot::get();
    bool enabled = bot.tpsEnabled && bot.tpsSupported;
    for (auto* hook : g_tpsHooks)
        (void)hook->toggle(enabled);
}

static void setupTpsHooks(auto& hooks) {
    constexpr int32_t safeHookPriority = 0x500000;
    bool enabled = geode::Mod::get()->getSavedValue<bool>("macro_tps_enabled");
    for (auto& hook : hooks | std::views::values) {
        hook->setPriority(safeHookPriority);
        hook->setAutoEnable(enabled);
        g_tpsHooks.push_back(hook.get());
    }
}

static void markTpsUnsupported() {
    auto& bot = Bot::get();
    bot.tpsSupported = false;
    bot.setTpsEnabled(false);
    syncTpsHooks();
}

size_t getBaseSize() {
#ifdef GEODE_IS_WINDOWS
    MODULEINFO info;
    if (GetModuleInformation(GetCurrentProcess(), GetModuleHandle(nullptr), &info, sizeof(info))) {
        return info.SizeOfImage;
    }
    return 0x8000000;
#elif defined(__APPLE__)
    return GEODE_INTEL_MAC(0xBE0000) GEODE_ARM_MAC(0xAD0000) GEODE_IOS(0xA30000);
#else
    return 0;
#endif
}

double getActualProgress(PlayLayer* pl) {
    if (!pl->m_level)
        return 0.0;
    if (pl->m_level->m_timestamp <= 0)
        return 0.0;

    double totalTime = pl->m_level->m_timestamp / 240.0;
    if (totalTime == 0.0)
        return 0.0;

    return (pl->m_gameState.m_levelTime / totalTime) * 100.0;
}

#ifdef REQUIRE_MODIFIED_DELTA_PATCH
// function to quickly get the bytes for the patch
[[nodiscard]] static std::vector<uint8_t> TPStoBytes() {
    return geode::toBytes<double>(1.0 / static_cast<double>(Bot::get().getTPS()));
}

geode::Result<> setupModifiedDeltaPatches() {
    auto base = reinterpret_cast<uint8_t*>(geode::base::get());
    auto moduleSize = getBaseSize();

    using namespace sinaps::mask;

    geode::Patch* patch = nullptr;

#ifdef GEODE_IS_INTEL_MAC
    auto addr = sinaps::find<qword<0x3F71111111111111>>(base, moduleSize);
    if (addr == sinaps::not_found)
        return geode::Err("failed to find getModifiedDelta patch address");

    auto patchRes = geode::Mod::get()->patch(addr + base, TPStoBytes());
    if (!patchRes)
        return geode::Err(fmt::format("failed to patch address: {}", patchRes.unwrapErr()));
    patch = patchRes.unwrap();
    (void)patch->disable();

    Bot::get().onTpsChanged.push_back([patch](double) {
        patch->updateBytes(TPStoBytes());
    });

#elif defined(GEODE_IS_ARM_MAC)
    auto addr = sinaps::find<"E9 E3 00 B2 29 EE E7 F2">(base, moduleSize);
    if (addr == sinaps::not_found)
        return geode::Err("failed to find getModifiedDelta patch address");

    using namespace arm64;
    auto bytes = Builder(addr)
                     .ldr(Register::x9, Register::x19, offsetof(GJBaseGameLayer, m_loadingLayer))
                     .nop()
                     .build();

    auto patchRes = geode::Mod::get()->patch(addr + base, std::move(bytes));
    if (!patchRes)
        return geode::Err(fmt::format("failed to patch address: {}", patchRes.unwrapErr()));
    patch = patchRes.unwrap();
    (void)patch->disable();
#endif

    if (patch) {
        Bot::get().onTpsEnabledChanged.push_back([patch](bool enabled) {
            (void)patch->toggle(enabled);
        });
        (void)patch->toggle(Bot::get().tpsEnabled);
    }

    return geode::Ok();
}
#endif

void applyPatches() {
    Bot::get().onTpsEnabledChanged.push_back([](bool) {
        syncTpsHooks();
    });

#ifdef GEODE_IS_IOS
    if (geode::Loader::get()->isPatchless()) {
        using namespace arm64;
        g_expectedTicksPtr = std::bit_cast<TicksType*>(geode::base::get() + g_jitlessSpace);
#if GEODE_COMP_GD_VERSION == 22091
#define PATCH_ADDR 0x29a854
        GEODE_MOD_STATIC_PATCH(PATCH_ADDR,
                               Builder()
                                   .adrp(Register::x9, g_jitlessSpace - ((PATCH_ADDR >> 12) << 12))
                                   .ldr(FloatRegister::s0, Register::x9, 0x8)
                                   .pad_nops(40)
                                   .build_array<40>());
#else
        geode::log::error("TPS Bypass: JIT-less patch is not available for this GD version");
        markTpsUnsupported();
        return;
#endif
    } else {
// we can do normal patches with JIT
#endif

        auto base = reinterpret_cast<uint8_t*>(geode::base::get());
        auto baseSize = getBaseSize();

        // this patch allows us to manually set the expected amount of ticks per update call
        intptr_t addr = sinaps::not_found;
        std::vector<uint8_t> bytes;
#ifdef GEODE_IS_WINDOWS
        {
            using namespace x86_64;
            // 2.2074: 0x232294
            // 2.2081: 0x237a55
            addr = sinaps::find<
                "FF 90 ? ? ? ? ^ F3 0F 10 ? ? ? ? ? F3 44 0F 10 ? ? ? ? 00 F3 41 0F 5D">(base,
                                                                                         baseSize);
            if (addr != sinaps::not_found) {
                bytes =
                    Builder(addr)
                        .movabs(x86_64::Register64::rax, std::bit_cast<uint64_t>(&g_expectedTicks))
                        .mov(Register32::edi, Register64::rax)
                        .jmp(addr + 0x42, true)
                        .nop(4)
                        .build();
            }
        }
#elif defined(GEODE_IS_ANDROID64)
    {
        using namespace arm64;
        // 2.2074: 0x87dA40 (google) / 0x87be28 (amazon)
        // 2.2081: 0x89d9f4
        auto func = dlsym(RTLD_DEFAULT, "_ZN15GJBaseGameLayer6updateEf");
        if (func)
            addr = sinaps::find<"? 19 60 1E ? 10 62 1E ? ? ? 1E">(
                static_cast<const uint8_t*>(func), 0x500);
        else
            geode::log::error("TPS Bypass: GJBaseGameLayer::update symbol was not found");
        if (addr != sinaps::not_found) {
            addr += reinterpret_cast<intptr_t>(func) -
                    reinterpret_cast<intptr_t>(base); // we need offset from the base
            bytes = Builder(addr)
                        .mov(Register::x9, std::bit_cast<uint64_t>(&g_expectedTicks))
                        .ldr(Register::w0, Register::x9)
                        .b(addr + 0x28, true)
                        .build();
        }
    }
#elif defined(GEODE_IS_ANDROID32)
    {
        using namespace armv7;
        // 2.2074: 0x4841bc (google) / 0x483f0c (amazon)
        // 2.2081: 0x49725c
        auto func = dlsym(RTLD_DEFAULT, "_ZN15GJBaseGameLayer6updateEf");
        if (func)
            addr = sinaps::find<"EE ? ? ? EE ? ? ^ F7 EE ? 7B 17 EE 90 0A">(
                static_cast<const uint8_t*>(func), 0x500);
        else
            geode::log::error("TPS Bypass: GJBaseGameLayer::update symbol was not found");
        if (addr != sinaps::not_found) {
            addr += reinterpret_cast<intptr_t>(func) -
                    reinterpret_cast<intptr_t>(base); // we need offset from the base
            bytes = Builder(addr)
                        .mov(Register::r1, std::bit_cast<uint32_t>(&g_expectedTicks))
                        .ldr_t(Register::r0, Register::r1)
                        .nop_t()
                        .build();
        }
    }
#elif defined(GEODE_IS_IOS) || defined(GEODE_IS_ARM_MAC) // lucky me, they're virtually the same
    {
        using namespace arm64;
        // 2.2074: 0x200c30 (iOS) / 0x119454 (macOS)
        // 2.2081: 0x1fe724 (iOS) / 0x122d44 (macOS)
        addr = sinaps::find<"01 10 2E 1E 00 20 21 1E 20 AC 20 1E">(base, baseSize);
        if (addr != sinaps::not_found) {
            bytes = Builder(addr)
                        .mov(Register::x9, std::bit_cast<uint64_t>(&g_expectedTicks))
                        .ldr(FloatRegister::s0, Register::x9)
                        .pad_nops(40) // we need to replace 40 bytes, but mov can take 3-4
                                      // instructions depending on address
                        .build();
        }
    }
#elif defined(GEODE_IS_INTEL_MAC)
    {
        using namespace x86_64;
        // 2.2074: 0x14233e
        // 2.2081: 0x1516c4
        addr = sinaps::find<"0F 28 ? F3 0F 5D 83 ? ? ? ? F3 0F ? ? F2 0F 10">(base, baseSize);
        if (addr != sinaps::not_found) {
            bytes = Builder(addr)
                        .movabs(Register64::rax, std::bit_cast<uint64_t>(&g_expectedTicks))
                        .movss(XmmRegister::xmm0, Register64::rax)
                        .jmp(addr + 0x49, true)
                        .build();
        }
    }
#endif

        if (addr == sinaps::not_found || bytes.empty()) {
            geode::log::error(
                "TPS Bypass: Failed to find patch address or bytes (GD {}, Geode {}, possibly already "
                "patched by another mod)",
                GEODE_COMP_GD_VERSION,
                geode::Loader::get()->getVersion().toVString());
            markTpsUnsupported();
            return;
        }

        geode::Patch* patch = nullptr;
        if (auto res = geode::Mod::get()->patch(reinterpret_cast<void*>(addr + base), bytes)) {
            patch = res.unwrap();
            geode::log::info("TPS Bypass: Patch enabled at offset 0x{:X}", addr);
        } else {
            geode::log::error("TPS Bypass: Failed to patch GJBaseGameLayer::update: {}",
                              res.unwrapErr());
            markTpsUnsupported();
            return;
        }

        // patch toggler
        if (patch) {
            // toggle the patch if enabled
            Bot::get().onTpsEnabledChanged.push_back([patch](bool enabled) {
                (void)patch->toggle(enabled);
            });

            // set the initial state of the patch
            (void)patch->toggle(Bot::get().tpsEnabled);
        }

        syncTpsHooks();

// on macOS, we also have to patch instructions in GJBaseGameLayer::getModifiedDelta because it's
// inlined
#ifdef REQUIRE_MODIFIED_DELTA_PATCH
        auto res = setupModifiedDeltaPatches();
        if (!res) {
            geode::log::error("TPSBypass: {}", res.unwrapErr());
            markTpsUnsupported();
            return;
        }
#endif

#ifdef GEODE_IS_IOS
    } // closes the `if (geode::Loader::get()->isPatchless()) { ... } else {` block
#endif
}

$execute {
    applyPatches();
}

class $modify(TPSBypassGJBGLHook, GJBaseGameLayer) {

    static void onModify(auto& self) {
        setupTpsHooks(self.m_hooks);
    }

    struct Fields {
        double m_extraDelta = 0.0;
    };

    double getCustomDelta(float dt, double tps, bool applyExtraDelta = true) {
        auto spt = 1.0 / tps;

        if (applyExtraDelta && m_resumeTimer > 0) {
            --m_resumeTimer;
            dt = 0.f;
        }

        auto totalDelta = dt + m_extraDelta;
        auto timestep = std::min(m_gameState.m_timeWarp, 1.f) * spt;
        auto steps = std::round(totalDelta / timestep);
        auto newDelta = steps * timestep;
        if (applyExtraDelta)
            m_extraDelta = totalDelta - newDelta;
        return newDelta;
    }

#ifndef REQUIRE_MODIFIED_DELTA_PATCH
    double getModifiedDelta(float dt) {
        return getCustomDelta(dt, static_cast<double>(Bot::get().getTPS()));
    }
#endif

    void update(float dt) override {
        auto fields = m_fields.self();
        fields->m_extraDelta += dt;

        // calculate number of steps based on the new TPS
        auto timeWarp = std::min(m_gameState.m_timeWarp, 1.f);

        auto newTPS = static_cast<double>(Bot::get().getTPS()) / timeWarp;

        auto spt = 1.0 / newTPS;
        auto steps = std::round(fields->m_extraDelta / spt);
        auto totalDelta = steps * spt;
        fields->m_extraDelta -= totalDelta;
        expectedTicks() = static_cast<TicksType>(steps);

#ifdef GEODE_IS_ARM_MAC
        // we're a bit silly here:
        auto originalLoadingLayer = m_loadingLayer;
        this->m_loadingLayer =
            std::bit_cast<GJGameLoadingLayer*>(1.0 / static_cast<double>(Bot::get().getTPS()));
#endif

        GJBaseGameLayer::update(totalDelta);

#ifdef GEODE_IS_ARM_MAC
        this->m_loadingLayer = originalLoadingLayer;
#endif
    }
};

class $modify(TPSBypassPLHook, PlayLayer) {

    static void onModify(auto& self) {
        setupTpsHooks(self.m_hooks);
    }

    // we would like to fix the percentage calculation, which uses constant 240 TPS to determine the
    // progress
    int calculationFix() {
        auto timestamp = m_level->m_timestamp;
        auto currentProgress = m_gameState.m_currentProgress;
        // this is only an issue for 2.2+ levels (with TPS greater than 240)
        if (timestamp > 0 && Bot::get().getTPS() != 240.f) {
            // recalculate m_currentProgress based on the actual time passed
            auto progress = getActualProgress(this);
            m_gameState.m_currentProgress = timestamp * progress * 2 / 100.f;
        }
        return currentProgress;
    }

    void updateProgressbar() {
        auto currentProgress = calculationFix();
        PlayLayer::updateProgressbar();
        m_gameState.m_currentProgress = currentProgress;
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) override {
        auto currentProgress = calculationFix();
        PlayLayer::destroyPlayer(player, object);
        m_gameState.m_currentProgress = currentProgress;
    }

    void levelComplete() {
        // levelComplete uses m_gameState.m_unkUint2 to store the timestamp
        // also we can't rely on m_level->m_timestamp, because it might not be updated yet
        auto oldTimestamp = m_gameState.m_commandIndex;
        if (Bot::get().getTPS() != 240.f) {
            auto ticks = static_cast<uint32_t>(std::round(m_gameState.m_levelTime * 480));
            m_gameState.m_commandIndex = ticks;
        }
        PlayLayer::levelComplete();
        m_gameState.m_commandIndex = oldTimestamp;
    }
};
