// The command "haylen engine contract" generates this file from `engine/contract/animation3d.json`, and the digest of the rest of the file is `7a094b55649e37bc7b29792e66d472e17ff3a68817067db8e3721845f876b5e3`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/3d/animation/TimelinePlayers3DClient.hpp"
#include "haylen/animation/Loop.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation3d {

// The base of an implementation of `haylen.animation3d.TimelinePlayers3D`, whose object fills the table of the contract with the functions of the class.
class TimelinePlayers3DProvider {
  public:
    virtual ~TimelinePlayers3DProvider() = default;

    TimelinePlayers3DProvider(const TimelinePlayers3DProvider&) = delete;
    TimelinePlayers3DProvider& operator=(const TimelinePlayers3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TimelinePlayers3DClient getClient() noexcept {
        return TimelinePlayers3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TimelinePlayers3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TimelinePlayers3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TimelinePlayers3DClient getInner() const noexcept {
        return TimelinePlayers3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const TimelinePlayers3DClient::Options& options) = 0;
    virtual void play(HaylenHandle player) = 0;
    virtual void pause(HaylenHandle player) = 0;
    virtual void stop(HaylenHandle player) = 0;
    virtual void setTime(HaylenHandle player, float time) = 0;
    virtual void setSpeed(HaylenHandle player, float speed) = 0;
    virtual void setLoop(HaylenHandle player, haylen::animation::Loop loop) = 0;
    virtual void update(HaylenHandle player, float deltaSeconds) = 0;
    [[nodiscard]] virtual TimelinePlayers3DClient::State getState(HaylenHandle player) = 0;
    virtual void listen(HaylenHandle player, TimelinePlayers3DClient::Event event, HaylenCallback heard, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle player) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle player) = 0;

  protected:
    TimelinePlayers3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation3DTimelinePlayers3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION3D_TIMELINE_PLAYERS3D_OPTIONS_TYPE, "haylen.animation3d.TimelinePlayers3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<TimelinePlayers3DProvider*>(self)->getKnownChains(), TimelinePlayers3DClient::kName, "create");
            *result = static_cast<TimelinePlayers3DProvider*>(self)->create(owner, TimelinePlayers3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult playEntry(void* self, HaylenHandle player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "play", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->play(player); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "pause", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->pause(player); });
    }

    static HaylenResult stopEntry(void* self, HaylenHandle player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "stop", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->stop(player); });
    }

    static HaylenResult setTimeEntry(void* self, HaylenHandle player, float time, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "setTime", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->setTime(player, time); });
    }

    static HaylenResult setSpeedEntry(void* self, HaylenHandle player, float speed, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "setSpeed", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->setSpeed(player, speed); });
    }

    static HaylenResult setLoopEntry(void* self, HaylenHandle player, uint32_t loop, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "setLoop", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->setLoop(player, static_cast<haylen::animation::Loop>(loop)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle player, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "update", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->update(player, deltaSeconds); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle player, HaylenAnimation3DTimelinePlayers3DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "getState", {}}, [&] { *result = TimelinePlayers3DClient::State::toC(static_cast<TimelinePlayers3DProvider*>(self)->getState(player)); });
    }

    static HaylenResult listenEntry(void* self, HaylenHandle player, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<TimelinePlayers3DProvider*>(self)->listen(player, static_cast<TimelinePlayers3DClient::Event>(event), heard, owner);
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle player, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<TimelinePlayers3DProvider*>(self)->getInstance(player); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<TimelinePlayers3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle player, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TimelinePlayers3DClient::kName, "release", {}}, [&] { static_cast<TimelinePlayers3DProvider*>(self)->release(player); });
    }

    [[nodiscard]] static const HaylenAnimation3DTimelinePlayers3DTable& getTable() noexcept {
        static constexpr HaylenAnimation3DTimelinePlayers3DTable table{.create = &TimelinePlayers3DProvider::createEntry, .play = &TimelinePlayers3DProvider::playEntry, .pause = &TimelinePlayers3DProvider::pauseEntry, .stop = &TimelinePlayers3DProvider::stopEntry, .setTime = &TimelinePlayers3DProvider::setTimeEntry, .setSpeed = &TimelinePlayers3DProvider::setSpeedEntry, .setLoop = &TimelinePlayers3DProvider::setLoopEntry, .update = &TimelinePlayers3DProvider::updateEntry, .getState = &TimelinePlayers3DProvider::getStateEntry, .listen = &TimelinePlayers3DProvider::listenEntry, .getInstance = &TimelinePlayers3DProvider::getInstanceEntry, .fromInstance = &TimelinePlayers3DProvider::fromInstanceEntry, .release = &TimelinePlayers3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation3d
