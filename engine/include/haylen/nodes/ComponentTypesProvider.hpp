// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `4500628b25ed887b284c40129bb0a8e104239d0e4074395a37dd4c78a5aee6b7`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/nodes/ComponentTypeClient.hpp"
#include "haylen/nodes/ComponentTypesClient.hpp"

namespace haylen::nodes {

// The base of an implementation of `haylen.nodes.ComponentTypes`, whose object fills the table of the contract with the functions of the class.
class ComponentTypesProvider {
  public:
    virtual ~ComponentTypesProvider() = default;

    ComponentTypesProvider(const ComponentTypesProvider&) = delete;
    ComponentTypesProvider& operator=(const ComponentTypesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ComponentTypesClient getClient() noexcept {
        return ComponentTypesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ComponentTypesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ComponentTypesProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle component) = 0;

  protected:
    ComponentTypesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString name, const HaylenNodesComponentTypesDescription* description, HaylenObject component, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE, "haylen.nodes.ComponentTypes.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<ComponentTypesProvider*>(self)->getKnownChains(), ComponentTypesClient::kName, "add");
            *result = static_cast<ComponentTypesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ComponentTypesClient::Description::fromC(*description), ComponentTypeClient(component), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle component, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "remove", {}}, [&] { static_cast<ComponentTypesProvider*>(self)->remove(component); });
    }

    [[nodiscard]] static const HaylenNodesComponentTypesTable& getTable() noexcept {
        static constexpr HaylenNodesComponentTypesTable table{.add = &ComponentTypesProvider::addEntry, .remove = &ComponentTypesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::nodes
