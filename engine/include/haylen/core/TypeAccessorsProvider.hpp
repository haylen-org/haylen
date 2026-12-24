// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `7c7ad78f9057e942064113c762220cfe8bf6b874472173aec77a1a76b2283098`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/TypeAccessorsClient.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// The base of an implementation of `haylen.core.TypeAccessors`, whose object fills the table of the contract with the functions of the class.
class TypeAccessorsProvider {
  public:
    virtual ~TypeAccessorsProvider() = default;

    TypeAccessorsProvider(const TypeAccessorsProvider&) = delete;
    TypeAccessorsProvider& operator=(const TypeAccessorsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] TypeAccessorsClient getClient() noexcept {
        return TypeAccessorsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static TypeAccessorsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<TypeAccessorsProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual const core::Variant& read(HaylenInstance target, std::uint32_t property) = 0;
    virtual void write(HaylenInstance target, std::uint32_t property, const core::Variant& value) = 0;
    [[nodiscard]] virtual const core::Variant& invoke(HaylenInstance target, std::uint32_t method, std::span<const HaylenVariant> arguments) = 0;
    [[nodiscard]] virtual bool isValid(HaylenInstance target) noexcept = 0;

  protected:
    TypeAccessorsProvider() = default;

  private:
    static HaylenResult readEntry(void* self, HaylenInstance target, uint32_t property, HaylenVariant* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypeAccessorsClient::kName, "read", {}}, [&] { *result = core::ContractValues::toCallVariant(static_cast<TypeAccessorsProvider*>(self)->read(target, property)); });
    }

    static HaylenResult writeEntry(void* self, HaylenInstance target, uint32_t property, HaylenVariant value, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypeAccessorsClient::kName, "write", {}}, [&] { static_cast<TypeAccessorsProvider*>(self)->write(target, property, core::ContractValues::fromCallVariant(value)); });
    }

    static HaylenResult invokeEntry(void* self, HaylenInstance target, uint32_t method, const HaylenVariant* arguments, size_t argumentsCount, HaylenVariant* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, TypeAccessorsClient::kName, "invoke", {}}, [&] { *result = core::ContractValues::toCallVariant(static_cast<TypeAccessorsProvider*>(self)->invoke(target, method, argumentsCount == 0 ? std::span<const HaylenVariant>() : std::span<const HaylenVariant>(arguments, argumentsCount))); });
    }

    static bool isValidEntry(void* self, HaylenInstance target) noexcept {
        return core::ContractGuard::call({core::ContractChecks::Thread::Frame, TypeAccessorsClient::kName, "isValid", {}}, [&]() noexcept { return static_cast<TypeAccessorsProvider*>(self)->isValid(target); });
    }

    [[nodiscard]] static const HaylenCoreTypeAccessorsTable& getTable() noexcept {
        static constexpr HaylenCoreTypeAccessorsTable table{.read = &TypeAccessorsProvider::readEntry, .write = &TypeAccessorsProvider::writeEntry, .invoke = &TypeAccessorsProvider::invokeEntry, .isValid = &TypeAccessorsProvider::isValidEntry};
        return table;
    }
};

} // namespace haylen::core
