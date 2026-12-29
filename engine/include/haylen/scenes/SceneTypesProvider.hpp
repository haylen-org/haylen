// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `36fa213dd6a3a1a6f74d69f4299f0cf125643113b1702b87f7cb4b34fd8a7c11`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/scenes/SceneTypeClient.hpp"
#include "haylen/scenes/SceneTypesClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.SceneTypes`, whose object fills the table of the contract with the functions of the class.
class SceneTypesProvider {
  public:
    virtual ~SceneTypesProvider() = default;

    SceneTypesProvider(const SceneTypesProvider&) = delete;
    SceneTypesProvider& operator=(const SceneTypesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] SceneTypesClient getClient() noexcept {
        return SceneTypesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static SceneTypesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<SceneTypesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] SceneTypesClient getInner() const noexcept {
        return SceneTypesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, SceneTypeClient type, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle type) = 0;

  protected:
    SceneTypesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<SceneTypeClient>(type, SceneTypesClient::kName, "add", "type");
            haylen::core::ContractArguments::requireOwner(owner, SceneTypesClient::kName, "add", "owner");
            *result = static_cast<SceneTypesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), SceneTypeClient(type), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle type, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, SceneTypesClient::kName, "remove", {}}, [&] { static_cast<SceneTypesProvider*>(self)->remove(type); });
    }

    [[nodiscard]] static const HaylenScenesSceneTypesTable& getTable() noexcept {
        static constexpr HaylenScenesSceneTypesTable table{.add = &SceneTypesProvider::addEntry, .remove = &SceneTypesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::scenes
