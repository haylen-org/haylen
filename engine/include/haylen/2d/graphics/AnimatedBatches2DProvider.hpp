// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `0cbecf2dc0cfec8e67270f6369f21affe66ec5703d9ed2308d44c615b79f88b9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/2d/graphics/AnimatedBatches2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics2d {

// The base of an implementation of `haylen.graphics2d.AnimatedBatches2D`, whose object fills the table of the contract with the functions of the class.
class AnimatedBatches2DProvider {
  public:
    virtual ~AnimatedBatches2DProvider() = default;

    AnimatedBatches2DProvider(const AnimatedBatches2DProvider&) = delete;
    AnimatedBatches2DProvider& operator=(const AnimatedBatches2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] AnimatedBatches2DClient getClient() noexcept {
        return AnimatedBatches2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static AnimatedBatches2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<AnimatedBatches2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] AnimatedBatches2DClient getInner() const noexcept {
        return AnimatedBatches2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual AnimatedBatches2DClient::Sprite getDefaults() noexcept = 0;
    [[nodiscard]] virtual AnimatedBatches2DClient::Draw getDefaultDraw() noexcept = 0;
    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const AnimatedBatches2DClient::Options& options) = 0;
    virtual void addAnimation(HaylenHandle batch, std::string_view name, HaylenHandle atlas, std::string_view animation) = 0;
    virtual void getAnimations(HaylenHandle batch, HaylenSink animations) = 0;
    virtual void reserve(HaylenHandle batch, std::uint32_t count) = 0;
    [[nodiscard]] virtual std::uint32_t add(HaylenHandle batch, const AnimatedBatches2DClient::Sprite& sprite, std::uint32_t count) = 0;
    virtual void set(HaylenHandle batch, std::uint32_t sprite, const AnimatedBatches2DClient::Sprite& value) = 0;
    [[nodiscard]] virtual AnimatedBatches2DClient::Sprite get(HaylenHandle batch, std::uint32_t sprite) = 0;
    [[nodiscard]] virtual AnimatedBatches2DClient::State getState(HaylenHandle batch, std::uint32_t sprite) = 0;
    [[nodiscard]] virtual std::uint32_t getCount(HaylenHandle batch) = 0;
    virtual void remove(HaylenHandle batch, std::span<const uint32_t> sprites) = 0;
    virtual void clear(HaylenHandle batch) = 0;
    virtual void writeFields(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values) = 0;
    virtual void readFields(HaylenHandle batch, std::span<const uint32_t> fields, std::uint32_t first, varn_dataview* values) = 0;
    virtual void setSpeeds(HaylenHandle batch, std::uint32_t first, std::span<const float> speeds) = 0;
    virtual void setScales(HaylenHandle batch, std::uint32_t first, std::span<const HaylenVec2> scales) = 0;
    virtual void setPartColors(HaylenHandle batch, std::uint32_t first, std::span<const HaylenGraphics2DAnimatedBatches2DPartColors> colors) = 0;
    virtual void play(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation) = 0;
    virtual void restart(HaylenHandle batch, std::span<const uint32_t> sprites, std::string_view animation) = 0;
    virtual void seek(HaylenHandle batch, std::uint32_t first, std::span<const double> times) = 0;
    virtual void update(HaylenHandle batch, float deltaSeconds) = 0;
    virtual void step(HaylenHandle batch, std::uint32_t ticks) = 0;
    virtual void listen(HaylenHandle batch, HaylenCallback heard, HaylenOwner owner) = 0;
    virtual void draw(HaylenHandle batch, const AnimatedBatches2DClient::Draw& options) = 0;
    [[nodiscard]] virtual HaylenHandle makeStateGraphPlayer(HaylenHandle batch, std::uint32_t sprite, HaylenHandle graph, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle getTexture(HaylenHandle batch, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle batch) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle batch) = 0;

  protected:
    AnimatedBatches2DProvider() = default;

  private:
    HaylenObject inner{};

    static void getDefaultsEntry(void* self, HaylenGraphics2DAnimatedBatches2DSprite* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getDefaults", {}}, [&]() noexcept { *result = AnimatedBatches2DClient::Sprite::toC(static_cast<AnimatedBatches2DProvider*>(self)->getDefaults()); });
    }

