// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `08d9e25f10d3305161f049a1d609e2287c4fc75eb39a137dcaa2f8417510f983`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/FilesClient.hpp"
#include "haylen/io/PackageClient.hpp"
#include "haylen/io/PackageReaderClient.hpp"

namespace haylen::io {

// The base of an implementation of `haylen.io.Files`, whose object fills the table of the contract with the functions of the class.
class FilesProvider {
  public:
    virtual ~FilesProvider() = default;

    FilesProvider(const FilesProvider&) = delete;
    FilesProvider& operator=(const FilesProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FilesClient getClient() noexcept {
        return FilesClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FilesProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FilesProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FilesClient getInner() const noexcept {
        return FilesClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual bool exists(std::string_view path) = 0;
    [[nodiscard]] virtual std::uint64_t getSize(std::string_view path) = 0;
    [[nodiscard]] virtual PackageReaderClient open(std::string_view path) = 0;
    virtual void list(std::string_view folder, HaylenSink files) = 0;
    [[nodiscard]] virtual PackageClient getPackage() = 0;

  protected:
    FilesProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult existsEntry(void* self, HaylenString path, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FilesProvider*>(self)->exists(haylen::core::ContractValues::fromC(path)); });
    }

    static HaylenResult getSizeEntry(void* self, HaylenString path, uint64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FilesProvider*>(self)->getSize(haylen::core::ContractValues::fromC(path)); });
    }

    static HaylenResult openEntry(void* self, HaylenString path, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FilesProvider*>(self)->open(haylen::core::ContractValues::fromC(path)).getObject(); });
    }

    static HaylenResult listEntry(void* self, HaylenString folder, HaylenSink files, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<FilesProvider*>(self)->list(haylen::core::ContractValues::fromC(folder), files); });
    }

    static HaylenResult getPackageEntry(void* self, HaylenObject* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { *result = static_cast<FilesProvider*>(self)->getPackage().getObject(); });
    }

    [[nodiscard]] static const HaylenIoFilesTable& getTable() noexcept {
        static constexpr HaylenIoFilesTable table{.exists = &FilesProvider::existsEntry, .getSize = &FilesProvider::getSizeEntry, .open = &FilesProvider::openEntry, .list = &FilesProvider::listEntry, .getPackage = &FilesProvider::getPackageEntry};
        return table;
    }
};

} // namespace haylen::io
