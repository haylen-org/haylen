// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `f7ddfbf2eebc3f83e87f56020005b42daabc5a4b209d9feb8a9abe178f454eb9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/MountsClient.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::io {

// The base of an implementation of `haylen.io.Mounts`, whose object fills the table of the contract with the functions of the class.
class MountsProvider {
  public:
    virtual ~MountsProvider() = default;

    MountsProvider(const MountsProvider&) = delete;
    MountsProvider& operator=(const MountsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] MountsClient getClient() noexcept {
        return MountsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static MountsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<MountsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] MountsClient getInner() const noexcept {
        return MountsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view name, PackageClient package, HaylenOwner owner) = 0;
    virtual HaylenHandle addPath(std::string_view path, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle mount) = 0;

  protected:
    MountsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString name, HaylenObject package, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MountsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PackageClient>(package, MountsClient::kName, "add", "package");
            haylen::core::ContractArguments::requireOwner(owner, MountsClient::kName, "add", "owner");
            *result = static_cast<MountsProvider*>(self)->add(haylen::core::ContractValues::fromC(name), PackageClient(package), owner);
        });
        // clang-format on
    }

    static HaylenResult addPathEntry(void* self, HaylenString path, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MountsClient::kName, "addPath", {}}, [&] {
            haylen::core::ContractArguments::requireOwner(owner, MountsClient::kName, "addPath", "owner");
            *result = static_cast<MountsProvider*>(self)->addPath(haylen::core::ContractValues::fromC(path), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle mount, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, MountsClient::kName, "remove", {}}, [&] { static_cast<MountsProvider*>(self)->remove(mount); });
    }

    [[nodiscard]] static const HaylenIoMountsTable& getTable() noexcept {
        static constexpr HaylenIoMountsTable table{.add = &MountsProvider::addEntry, .addPath = &MountsProvider::addPathEntry, .remove = &MountsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::io
