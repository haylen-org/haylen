// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `7eccdd444332c34aec906f58d0452707ae734c5ed1c139317d8e607ee93464be`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/animation/SpriteAnimators2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.SpriteAnimators2D`, whose object fills the table of the contract with the functions of the class.
class SpriteAnimators2DProvider {
  public:
    virtual ~SpriteAnimators2DProvider() = default;

    SpriteAnimators2DProvider(const SpriteAnimators2DProvider&) = delete;
    SpriteAnimators2DProvider& operator=(const SpriteAnimators2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SpriteAnimators2DClient getClient() noexcept {
        return SpriteAnimators2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SpriteAnimators2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SpriteAnimators2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SpriteAnimators2DClient getInner() const noexcept {
        return SpriteAnimators2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const SpriteAnimators2DClient::Options& options) = 0;
    virtual void add(HaylenHandle animator, std::string_view name, HaylenHandle atlas, std::string_view animation) = 0;
    virtual void play(HaylenHandle animator, std::string_view name) = 0;
    virtual void restart(HaylenHandle animator, std::string_view name) = 0;
    virtual void queue(HaylenHandle animator, std::string_view name) = 0;
    virtual void clearQueue(HaylenHandle animator) = 0;
    virtual void pause(HaylenHandle animator) = 0;
    virtual void resume(HaylenHandle animator) = 0;
    virtual void setTime(HaylenHandle animator, double time) = 0;
    virtual void setSpeed(HaylenHandle animator, float speed) = 0;
    virtual void setPivot(HaylenHandle animator, haylen::math::Vec2 pivot) = 0;
    virtual void update(HaylenHandle animator, float deltaSeconds) = 0;
    virtual void step(HaylenHandle animator, std::uint32_t ticks) = 0;
    [[nodiscard]] virtual SpriteAnimators2DClient::State getState(HaylenHandle animator) = 0;
    virtual void show(HaylenHandle animator, std::uint64_t tree, std::uint64_t node) = 0;
    [[nodiscard]] virtual SpriteAnimators2DClient::Frame getFrame(HaylenHandle animator) = 0;
    [[nodiscard]] virtual HaylenHandle getTexture(HaylenHandle animator, HaylenOwner owner) = 0;
    virtual void getBoxes(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink boxes) = 0;
    virtual void getPoints(HaylenHandle animator, std::uint64_t tree, std::uint64_t node, HaylenSink points) = 0;
    [[nodiscard]] virtual HaylenHandle makeStateGraphPlayer(HaylenHandle animator, HaylenHandle graph, HaylenOwner owner) = 0;
    virtual void listen(HaylenHandle animator, SpriteAnimators2DClient::Event event, HaylenCallback heard, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle animator) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle animator) = 0;

  protected:
    SpriteAnimators2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation2DSpriteAnimators2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION2D_SPRITE_ANIMATORS2D_OPTIONS_TYPE, "haylen.animation2d.SpriteAnimators2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SpriteAnimators2DProvider*>(self)->getKnownChains(), SpriteAnimators2DClient::kName, "create");
            *result = static_cast<SpriteAnimators2DProvider*>(self)->create(owner, SpriteAnimators2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addEntry(void* self, HaylenHandle animator, HaylenString name, HaylenHandle atlas, HaylenString animation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "add", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->add(animator, haylen::core::ContractValues::fromC(name), atlas, haylen::core::ContractValues::fromC(animation)); });
    }

    static HaylenResult playEntry(void* self, HaylenHandle animator, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "play", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->play(animator, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult restartEntry(void* self, HaylenHandle animator, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "restart", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->restart(animator, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult queueEntry(void* self, HaylenHandle animator, HaylenString name, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "queue", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->queue(animator, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult clearQueueEntry(void* self, HaylenHandle animator, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "clearQueue", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->clearQueue(animator); });
    }

    static HaylenResult pauseEntry(void* self, HaylenHandle animator, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "pause", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->pause(animator); });
    }

    static HaylenResult resumeEntry(void* self, HaylenHandle animator, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "resume", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->resume(animator); });
    }

