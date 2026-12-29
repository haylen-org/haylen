// The command "haylen engine contract" generates this file from `engine/contract/animation.json`, and the digest of the rest of the file is `fff9bfb4583f7f774032e29c5a93e81cd9bd235311e2e81b2a6787707599ca76`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/BlendNodeClient.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::animation {

// The base of an implementation of `haylen.animation.BlendNodes`, whose object fills the table of the contract with the functions of the class.
class BlendNodesProvider {
  public:
    virtual ~BlendNodesProvider() = default;

    BlendNodesProvider(const BlendNodesProvider&) = delete;
    BlendNodesProvider& operator=(const BlendNodesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BlendNodesClient getClient() noexcept {
        return BlendNodesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BlendNodesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BlendNodesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] BlendNodesClient getInner() const noexcept {
        return BlendNodesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, BlendNodeClient node, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle node) = 0;
    [[nodiscard]] virtual BlendNodeClient find(std::string_view name) = 0;

  protected:
    BlendNodesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject node, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BlendNodesClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<BlendNodeClient>(node, BlendNodesClient::kName, "add", "node");
            haylen::core::ContractArguments::requireOwner(owner, BlendNodesClient::kName, "add", "owner");
            *result = static_cast<BlendNodesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), BlendNodeClient(node), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle node, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BlendNodesClient::kName, "remove", {}}, [&] { static_cast<BlendNodesProvider*>(self)->remove(node); });
    }

    static HaylenResult findEntry(void* self, HaylenString name, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BlendNodesClient::kName, "find", {}}, [&] { *result = static_cast<BlendNodesProvider*>(self)->find(haylen::core::ContractValues::fromC(name)).getObject(); });
    }

    [[nodiscard]] static const HaylenAnimationBlendNodesTable& getTable() noexcept {
        static constexpr HaylenAnimationBlendNodesTable table{.add = &BlendNodesProvider::addEntry, .remove = &BlendNodesProvider::removeEntry, .find = &BlendNodesProvider::findEntry};
        return table;
    }
};

} // namespace haylen::animation
