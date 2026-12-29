// The command "haylen engine contract" generates this file from `engine/contract/animation2d.json`, and the digest of the rest of the file is `81960d85f62bf8f91f139fcf53c83a60f23df13c44bc3da1501217af0399d981`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/2d/animation/SpriteAtlases2DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::animation2d {

// The base of an implementation of `haylen.animation2d.SpriteAtlases2D`, whose object fills the table of the contract with the functions of the class.
class SpriteAtlases2DProvider {
  public:
    virtual ~SpriteAtlases2DProvider() = default;

    SpriteAtlases2DProvider(const SpriteAtlases2DProvider&) = delete;
    SpriteAtlases2DProvider& operator=(const SpriteAtlases2DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SpriteAtlases2DClient getClient() noexcept {
        return SpriteAtlases2DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SpriteAtlases2DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SpriteAtlases2DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SpriteAtlases2DClient getInner() const noexcept {
        return SpriteAtlases2DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const SpriteAtlases2DClient::Options& options) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle atlas) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle atlas) = 0;

  protected:
    SpriteAtlases2DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenAnimation2DSpriteAtlases2DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAtlases2DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_ANIMATION2D_SPRITE_ATLASES2D_OPTIONS_TYPE, "haylen.animation2d.SpriteAtlases2D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<SpriteAtlases2DProvider*>(self)->getKnownChains(), SpriteAtlases2DClient::kName, "create");
            *result = static_cast<SpriteAtlases2DProvider*>(self)->create(owner, SpriteAtlases2DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle atlas, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAtlases2DClient::kName, "getInstance", {}}, [&] { *result = static_cast<SpriteAtlases2DProvider*>(self)->getInstance(atlas); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAtlases2DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<SpriteAtlases2DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle atlas, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SpriteAtlases2DClient::kName, "release", {}}, [&] { static_cast<SpriteAtlases2DProvider*>(self)->release(atlas); });
    }

    [[nodiscard]] static const HaylenAnimation2DSpriteAtlases2DTable& getTable() noexcept {
        static constexpr HaylenAnimation2DSpriteAtlases2DTable table{.create = &SpriteAtlases2DProvider::createEntry, .getInstance = &SpriteAtlases2DProvider::getInstanceEntry, .fromInstance = &SpriteAtlases2DProvider::fromInstanceEntry, .release = &SpriteAtlases2DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::animation2d
