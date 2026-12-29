// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `b828ed891c8e1bd8b10f2338c43165fbe5485b42c1fd8fc81f66f80b6ab9023a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/BehaviorOperation3DClient.hpp"
#include "haylen/3d/graphics/BehaviorOperations3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.BehaviorOperations3D`, whose object fills the table of the contract with the functions of the class.
class BehaviorOperations3DProvider {
  public:
    virtual ~BehaviorOperations3DProvider() = default;

    BehaviorOperations3DProvider(const BehaviorOperations3DProvider&) = delete;
    BehaviorOperations3DProvider& operator=(const BehaviorOperations3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BehaviorOperations3DClient getClient() noexcept {
        return BehaviorOperations3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BehaviorOperations3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BehaviorOperations3DProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BehaviorOperations3DClient getInner() const noexcept {
        return BehaviorOperations3DClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view extension, std::string_view name, BehaviorOperation3DClient operation, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle operation) = 0;

  protected:
    BehaviorOperations3DProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString extension, HaylenString name, HaylenObject operation, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorOperations3DClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<BehaviorOperation3DClient>(operation, BehaviorOperations3DClient::kName, "add", "operation");
            haylen::core::ContractArguments::requireOwner(owner, BehaviorOperations3DClient::kName, "add", "owner");
            *result = static_cast<BehaviorOperations3DProvider*>(self)->add(haylen::core::ContractValues::fromC(extension), haylen::core::ContractValues::fromC(name), BehaviorOperation3DClient(operation), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle operation, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorOperations3DClient::kName, "remove", {}}, [&] { static_cast<BehaviorOperations3DProvider*>(self)->remove(operation); });
    }

    [[nodiscard]] static const HaylenGraphics3DBehaviorOperations3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DBehaviorOperations3DTable table{.add = &BehaviorOperations3DProvider::addEntry, .remove = &BehaviorOperations3DProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