    static void getDefaultDrawEntry(void* self, HaylenGraphics2DAnimatedBatches2DDraw* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getDefaultDraw", {}}, [&]() noexcept { *result = AnimatedBatches2DClient::Draw::toC(static_cast<AnimatedBatches2DProvider*>(self)->getDefaultDraw()); });
    }

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics2DAnimatedBatches2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_OPTIONS_TYPE, "haylen.graphics2d.AnimatedBatches2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<AnimatedBatches2DProvider*>(self)->getKnownChains(), AnimatedBatches2DClient::kName, "create");
            *result = static_cast<AnimatedBatches2DProvider*>(self)->create(owner, AnimatedBatches2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult addAnimationEntry(void* self, HaylenHandle batch, HaylenString name, HaylenHandle atlas, HaylenString animation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "addAnimation", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->addAnimation(batch, haylen::core::ContractValues::fromC(name), atlas, haylen::core::ContractValues::fromC(animation)); });
    }

    static HaylenResult getAnimationsEntry(void* self, HaylenHandle batch, HaylenSink animations, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getAnimations", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->getAnimations(batch, animations); });
    }

    static HaylenResult reserveEntry(void* self, HaylenHandle batch, uint32_t count, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "reserve", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->reserve(batch, count); });
    }

    static HaylenResult addEntry(void* self, HaylenHandle batch, const HaylenGraphics2DAnimatedBatches2DSprite* sprite, uint32_t count, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "add", {{sprite == nullptr ? nullptr : &sprite->header, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_SPRITE_TYPE, "haylen.graphics2d.AnimatedBatches2D.Sprite"}}}, [&] {
            haylen::core::ContractChain::requireKnown(sprite->header.next, static_cast<AnimatedBatches2DProvider*>(self)->getKnownChains(), AnimatedBatches2DClient::kName, "add");
            *result = static_cast<AnimatedBatches2DProvider*>(self)->add(batch, AnimatedBatches2DClient::Sprite::fromC(*sprite), count);
        });
        // clang-format on
    }

    static HaylenResult setEntry(void* self, HaylenHandle batch, uint32_t sprite, const HaylenGraphics2DAnimatedBatches2DSprite* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "set", {{value == nullptr ? nullptr : &value->header, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_SPRITE_TYPE, "haylen.graphics2d.AnimatedBatches2D.Sprite"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<AnimatedBatches2DProvider*>(self)->getKnownChains(), AnimatedBatches2DClient::kName, "set");
            static_cast<AnimatedBatches2DProvider*>(self)->set(batch, sprite, AnimatedBatches2DClient::Sprite::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult getEntry(void* self, HaylenHandle batch, uint32_t sprite, HaylenGraphics2DAnimatedBatches2DSprite* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "get", {}}, [&] { *result = AnimatedBatches2DClient::Sprite::toC(static_cast<AnimatedBatches2DProvider*>(self)->get(batch, sprite)); });
    }

    static HaylenResult getStateEntry(void* self, HaylenHandle batch, uint32_t sprite, HaylenGraphics2DAnimatedBatches2DState* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getState", {}}, [&] { *result = AnimatedBatches2DClient::State::toC(static_cast<AnimatedBatches2DProvider*>(self)->getState(batch, sprite)); });
    }

    static HaylenResult getCountEntry(void* self, HaylenHandle batch, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getCount", {}}, [&] { *result = static_cast<AnimatedBatches2DProvider*>(self)->getCount(batch); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle batch, const uint32_t* sprites, size_t spritesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "remove", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->remove(batch, spritesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(sprites, spritesCount)); });
    }

    static HaylenResult clearEntry(void* self, HaylenHandle batch, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "clear", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->clear(batch); });
    }

    static HaylenResult writeFieldsEntry(void* self, HaylenHandle batch, const uint32_t* fields, size_t fieldsCount, uint32_t first, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "writeFields", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->writeFields(batch, fieldsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(fields, fieldsCount), first, values); });
    }

    static HaylenResult readFieldsEntry(void* self, HaylenHandle batch, const uint32_t* fields, size_t fieldsCount, uint32_t first, varn_dataview* values, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "readFields", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->readFields(batch, fieldsCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(fields, fieldsCount), first, values); });
    }

    static HaylenResult setSpeedsEntry(void* self, HaylenHandle batch, uint32_t first, const float* speeds, size_t speedsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "setSpeeds", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->setSpeeds(batch, first, speedsCount == 0 ? std::span<const float>() : std::span<const float>(speeds, speedsCount)); });
    }

    static HaylenResult setScalesEntry(void* self, HaylenHandle batch, uint32_t first, const HaylenVec2* scales, size_t scalesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "setScales", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->setScales(batch, first, scalesCount == 0 ? std::span<const HaylenVec2>() : std::span<const HaylenVec2>(scales, scalesCount)); });
    }

    static HaylenResult setPartColorsEntry(void* self, HaylenHandle batch, uint32_t first, const HaylenGraphics2DAnimatedBatches2DPartColors* colors, size_t colorsCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "setPartColors", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->setPartColors(batch, first, colorsCount == 0 ? std::span<const HaylenGraphics2DAnimatedBatches2DPartColors>() : std::span<const HaylenGraphics2DAnimatedBatches2DPartColors>(colors, colorsCount)); });
    }

    static HaylenResult playEntry(void* self, HaylenHandle batch, const uint32_t* sprites, size_t spritesCount, HaylenString animation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "play", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->play(batch, spritesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(sprites, spritesCount), haylen::core::ContractValues::fromC(animation)); });
    }

    static HaylenResult restartEntry(void* self, HaylenHandle batch, const uint32_t* sprites, size_t spritesCount, HaylenString animation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "restart", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->restart(batch, spritesCount == 0 ? std::span<const uint32_t>() : std::span<const uint32_t>(sprites, spritesCount), haylen::core::ContractValues::fromC(animation)); });
    }

    static HaylenResult seekEntry(void* self, HaylenHandle batch, uint32_t first, const double* times, size_t timesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "seek", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->seek(batch, first, timesCount == 0 ? std::span<const double>() : std::span<const double>(times, timesCount)); });
    }

    static HaylenResult updateEntry(void* self, HaylenHandle batch, float deltaSeconds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "update", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->update(batch, deltaSeconds); });
    }

    static HaylenResult stepEntry(void* self, HaylenHandle batch, uint32_t ticks, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "step", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->step(batch, ticks); });
    }

    static HaylenResult listenEntry(void* self, HaylenHandle batch, HaylenCallback heard, HaylenOwner owner, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "listen", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(heard);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<AnimatedBatches2DProvider*>(self)->listen(batch, heard, owner);
        });
        // clang-format on
    }

    static HaylenResult drawEntry(void* self, HaylenHandle batch, const HaylenGraphics2DAnimatedBatches2DDraw* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "draw", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS2D_ANIMATED_BATCHES2D_DRAW_TYPE, "haylen.graphics2d.AnimatedBatches2D.Draw"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<AnimatedBatches2DProvider*>(self)->getKnownChains(), AnimatedBatches2DClient::kName, "draw");
            static_cast<AnimatedBatches2DProvider*>(self)->draw(batch, AnimatedBatches2DClient::Draw::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult makeStateGraphPlayerEntry(void* self, HaylenHandle batch, uint32_t sprite, HaylenHandle graph, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "makeStateGraphPlayer", {}}, [&] { *result = static_cast<AnimatedBatches2DProvider*>(self)->makeStateGraphPlayer(batch, sprite, graph, owner); });
    }

    static HaylenResult getTextureEntry(void* self, HaylenHandle batch, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getTexture", {}}, [&] { *result = static_cast<AnimatedBatches2DProvider*>(self)->getTexture(batch, owner); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle batch, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<AnimatedBatches2DProvider*>(self)->getInstance(batch); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<AnimatedBatches2DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle batch, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, AnimatedBatches2DClient::kName, "release", {}}, [&] { static_cast<AnimatedBatches2DProvider*>(self)->release(batch); });
    }

    [[nodiscard]] static const HaylenGraphics2DAnimatedBatches2DTable& getTable() noexcept {
        static constexpr HaylenGraphics2DAnimatedBatches2DTable table{.getDefaults = &AnimatedBatches2DProvider::getDefaultsEntry, .getDefaultDraw = &AnimatedBatches2DProvider::getDefaultDrawEntry, .create = &AnimatedBatches2DProvider::createEntry, .addAnimation = &AnimatedBatches2DProvider::addAnimationEntry, .getAnimations = &AnimatedBatches2DProvider::getAnimationsEntry, .reserve = &AnimatedBatches2DProvider::reserveEntry, .add = &AnimatedBatches2DProvider::addEntry, .set = &AnimatedBatches2DProvider::setEntry, .get = &AnimatedBatches2DProvider::getEntry, .getState = &AnimatedBatches2DProvider::getStateEntry, .getCount = &AnimatedBatches2DProvider::getCountEntry, .remove = &AnimatedBatches2DProvider::removeEntry, .clear = &AnimatedBatches2DProvider::clearEntry, .writeFields = &AnimatedBatches2DProvider::writeFieldsEntry, .readFields = &AnimatedBatches2DProvider::readFieldsEntry, .setSpeeds = &AnimatedBatches2DProvider::setSpeedsEntry, .setScales = &AnimatedBatches2DProvider::setScalesEntry, .setPartColors = &AnimatedBatches2DProvider::setPartColorsEntry, .play = &AnimatedBatches2DProvider::playEntry, .restart = &AnimatedBatches2DProvider::restartEntry, .seek = &AnimatedBatches2DProvider::seekEntry, .update = &AnimatedBatches2DProvider::updateEntry, .step = &AnimatedBatches2DProvider::stepEntry, .listen = &AnimatedBatches2DProvider::listenEntry, .draw = &AnimatedBatches2DProvider::drawEntry, .makeStateGraphPlayer = &AnimatedBatches2DProvider::makeStateGraphPlayerEntry, .getTexture = &AnimatedBatches2DProvider::getTextureEntry, .getInstance = &AnimatedBatches2DProvider::getInstanceEntry, .fromInstance = &AnimatedBatches2DProvider::fromInstanceEntry, .release = &AnimatedBatches2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics2d
