// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `2903dfc96ab89e173ae3066034967a1041802906f961b71ae62d4052c0093449`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/gltf/ExtensionReader3DClient.hpp"
#include "haylen/3d/gltf/Extensions3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::gltf {

// The base of an implementation of `haylen.gltf.Extensions3D`, whose object fills the table of the contract with the functions of the class.
class Extensions3DProvider {
  public:
    virtual ~Extensions3DProvider() = default;

    Extensions3DProvider(const Extensions3DProvider&) = delete;
    Extensions3DProvider& operator=(const Extensions3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] Extensions3DClient getClient() noexcept {
        return Extensions3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static Extensions3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<Extensions3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] Extensions3DClient getInner() const noexcept {
        return Extensions3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, ExtensionReader3DClient reader, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle extension) = 0;

  protected:
    Extensions3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject reader, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Extensions3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWholeOrNone<ExtensionReader3DClient>(reader, Extensions3DClient::kName, "add", "reader");
            haylen::core::ContractArguments::requireOwner(owner, Extensions3DClient::kName, "add", "owner");
            *result = static_cast<Extensions3DProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ExtensionReader3DClient(reader), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle extension, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, Extensions3DClient::kName, "remove", {}}, [&] { static_cast<Extensions3DProvider*>(self)->remove(extension); });
    }

    [[nodiscard]] static const HaylenGltfExtensions3DTable& getTable() noexcept {
        static constexpr HaylenGltfExtensions3DTable table{.add = &Extensions3DProvider::addEntry, .remove = &Extensions3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::gltf
