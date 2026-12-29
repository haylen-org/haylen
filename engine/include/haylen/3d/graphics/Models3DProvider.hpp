// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `a563b519472f5a83f1fb8b32044a4aa4d22451ba911685aa43a3239089222794`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/Models3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.Models3D`, whose object fills the table of the contract with the functions of the class.
class Models3DProvider {
  public:
    virtual ~Models3DProvider() = default;

    Models3DProvider(const Models3DProvider&) = delete;
    Models3DProvider& operator=(const Models3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Models3DClient getClient() noexcept {
        return Models3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Models3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Models3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Models3DClient getInner() const noexcept {
        return Models3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    [[nodiscard]] virtual HaylenHandle create(HaylenOwner owner, const Models3DClient::Options& options) = 0;
    virtual void decode(varn_dataview* encoded, const Models3DClient::DecodeOptions& options, HaylenOwner owner, HaylenCallback decoded) = 0;
    [[nodiscard]] virtual Models3DClient::Description describe(HaylenHandle model) = 0;
    [[nodiscard]] virtual HaylenHandle getMesh(HaylenHandle model, std::uint32_t mesh, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle getMaterial(HaylenHandle model, std::uint32_t material, HaylenOwner owner) = 0;
    [[nodiscard]] virtual std::uint32_t findMaterial(HaylenHandle model, std::string_view name) = 0;
    [[nodiscard]] virtual std::uint64_t instantiate(HaylenHandle model, std::uint64_t tree, std::uint64_t parent) = 0;
    [[nodiscard]] virtual HaylenInstance getInstance(HaylenHandle model) = 0;
    [[nodiscard]] virtual HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) = 0;
    virtual void release(HaylenHandle model) = 0;

  protected:
    Models3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult createEntry(void* self, HaylenOwner owner, const HaylenGraphics3DModels3DOptions* options, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "create", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_MODELS3D_OPTIONS_TYPE, "haylen.graphics3d.Models3D.Options"}}}, [&] {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Models3DProvider*>(self)->getKnownChains(), Models3DClient::kName, "create");
            *result = static_cast<Models3DProvider*>(self)->create(owner, Models3DClient::Options::fromC(*options));
        });
        // clang-format on
    }

    static HaylenResult decodeEntry(void* self, varn_dataview* encoded, const HaylenGraphics3DModels3DDecodeOptions* options, HaylenOwner owner, HaylenCallback decoded, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "decode", {{options == nullptr ? nullptr : &options->header, HAYLEN_GRAPHICS3D_MODELS3D_DECODE_OPTIONS_TYPE, "haylen.graphics3d.Models3D.DecodeOptions"}}}, [&]() noexcept {
            if (options != nullptr && options->header.type == HAYLEN_GRAPHICS3D_MODELS3D_DECODE_OPTIONS_TYPE) {
                static_cast<Models3DProvider*>(self)->releaseChain(options->header.next);
            }
            haylen::core::ContractArguments::release(decoded);
        }, [&](auto& handed) {
            haylen::core::ContractChain::requireKnown(options->header.next, static_cast<Models3DProvider*>(self)->getKnownChains(), Models3DClient::kName, "decode");
            const auto optionsValue = Models3DClient::DecodeOptions::fromC(*options);
            handed.pass();
            static_cast<Models3DProvider*>(self)->decode(encoded, optionsValue, owner, decoded);
        });
        // clang-format on
    }

    static HaylenResult describeEntry(void* self, HaylenHandle model, HaylenGraphics3DModels3DDescription* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "describe", {}}, [&] { *result = Models3DClient::Description::toC(static_cast<Models3DProvider*>(self)->describe(model)); });
    }

    static HaylenResult getMeshEntry(void* self, HaylenHandle model, uint32_t mesh, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "getMesh", {}}, [&] { *result = static_cast<Models3DProvider*>(self)->getMesh(model, mesh, owner); });
    }

    static HaylenResult getMaterialEntry(void* self, HaylenHandle model, uint32_t material, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "getMaterial", {}}, [&] { *result = static_cast<Models3DProvider*>(self)->getMaterial(model, material, owner); });
    }

    static HaylenResult findMaterialEntry(void* self, HaylenHandle model, HaylenString name, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "findMaterial", {}}, [&] { *result = static_cast<Models3DProvider*>(self)->findMaterial(model, haylen::core::ContractValues::fromC(name)); });
    }

    static HaylenResult instantiateEntry(void* self, HaylenHandle model, uint64_t tree, uint64_t parent, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "instantiate", {}}, [&] { *result = static_cast<Models3DProvider*>(self)->instantiate(model, tree, parent); });
    }

    static HaylenResult getInstanceEntry(void* self, HaylenHandle model, HaylenInstance* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "getInstance", {}}, [&] { *result = static_cast<Models3DProvider*>(self)->getInstance(model); });
    }

    static HaylenResult fromInstanceEntry(void* self, HaylenInstance instance, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "fromInstance", {}}, [&] { *result = static_cast<Models3DProvider*>(self)->fromInstance(instance, owner); });
    }

    static HaylenResult releaseEntry(void* self, HaylenHandle model, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Models3DClient::kName, "release", {}}, [&] { static_cast<Models3DProvider*>(self)->release(model); });
    }

    [[nodiscard]] static const HaylenGraphics3DModels3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DModels3DTable table{.create = &Models3DProvider::createEntry, .decode = &Models3DProvider::decodeEntry, .describe = &Models3DProvider::describeEntry, .getMesh = &Models3DProvider::getMeshEntry, .getMaterial = &Models3DProvider::getMaterialEntry, .findMaterial = &Models3DProvider::findMaterialEntry, .instantiate = &Models3DProvider::instantiateEntry, .getInstance = &Models3DProvider::getInstanceEntry, .fromInstance = &Models3DProvider::fromInstanceEntry, .release = &Models3DProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
