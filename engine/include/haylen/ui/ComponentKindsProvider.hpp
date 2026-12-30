// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `e6dec6711f8db5404a528343587de31cfaac11ebd1dfc72732fc9c9ac590dd4c`.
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
#include "haylen/ui/ComponentControlClient.hpp"
#include "haylen/ui/ComponentKindClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.ComponentKinds`, whose object fills the table of the contract with the functions of the class.
class ComponentKindsProvider {
  public:
    virtual ~ComponentKindsProvider() = default;

    ComponentKindsProvider(const ComponentKindsProvider&) = delete;
    ComponentKindsProvider& operator=(const ComponentKindsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] ComponentKindsClient getClient() noexcept {
        return ComponentKindsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static ComponentKindsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<ComponentKindsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] ComponentKindsClient getInner() const noexcept {
        return ComponentKindsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view kind, const ComponentKindsClient::Description& description, ComponentKindClient component, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle component) = 0;
    virtual void emit(HaylenInstance node, std::string_view event, const haylen::core::Variant& value) {
        if (inner.table != nullptr) {
            getInner().emit(node, event, value);
            return;
        }
    }
    virtual void listKinds(HaylenSink kinds) {
        if (inner.table != nullptr) {
            getInner().listKinds(kinds);
            return;
        }
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The service lists no kinds.");
    }

  protected:
    ComponentKindsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString kind, const HaylenUiComponentKindsDescription* description, HaylenObject component, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindsClient::kName, "add", {{description == nullptr ? nullptr : &description->header, HAYLEN_UI_COMPONENT_KINDS_DESCRIPTION_TYPE, "haylen.ui.ComponentKinds.Description"}}}, [&] {
            haylen::core::ContractChain::requireKnown(description->header.next, static_cast<ComponentKindsProvider*>(self)->getKnownChains(), ComponentKindsClient::kName, "add");
            haylen::core::ContractArguments::requireWholeOrNone<ComponentControlClient>(description->control, ComponentKindsClient::kName, "add", "description.control");
            haylen::core::ContractArguments::requireWhole<ComponentKindClient>(component, ComponentKindsClient::kName, "add", "component");
            haylen::core::ContractArguments::requireOwner(owner, ComponentKindsClient::kName, "add", "owner");
            *result = static_cast<ComponentKindsProvider*>(self)->add(haylen::core::ContractValues::fromC(kind), ComponentKindsClient::Description::fromC(*description), ComponentKindClient(component), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle component, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindsClient::kName, "remove", {}}, [&] { static_cast<ComponentKindsProvider*>(self)->remove(component); });
    }

    static HaylenResult emitEntry(void* self, HaylenInstance node, HaylenString event, HaylenVariant value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindsClient::kName, "emit", {}}, [&] { static_cast<ComponentKindsProvider*>(self)->emit(node, haylen::core::ContractValues::fromC(event), haylen::core::ContractValues::fromC(value)); });
    }

    static HaylenResult listKindsEntry(void* self, HaylenSink kinds, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, ComponentKindsClient::kName, "listKinds", {}}, [&] { static_cast<ComponentKindsProvider*>(self)->listKinds(kinds); });
    }

    [[nodiscard]] static const HaylenUiComponentKindsTable& getTable() noexcept {
        static constexpr HaylenUiComponentKindsTable table{.add = &ComponentKindsProvider::addEntry, .remove = &ComponentKindsProvider::removeEntry, .emit = &ComponentKindsProvider::emitEntry, .listKinds = &ComponentKindsProvider::listKindsEntry};
        return table;
    }
};

} // namespace haylen::ui
