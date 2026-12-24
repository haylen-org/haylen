// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `64cbe6886efd5f018e9ac36b2dd9dfa2bc66c8baddeb9f2996756e6350f81e4c`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/FilesClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.Files`, whose object fills the table of the contract with the functions of the class.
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    // Releases the callbacks and the objects that the structs of a chain hand over, for a call that is refused before the provider runs, which a provider that reads such structs overrides.
    virtual void releaseChain(const HaylenStruct* /*next*/) noexcept {}

    virtual void read(std::string_view path, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void write(std::string_view path, std::span<const std::byte> bytes, const FilesClient::WriteOptions& options, HaylenCallback answer) = 0;
    virtual void remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) = 0;
    virtual void list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) = 0;

  protected:
    FilesProvider() = default;

  private:
    static HaylenResult readEntry(void* self, HaylenString path, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FilesClient::kName, "read", {}}, [&] { static_cast<FilesProvider*>(self)->read(haylen::core::ContractValues::fromC(path), owner, answer); });
    }

    static HaylenResult writeEntry(void* self, HaylenString path, HaylenBytes bytes, const HaylenStorageFilesWriteOptions* options, HaylenCallback answer, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FilesClient::kName, "write", {{options == nullptr ? nullptr : &options->header, HAYLEN_STORAGE_FILES_WRITE_OPTIONS_TYPE, "haylen.storage.Files.WriteOptions"}}}, [&] {
            haylen::core::ContractArguments::check([&] {
                haylen::core::ContractChain::requireKnown(options->header.next, static_cast<FilesProvider*>(self)->getKnownChains(), FilesClient::kName, "write");
            }, [&]() noexcept {
                haylen::core::ContractArguments::release(answer);
                static_cast<FilesProvider*>(self)->releaseChain(options->header.next);
            });
            static_cast<FilesProvider*>(self)->write(haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(bytes), FilesClient::WriteOptions::fromC(*options), answer);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenString path, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FilesClient::kName, "remove", {}}, [&] { static_cast<FilesProvider*>(self)->remove(haylen::core::ContractValues::fromC(path), owner, answer); });
    }

    static HaylenResult listEntry(void* self, HaylenString folder, HaylenOwner owner, HaylenCallback answer, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FilesClient::kName, "list", {}}, [&] { static_cast<FilesProvider*>(self)->list(haylen::core::ContractValues::fromC(folder), owner, answer); });
    }

    [[nodiscard]] static const HaylenStorageFilesTable& getTable() noexcept {
        static constexpr HaylenStorageFilesTable table{.read = &FilesProvider::readEntry, .write = &FilesProvider::writeEntry, .remove = &FilesProvider::removeEntry, .list = &FilesProvider::listEntry};
        return table;
    }
};

} // namespace haylen::storage
