// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `6e8ae86337a740458850661b68d0f3efca73f9ec865f32323b8c2b8c266511a9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Materials3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Materials3D`, whose object fills the table of the contract with the functions of the class.
class Materials3DProvider {
  public:
    virtual ~Materials3DProvider() = default;

    Materials3DProvider(const Materials3DProvider&) = delete;
    Materials3DProvider& operator=(const Materials3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Materials3DClient getClient() noexcept {
        return Materials3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Materials3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Materials3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Materials3DClient getInner() const noexcept {
        return Materials3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Materials3DClient::Options& options) = 0;
    [[nodiscard]] virtual Materials3DClient::Options getDefaults() noexcept = 0;
    virtual void setOptions(HaylenHandle material, const Materials3DClient::Options& options) = 0;
    virtual void set(HaylenHandle material, std::string_view name, std::span<const float> values) = 0;
    virtual void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle material) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle material) = 0;

  protected:
    Materials3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics3DMaterials3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_MATERIALS3D_OPTIONS_TYPE, "haylen.graphics3d.Materials3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Materials3DProvider*>(self)->getKnownChains(), Materials3DClient::kName, "create");
            *result = static_cast<Materials3DProvider*>(self)->create(owner, Materials3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static void getDefaultsEntry(void* self, HaylenGraphics3DMaterials3DOptions* result) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "getDefaults", {}}, [&]() noexcept { *result = Materials3DClient::Options::toC(static_cast<Materials3DProvider*>(self)->getDefaults()); });
    }

    static HaylenResult setOptionsEntry(void* self, HaylenHandle material, const HaylenGraphics3DMaterials3DOptions* options, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "setOptions", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_MATERIALS3D_OPTIONS_TYPE, "haylen.graphics3d.Materials3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Materials3DProvider*>(self)->getKnownChains(), Materials3DClient::kName, "setOptions");
            static_cast<Materials3DProvider*>(self)->setOptions(material, Materials3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult setEntry(void* self, HaylenHandle material, HaylenString name, const float* values, size_t valuesCount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "set", {}}, [&] { static_cast<Materials3DProvider*>(self)->set(material, haylen::core::ContractValues::fromC(name), valuesCount == 0 ? std::span<const float>() : std::span<const float>(values, valuesCount)); });
    }

    static HaylenResult setTextureEntry(void* self, HaylenHandle material, HaylenString name, HaylenHandle texture, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "setTexture", {}}, [&] { static_cast<Materials3DProvider*>(self)->setTexture(material, haylen::core::ContractValues::fromC(name), texture); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle material, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Materials3DProvider*>(self)->getInstance(material); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Materials3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle material, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Materials3DClient::kName, "release", {}}, [&] { static_cast<Materials3DProvider*>(self)->release(material); });
    }

    [[nodiscard]] static const HaylenGraphics3DMaterials3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DMaterials3DTable table{.create = &Materials3DProvider::createEntry, .getDefaults = &Materials3DProvider::getDefaultsEntry, .setOptions = &Materials3DProvider::setOptionsEntry, .set = &Materials3DProvider::setEntry, .setTexture = &Materials3DProvider::setTextureEntry, .getInstance = &Materials3DProvider::getInstanceEntry, .fromInstance = &Materials3DProvider::fromInstanceEntry, .release = &Materials3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
