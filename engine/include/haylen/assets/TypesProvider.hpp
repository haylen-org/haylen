// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `b6967596f892423f5b5d363ad2acf2388c0d9a8cbaf9301c0ec7073065719c8e`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/assets/ConverterClient.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/assets/TypesClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::assets {

// The base of an implementation of `haylen.assets.Types`, whose object fills the table of the contract with the functions of the class.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(TypeClient type, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle replace(TypeClient type, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle addExtensions(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner) = 0;
    [[nodiscard]] virtual HaylenHandle addConverter(std::string_view type, std::span<const HaylenString> extensions, ConverterClient converter, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle type) = 0;

  protected:
    TypesProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TypesClient::kName, "add", {}}, [&] { *result = static_cast<TypesProvider*>(self)->add(TypeClient(type), owner); });
    }

    static HaylenResult replaceEntry(void* self, HaylenObject type, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TypesClient::kName, "replace", {}}, [&] { *result = static_cast<TypesProvider*>(self)->replace(TypeClient(type), owner); });
    }

    static HaylenResult addExtensionsEntry(void* self, HaylenString type, const HaylenString* extensions, size_t extensionsCount, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TypesClient::kName, "addExtensions", {}}, [&] { *result = static_cast<TypesProvider*>(self)->addExtensions(haylen::core::ContractValues::fromC(type), extensionsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(extensions, extensionsCount), owner); });
    }

    static HaylenResult addConverterEntry(void* self, HaylenString type, const HaylenString* extensions, size_t extensionsCount, HaylenObject converter, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TypesClient::kName, "addConverter", {}}, [&] { *result = static_cast<TypesProvider*>(self)->addConverter(haylen::core::ContractValues::fromC(type), extensionsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(extensions, extensionsCount), ConverterClient(converter), owner); });
    }

    static HaylenResult removeEntry(void* self, HaylenHandle type, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, TypesClient::kName, "remove", {}}, [&] { static_cast<TypesProvider*>(self)->remove(type); });
    }

    [[nodiscard]] static const HaylenAssetsTypesTable& getTable() noexcept {
        static constexpr HaylenAssetsTypesTable table{.add = &TypesProvider::addEntry, .replace = &TypesProvider::replaceEntry, .addExtensions = &TypesProvider::addExtensionsEntry, .addConverter = &TypesProvider::addConverterEntry, .remove = &TypesProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::assets
