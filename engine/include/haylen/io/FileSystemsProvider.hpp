// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `fbabedda7b6c5bc5c358312136da90043655d5daf011d1025fd29ce550bd7ec9`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual HaylenHandle add(std::string_view scheme, PackageClient fileSystem, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle fileSystem) = 0;

  protected:
    FileSystemsProvider() = default;

  private:
    static HaylenResult addEntry(void* self, HaylenString scheme, HaylenObject fileSystem, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FileSystemsClient::kName, "add", {}}, [&] { *result = static_cast<FileSystemsProvider*>(self)->add(haylen::core::ContractValues::fromC(scheme), PackageClient(fileSystem), owner); });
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
