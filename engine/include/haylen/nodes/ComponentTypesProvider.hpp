// The command "haylen engine contract" generates this file from `engine/contract/nodes.json`, and the digest of the rest of the file is `491213e863aefdedb65c7ea2b1628026eea0ac2b271cec5d5c0ebab010ef5406`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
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

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ComponentTypesClient getInner() const noexcept {
        return ComponentTypesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, const ComponentTypesClient::Description& description, ComponentTypeClient component, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle component) = 0;
    virtual void emit(std::uint64_t tree, std::uint64_t node, std::string_view type, std::string_view event, const haylen::core::Variant& value) = 0;
    virtual void getEvents(std::string_view type, HaylenSink events) = 0;
    virtual void listTypes(HaylenSink types) {
        if (inner.table != nullptr) {
            getInner().listTypes(types);
            return;
        }
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The service lists no component types.");
    }

  protected:
    ComponentTypesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, const HaylenNodesComponentTypesDescription* description, HaylenObject component, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_NODES_COMPONENT_TYPES_DESCRIPTION_TYPE, "haylen.nodes.ComponentTypes.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<ComponentTypesProvider*>(self)->getKnownChains(), ComponentTypesClient::kName, "add");
            haylen::core::ContractArguments::requireWhole<ComponentTypeClient>(component, ComponentTypesClient::kName, "add", "component");
            haylen::core::ContractArguments::requireOwner(owner, ComponentTypesClient::kName, "add", "owner");
            *result = static_cast<ComponentTypesProvider*>(self)->add(haylen::core::ContractValues::fromC(name), ComponentTypesClient::Description::fromC(*description), ComponentTypeClient(component), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle component, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "remove", {}}, [&] { static_cast<ComponentTypesProvider*>(self)->remove(component); });
    }

    static HaylenResult emitEntry(void* self, uint64_t tree, uint64_t node, HaylenString type, HaylenString event, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "emit", {}}, [&] { static_cast<ComponentTypesProvider*>(self)->emit(tree, node, haylen::core::ContractValues::fromC(type), haylen::core::ContractValues::fromC(event), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult getEventsEntry(void* self, HaylenString type, HaylenSink events, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "getEvents", {}}, [&] { static_cast<ComponentTypesProvider*>(self)->getEvents(haylen::core::ContractValues::fromC(type), events); });
    }

    static HaylenResult listTypesEntry(void* self, HaylenSink types, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentTypesClient::kName, "listTypes", {}}, [&] { static_cast<ComponentTypesProvider*>(self)->listTypes(types); });
    }

    [[nodiscard]] static const HaylenNodesComponentTypesTable& getTable() noexcept {
        static constexpr HaylenNodesComponentTypesTable table{.add = &ComponentTypesProvider::addEntry, .remove = &ComponentTypesProvider::removeEntry, .emit = &ComponentTypesProvider::emitEntry, .getEvents = &ComponentTypesProvider::getEventsEntry, .listTypes = &ComponentTypesProvider::listTypesEntry};
        return table;
    }
};

} // namespace haylen::nodes
