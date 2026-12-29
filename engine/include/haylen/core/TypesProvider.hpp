// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `9fb58a3a182378665bc2100e6b353d36b5c17e3ba366aa5d138f4b712746cffe`.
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
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.Types`, whose object fills the table of the contract with the functions of the class.
class TypesProvider {
  public:
    virtual ~TypesProvider() = default;

    TypesProvider(const TypesProvider&) = delete;
    TypesProvider& operator=(const TypesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TypesClient getClient() noexcept {
        return TypesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TypesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TypesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] TypesClient getInner() const noexcept {
        return TypesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t add(const TypesClient::Definition& definition, TypeAccessorsClient accessors) = 0;
    [[nodiscard]] virtual std::uint32_t find(std::string_view name) = 0;
    [[nodiscard]] virtual TypesClient::Description describe(std::uint32_t type) = 0;
    [[nodiscard]] virtual std::uint32_t findProperty(std::uint32_t type, std::string_view name) = 0;
    [[nodiscard]] virtual std::uint32_t findMethod(std::uint32_t type, std::string_view name) = 0;
    [[nodiscard]] virtual const core::Variant& read(HaylenInstance target, std::uint32_t property) = 0;
    virtual void write(HaylenInstance target, std::uint32_t property, const core::Variant& value) = 0;
    [[nodiscard]] virtual const core::Variant& invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) = 0;

  protected:
    TypesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, const HaylenCoreTypesDefinition* definition, HaylenObject accessors, uint32_t* result, HaylenError* error) noexcept {
        // clang-format off
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "add", {{definition == nullptr ? nullptr : &definition->header, HAYLEN_CORE_TYPES_DEFINITION_TYPE, "haylen.core.Types.Definition"}}}, [&] {
            core::ContractChain::requireKnown(definition->header.next, static_cast<TypesProvider*>(self)->getKnownChains(), TypesClient::kName, "add");
            core::ContractArguments::require(accessors, TypesClient::kName, "add", "accessors");
            *result = static_cast<TypesProvider*>(self)->add(TypesClient::Definition::fromC(*definition), TypeAccessorsClient(accessors));
        });
        // clang-format on
    }

    static HaylenResult findEntry(void* self, HaylenString name, uint32_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "find", {}}, [&] { *result = static_cast<TypesProvider*>(self)->find(core::ContractValues::fromC(name)); });
    }

    static HaylenResult describeEntry(void* self, uint32_t type, HaylenCoreTypesDescription* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "describe", {}}, [&] { *result = TypesClient::Description::toC(static_cast<TypesProvider*>(self)->describe(type)); });
    }

    static HaylenResult findPropertyEntry(void* self, uint32_t type, HaylenString name, uint32_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "findProperty", {}}, [&] { *result = static_cast<TypesProvider*>(self)->findProperty(type, core::ContractValues::fromC(name)); });
    }

    static HaylenResult findMethodEntry(void* self, uint32_t type, HaylenString name, uint32_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "findMethod", {}}, [&] { *result = static_cast<TypesProvider*>(self)->findMethod(type, core::ContractValues::fromC(name)); });
    }

    static HaylenResult readEntry(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "read", {}}, [&] { *result = core::ContractValues::toCallVariant(static_cast<TypesProvider*>(self)->read(target, property)); });
    }

    static HaylenResult writeEntry(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "write", {}}, [&] { static_cast<TypesProvider*>(self)->write(target, property, core::ContractValues::fromCallVariant(value)); });
    }

    static HaylenResult invokeEntry(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypesClient::kName, "invoke", {}}, [&] { *result = core::ContractValues::toCallVariant(static_cast<TypesProvider*>(self)->invoke(target, method, argumentsCount == 0 ? std::span<const HaylenVariant>() : std::span<const HaylenVariant>(arguments, argumentsCount))); });
    }

    [[nodiscard]] static const HaylenCoreTypesTable& getTable() noexcept {
        static constexpr HaylenCoreTypesTable table{.add = &TypesProvider::addEntry, .find = &TypesProvider::findEntry, .describe = &TypesProvider::describeEntry, .findProperty = &TypesProvider::findPropertyEntry, .findMethod = &TypesProvider::findMethodEntry, .read = &TypesProvider::readEntry, .write = &TypesProvider::writeEntry, .invoke = &TypesProvider::invokeEntry};
        return table;
    }
};

} // namespace haylen::core
