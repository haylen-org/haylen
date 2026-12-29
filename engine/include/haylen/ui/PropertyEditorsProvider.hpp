// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `77625c8b001f0f702c75cd86609c4aeb93b0bceb1f8747ba461c2f47bec7f2e5`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"
#include "haylen/ui/PropertyEditorsClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.PropertyEditors`, whose object fills the table of the contract with the functions of the class.
class PropertyEditorsProvider {
  public:
    virtual ~PropertyEditorsProvider() = default;

    PropertyEditorsProvider(const PropertyEditorsProvider&) = delete;
    PropertyEditorsProvider& operator=(const PropertyEditorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PropertyEditorsClient getClient() noexcept {
        return PropertyEditorsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PropertyEditorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PropertyEditorsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] PropertyEditorsClient getInner() const noexcept {
        return PropertyEditorsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(const PropertyEditorsClient::Match& match, const haylen::core::Variant& cell, PropertyEditorClient editor, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle editor) = 0;

  protected:
    PropertyEditorsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, const HaylenUiPropertyEditorsMatch* match, HaylenVariant cell, HaylenObject editor, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PropertyEditorsClient::kName, "add", {{match == nullptr ? nullptr : &match->header, HAYLEN_UI_PROPERTY_EDITORS_MATCH_TYPE, "haylen.ui.PropertyEditors.Match"}}}, [&] {
            haylen::core::ContractChain::requireKnown(match->header.next, static_cast<PropertyEditorsProvider*>(self)->getKnownChains(), PropertyEditorsClient::kName, "add");
            haylen::core::ContractArguments::requireWhole<PropertyEditorClient>(editor, PropertyEditorsClient::kName, "add", "editor");
            haylen::core::ContractArguments::requireOwner(owner, PropertyEditorsClient::kName, "add", "owner");
            *result = static_cast<PropertyEditorsProvider*>(self)->add(PropertyEditorsClient::Match::fromC(*match), haylen::core::ContractValues::fromC(cell), PropertyEditorClient(editor), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle editor, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PropertyEditorsClient::kName, "remove", {}}, [&] { static_cast<PropertyEditorsProvider*>(self)->remove(editor); });
    }

    [[nodiscard]] static const HaylenUiPropertyEditorsTable& getTable() noexcept {
        static constexpr HaylenUiPropertyEditorsTable table{.add = &PropertyEditorsProvider::addEntry, .remove = &PropertyEditorsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