    static HaylenResult setTimeEntry(void* self, HaylenHandle animator, double time, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "setTime", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->setTime(animator, time); });
    }

    static HaylenResult setSpeedEntry(void* self, HaylenHandle animator, float speed, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "setSpeed", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->setSpeed(animator, speed); });
    }

    static HaylenResult setPivotEntry(void* self, HaylenHandle animator, HaylenVec2 pivot, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "setPivot", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->setPivot(animator, haylen::core::ContractValues::fromC(pivot)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle animator, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "update", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->update(animator, deltaSeconds); });
    }

    static HaylenResult stepEntry(void* self, HaylenHandle animator, uint32_t ticks, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "step", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->step(animator, ticks); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle animator, HaylenAnimation2DSpriteAnimators2DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "getState", {}}, [&] { *result = SpriteAnimators2DClient::State::toC(static_cast<SpriteAnimators2DProvider*>(self)->getState(animator)); });
    }

    static HaylenResult showEntry(void* self, HaylenHandle animator, uint64_t tree, uint64_t node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "show", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->show(animator, tree, node); });
    }

    static HaylenResult getFrameEntry(void* self, HaylenHandle animator, HaylenAnimation2DSpriteAnimators2DFrame* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "getFrame", {}}, [&] { *result = SpriteAnimators2DClient::Frame::toC(static_cast<SpriteAnimators2DProvider*>(self)->getFrame(animator)); });
    }

    static HaylenResult getTextureEntry(void* self, HaylenHandle animator, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "getTexture", {}}, [&] { *result = static_cast<SpriteAnimators2DProvider*>(self)->getTexture(animator, owner); });
    }

    static HaylenResult getBoxesEntry(void* self, HaylenHandle animator, uint64_t tree, uint64_t node, HaylenSink boxes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "getBoxes", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->getBoxes(animator, tree, node, boxes); });
    }

    static HaylenResult getPointsEntry(void* self, HaylenHandle animator, uint64_t tree, uint64_t node, HaylenSink points, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "getPoints", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->getPoints(animator, tree, node, points); });
    }

    static HaylenResult makeStateGraphPlayerEntry(void* self, HaylenHandle animator, HaylenHandle graph, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "makeStateGraphPlayer", {}}, [&] { *result = static_cast<SpriteAnimators2DProvider*>(self)->makeStateGraphPlayer(animator, graph, owner); });
    }

    static HaylenResult listenEntry(void* self, HaylenHandle animator, uint32_t event, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<SpriteAnimators2DProvider*>(self)->listen(animator, static_cast<SpriteAnimators2DClient::Event>(event), heard, owner);
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle animator, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<SpriteAnimators2DProvider*>(self)->getInstance(animator); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<SpriteAnimators2DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle animator, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAnimators2DClient::kName, "release", {}}, [&] { static_cast<SpriteAnimators2DProvider*>(self)->release(animator); });
    }

    [[nodiscard]] static const HaylenAnimation2DSpriteAnimators2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DSpriteAnimators2DTable table{.create = &SpriteAnimators2DProvider::createEntry, .add = &SpriteAnimators2DProvider::addEntry, .play = &SpriteAnimators2DProvider::playEntry, .restart = &SpriteAnimators2DProvider::restartEntry, .queue = &SpriteAnimators2DProvider::queueEntry, .clearQueue = &SpriteAnimators2DProvider::clearQueueEntry, .pause = &SpriteAnimators2DProvider::pauseEntry, .resume = &SpriteAnimators2DProvider::resumeEntry, .setTime = &SpriteAnimators2DProvider::setTimeEntry, .setSpeed = &SpriteAnimators2DProvider::setSpeedEntry, .setPivot = &SpriteAnimators2DProvider::setPivotEntry, .update = &SpriteAnimators2DProvider::updateEntry, .step = &SpriteAnimators2DProvider::stepEntry, .getState = &SpriteAnimators2DProvider::getStateEntry, .show = &SpriteAnimators2DProvider::showEntry, .getFrame = &SpriteAnimators2DProvider::getFrameEntry, .getTexture = &SpriteAnimators2DProvider::getTextureEntry, .getBoxes = &SpriteAnimators2DProvider::getBoxesEntry, .getPoints = &SpriteAnimators2DProvider::getPointsEntry, .makeStateGraphPlayer = &SpriteAnimators2DProvider::makeStateGraphPlayerEntry, .listen = &SpriteAnimators2DProvider::listenEntry, .getInstance = &SpriteAnimators2DProvider::getInstanceEntry, .fromInstance = &SpriteAnimators2DProvider::fromInstanceEntry, .release = &SpriteAnimators2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation2d
