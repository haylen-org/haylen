// The command "haylen engine contract" generates this file from `engine/contract/physics2d.json`, and the digest of the rest of the file is `ea62b81c7510c5825db754df68851b8967becdf0523f45da7b3eac132e15346b`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The base of an implementation of `haylen.physics2d.CharacterMotion2D`, whose object fills the table of the contract with the functions of the class.
class CharacterMotion2DProvider {
  public:
    virtual ~CharacterMotion2DProvider() = default;

    CharacterMotion2DProvider(const CharacterMotion2DProvider&) = delete;
    CharacterMotion2DProvider& operator=(const CharacterMotion2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] CharacterMotion2DClient getClient() noexcept {
        return CharacterMotion2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static CharacterMotion2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<CharacterMotion2DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual CharacterMotion2DClient::State move(haylen::math::Vec2 delta) noexcept = 0;
    [[nodiscard]] virtual CharacterMotion2DClient::State setPosition(haylen::math::Vec2 value) noexcept = 0;
    [[nodiscard]] virtual bool setShape(HaylenHandle shape, CharacterMotion2DClient::Fit fit) = 0;
    [[nodiscard]] virtual haylen::math::Vec2 clip(haylen::math::Vec2 velocity) noexcept = 0;
    virtual void leaveGround() noexcept = 0;
    [[nodiscard]] virtual CharacterMotion2DClient::Ground getGround() noexcept = 0;
    virtual void configure(const CharacterMotion2DClient::Options& options) = 0;
    virtual void saveState(HaylenSink bytes) noexcept = 0;
    [[nodiscard]] virtual std::uint64_t restoreState(std::span<const std::byte> state) = 0;
    [[nodiscard]] virtual std::uint64_t hashState(std::uint64_t hash) noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    CharacterMotion2DProvider() = default;

  private:
    static void moveEntry(void* self, HaylenVec2 delta, HaylenPhysics2DCharacterMotion2DState* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = CharacterMotion2DClient::State::toC(static_cast<CharacterMotion2DProvider*>(self)->move(haylen::core::ContractValues::fromC(delta))); });
    }

    static void setPositionEntry(void* self, HaylenVec2 value, HaylenPhysics2DCharacterMotion2DState* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = CharacterMotion2DClient::State::toC(static_cast<CharacterMotion2DProvider*>(self)->setPosition(haylen::core::ContractValues::fromC(value))); });
    }

    static HaylenResult setShapeEntry(void* self, HaylenHandle shape, uint32_t fit, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<CharacterMotion2DProvider*>(self)->setShape(shape, static_cast<CharacterMotion2DClient::Fit>(fit)); });
    }

    static HaylenVec2 clipEntry(void* self, HaylenVec2 velocity) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<CharacterMotion2DProvider*>(self)->clip(haylen::core::ContractValues::fromC(velocity))); });
    }

    static void leaveGroundEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<CharacterMotion2DProvider*>(self)->leaveGround(); });
    }

    static void getGroundEntry(void* self, HaylenPhysics2DCharacterMotion2DGround* result) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { *result = CharacterMotion2DClient::Ground::toC(static_cast<CharacterMotion2DProvider*>(self)->getGround()); });
    }

    static HaylenResult configureEntry(void* self, const HaylenPhysics2DCharacterMotion2DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Any, CharacterMotion2DClient::kName, "configure", {{options == nullptr ? nullptr : &options->header, HAYLEN_PHYSICS2D_CHARACTER_MOTION2D_OPTIONS_TYPE, "haylen.physics2d.CharacterMotion2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<CharacterMotion2DProvider*>(self)->getKnownChains(), CharacterMotion2DClient::kName, "configure");
            static_cast<CharacterMotion2DProvider*>(self)->configure(CharacterMotion2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static void saveStateEntry(void* self, HaylenSink bytes) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<CharacterMotion2DProvider*>(self)->saveState(bytes); });
    }

    static HaylenResult restoreStateEntry(void* self, HaylenBytes state, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<CharacterMotion2DProvider*>(self)->restoreState(haylen::core::ContractValues::fromC(state)); });
    }

    static uint64_t hashStateEntry(void* self, uint64_t hash) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<CharacterMotion2DProvider*>(self)->hashState(hash); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call([&]() noexcept { static_cast<CharacterMotion2DProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenPhysics2DCharacterMotion2DTable& getTable() noexcept {
        static constexpr HaylenPhysics2DCharacterMotion2DTable table{.move = &CharacterMotion2DProvider::moveEntry, .setPosition = &CharacterMotion2DProvider::setPositionEntry, .setShape = &CharacterMotion2DProvider::setShapeEntry, .clip = &CharacterMotion2DProvider::clipEntry, .leaveGround = &CharacterMotion2DProvider::leaveGroundEntry, .getGround = &CharacterMotion2DProvider::getGroundEntry, .configure = &CharacterMotion2DProvider::configureEntry, .saveState = &CharacterMotion2DProvider::saveStateEntry, .restoreState = &CharacterMotion2DProvider::restoreStateEntry, .hashState = &CharacterMotion2DProvider::hashStateEntry, .release = &CharacterMotion2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::physics2d
