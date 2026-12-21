// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `db00bac2e0ee16ef08e3726529ae068b7f8af97ffbfb9d381477a42f0c150390`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// The base of an implementation of `haylen.io.Package`, whose object fills the table of the contract with the functions of the class.
class PackageProvider {
  public:
    virtual ~PackageProvider() = default;

    PackageProvider(const PackageProvider&) = delete;
    PackageProvider& operator=(const PackageProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PackageClient getClient() noexcept {
        return PackageClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void list(std::string_view directory, HaylenSink files) = 0;
    [[nodiscard]] virtual bool exists(std::string_view path) = 0;
    [[nodiscard]] virtual std::uint64_t getSize(std::string_view path) = 0;
    [[nodiscard]] virtual PackageReaderClient open(std::string_view path) = 0;
    virtual void release() noexcept = 0;

  protected:
    PackageProvider() = default;

  private:
    static HaylenResult listEntry(void* self, HaylenString directory, HaylenSink files, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { static_cast<PackageProvider*>(self)->list(core::ContractValues::fromC(directory), files); });
    }

    static HaylenResult existsEntry(void* self, HaylenString path, bool* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = static_cast<PackageProvider*>(self)->exists(core::ContractValues::fromC(path)); });
    }

    static HaylenResult getSizeEntry(void* self, HaylenString path, uint64_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = static_cast<PackageProvider*>(self)->getSize(core::ContractValues::fromC(path)); });
    }

    static HaylenResult openEntry(void* self, HaylenString path, HaylenObject* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, [&] { *result = static_cast<PackageProvider*>(self)->open(core::ContractValues::fromC(path)).getObject(); });
    }

    static void releaseEntry(void* self) noexcept {
        core::ContractGuard::call([&]() noexcept { static_cast<PackageProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenIoPackageTable& getTable() noexcept {
        static constexpr HaylenIoPackageTable table{.list = &PackageProvider::listEntry, .exists = &PackageProvider::existsEntry, .getSize = &PackageProvider::getSizeEntry, .open = &PackageProvider::openEntry, .release = &PackageProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::io
