// The command "haylen engine contract" generates this file from `engine/contract/tweens.json`, and the digest of the rest of the file is `09c0147adfc58121bf523a5570e35c167d6417b59105cfd618a8c6cb20fe3d34`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/MotionReduction.hpp"
#include "haylen/core/ProcessMode.hpp"
#include "haylen/tweens/TweenClient.hpp"

namespace haylen::tweens {

// The base of an implementation of `haylen.tweens.Tween`, whose object fills the table of the contract with the functions of the class.
class TweenProvider {
  public:
    virtual ~TweenProvider() = default;

    TweenProvider(const TweenProvider&) = delete;
    TweenProvider& operator=(const TweenProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TweenClient getClient() noexcept {
        return TweenClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TweenProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TweenProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::string_view getTag() noexcept = 0;
    [[nodiscard]] virtual haylen::core::ProcessMode getProcessMode() noexcept = 0;
    [[nodiscard]] virtual TweenClient::TimeSource getTimeSource() noexcept = 0;
    [[nodiscard]] virtual haylen::core::MotionReduction getMotionReduction() noexcept = 0;
    [[nodiscard]] virtual bool isPlaying() noexcept = 0;
    [[nodiscard]] virtual bool isAlive() noexcept = 0;
    [[nodiscard]] virtual bool isOwnerEnded() noexcept = 0;
    virtual void advance(float seconds) = 0;
    virtual void complete(bool withCallbacks) = 0;
    virtual void cancel() = 0;
    virtual void pause() noexcept = 0;
    virtual void resume() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    TweenProvider() = default;

  private:
    static HaylenString getTagEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "getTag", {}}, [&]() noexcept { return haylen::core::ContractValues::toC(static_cast<TweenProvider*>(self)->getTag()); });
    }

    static uint32_t getProcessModeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "getProcessMode", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<TweenProvider*>(self)->getProcessMode()); });
    }

    static uint32_t getTimeSourceEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "getTimeSource", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<TweenProvider*>(self)->getTimeSource()); });
    }

    static uint32_t getMotionReductionEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "getMotionReduction", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<TweenProvider*>(self)->getMotionReduction()); });
    }

    static bool isPlayingEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "isPlaying", {}}, [&]() noexcept { return static_cast<TweenProvider*>(self)->isPlaying(); });
    }

    static bool isAliveEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "isAlive", {}}, [&]() noexcept { return static_cast<TweenProvider*>(self)->isAlive(); });
    }

    static bool isOwnerEndedEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "isOwnerEnded", {}}, [&]() noexcept { return static_cast<TweenProvider*>(self)->isOwnerEnded(); });
    }

    static HaylenResult advanceEntry(void* self, float seconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "advance", {}}, [&] { static_cast<TweenProvider*>(self)->advance(seconds); });
    }

    static HaylenResult completeEntry(void* self, bool withCallbacks, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "complete", {}}, [&] { static_cast<TweenProvider*>(self)->complete(withCallbacks); });
    }

    static HaylenResult cancelEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "cancel", {}}, [&] { static_cast<TweenProvider*>(self)->cancel(); });
    }

    static void pauseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "pause", {}}, [&]() noexcept { static_cast<TweenProvider*>(self)->pause(); });
    }

    static void resumeEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "resume", {}}, [&]() noexcept { static_cast<TweenProvider*>(self)->resume(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, TweenClient::kName, "release", {}}, [&]() noexcept { static_cast<TweenProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenTweensTweenTable& getTable() noexcept {
        static constexpr HaylenTweensTweenTable table{.getTag = &TweenProvider::getTagEntry, .getProcessMode = &TweenProvider::getProcessModeEntry, .getTimeSource = &TweenProvider::getTimeSourceEntry, .getMotionReduction = &TweenProvider::getMotionReductionEntry, .isPlaying = &TweenProvider::isPlayingEntry, .isAlive = &TweenProvider::isAliveEntry, .isOwnerEnded = &TweenProvider::isOwnerEndedEntry, .advance = &TweenProvider::advanceEntry, .complete = &TweenProvider::completeEntry, .cancel = &TweenProvider::cancelEntry, .pause = &TweenProvider::pauseEntry, .resume = &TweenProvider::resumeEntry, .release = &TweenProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::tweens
