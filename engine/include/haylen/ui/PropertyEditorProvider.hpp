// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `966d05ff0675402b8fc126e4b1e26f04a7721bee9e1075f71f31ce786bc4963a`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/ui/PropertyEditorClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.PropertyEditor`, whose object fills the table of the contract with the functions of the class.
class PropertyEditorProvider {
  public:
    virtual ~PropertyEditorProvider() = default;

    PropertyEditorProvider(const PropertyEditorProvider&) = delete;
    PropertyEditorProvider& operator=(const PropertyEditorProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PropertyEditorClient getClient() noexcept {
        return PropertyEditorClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PropertyEditorProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PropertyEditorProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool accepts(const PropertyEditorClient::Field& field, const haylen::core::Variant& value) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& show(const PropertyEditorClient::Field& field, const haylen::core::Variant& value) = 0;
    [[nodiscard]] virtual const haylen::core::Variant& read(const PropertyEditorClient::Field& field, const haylen::core::Variant& current, std::string_view changed, const haylen::core::Variant& value) = 0;

  protected:
    PropertyEditorProvider() = default;

  private:
    static HaylenResult acceptsEntry(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant value, bool* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PropertyEditorClient::kName, "accepts", {{field == nullptr ? nullptr : &field->header, HAYLEN_UI_PROPERTY_EDITOR_FIELD_TYPE, "haylen.ui.PropertyEditor.Field"}}}, [&] {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<PropertyEditorProvider*>(self)->getKnownChains(), PropertyEditorClient::kName, "accepts");
            *result = static_cast<PropertyEditorProvider*>(self)->accepts(PropertyEditorClient::Field::fromC(*field), haylen::core::ContractValues::fromC(value));
        });
        // clang-format on
    }

    static HaylenResult showEntry(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant value, HaylenVariant* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PropertyEditorClient::kName, "show", {{field == nullptr ? nullptr : &field->header, HAYLEN_UI_PROPERTY_EDITOR_FIELD_TYPE, "haylen.ui.PropertyEditor.Field"}}}, [&] {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<PropertyEditorProvider*>(self)->getKnownChains(), PropertyEditorClient::kName, "show");
            *result = haylen::core::ContractValues::toC(static_cast<PropertyEditorProvider*>(self)->show(PropertyEditorClient::Field::fromC(*field), haylen::core::ContractValues::fromC(value)));
        });
        // clang-format on
    }

    static HaylenResult readEntry(void* self, const HaylenUiPropertyEditorField* field, HaylenVariant current, HaylenString changed, HaylenVariant value, HaylenVariant* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PropertyEditorClient::kName, "read", {{field == nullptr ? nullptr : &field->header, HAYLEN_UI_PROPERTY_EDITOR_FIELD_TYPE, "haylen.ui.PropertyEditor.Field"}}}, [&] {
            haylen::core::ContractChain::requireKnown(field->header.next, static_cast<PropertyEditorProvider*>(self)->getKnownChains(), PropertyEditorClient::kName, "read");
            *result = haylen::core::ContractValues::toC(static_cast<PropertyEditorProvider*>(self)->read(PropertyEditorClient::Field::fromC(*field), haylen::core::ContractValues::fromC(current), haylen::core::ContractValues::fromC(changed), haylen::core::ContractValues::fromC(value)));
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenUiPropertyEditorTable& getTable() noexcept {
        static constexpr HaylenUiPropertyEditorTable table{.accepts = &PropertyEditorProvider::acceptsEntry, .show = &PropertyEditorProvider::showEntry, .read = &PropertyEditorProvider::readEntry};
        return table;
    }
};

} // namespace haylen::ui
