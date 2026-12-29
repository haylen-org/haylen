// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `1756a382f91246be9d16ad74f0c1fd65efa4733b0086c33f385fbaae2be24305`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/io/FileSystemsClient.hpp"
#include "haylen/io/PackageClient.hpp"

namespace haylen::io {

// The base of an implementation of `haylen.io.FileSystems`, whose object fills the table of the contract with the functions of the class.
class FileSystemsProvider {
  public:
    virtual ~FileSystemsProvider() = default;

    FileSystemsProvider(const FileSystemsProvider&) = delete;
    FileSystemsProvider& operator=(const FileSystemsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FileSystemsClient getClient() noexcept {
        return FileSystemsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FileSystemsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FileSystemsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FileSystemsClient getInner() const noexcept {
        return FileSystemsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view scheme, std::string_view name, PackageClient fileSystem, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle fileSystem) = 0;

  protected:
    FileSystemsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString scheme, HaylenString name, HaylenObject fileSystem, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FileSystemsClient::kName, "add", {}}, [&] {
            haylen::core::ContractArguments::requireWhole<PackageClient>(fileSystem, FileSystemsClient::kName, "add", "fileSystem");
            haylen::core::ContractArguments::requireOwner(owner, FileSystemsClient::kName, "add", "owner");
            *result = static_cast<FileSystemsProvider*>(self)->add(haylen::core::ContractValues::fromC(scheme), haylen::core::ContractValues::fromC(name), PackageClient(fileSystem), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle fileSystem, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FileSystemsClient::kName, "remove", {}}, [&] { static_cast<FileSystemsProvider*>(self)->remove(fileSystem); });
    }

    [[nodiscard]] static const HaylenIoFileSystemsTable& getTable() noexcept {
        static constexpr HaylenIoFileSystemsTable table{.add = &FileSystemsProvider::addEntry, .remove = &FileSystemsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::io
