// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `d2534019332b70b96322f1edd92a28b7652c1670fb05f2891c3ebd7f8dab0004`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/storage/FileCodecClient.hpp"

namespace haylen::storage {

// The base of an implementation of `haylen.storage.FileCodec`, whose object fills the table of the contract with the functions of the class.
class FileCodecProvider {
  public:
    virtual ~FileCodecProvider() = default;

    FileCodecProvider(const FileCodecProvider&) = delete;
    FileCodecProvider& operator=(const FileCodecProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FileCodecClient getClient() noexcept {
        return FileCodecClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FileCodecProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FileCodecProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FileCodecClient getInner() const noexcept {
        return FileCodecClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void encode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) = 0;
    virtual void decode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) = 0;

  protected:
    FileCodecProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult encodeEntry(void* self, HaylenString path, HaylenBytes bytes, HaylenSink output, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<FileCodecProvider*>(self)->encode(haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(bytes), output); });
    }

    static HaylenResult decodeEntry(void* self, HaylenString path, HaylenBytes bytes, HaylenSink output, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, [&] { static_cast<FileCodecProvider*>(self)->decode(haylen::core::ContractValues::fromC(path), haylen::core::ContractValues::fromC(bytes), output); });
    }

    [[nodiscard]] static const HaylenStorageFileCodecTable& getTable() noexcept {
        static constexpr HaylenStorageFileCodecTable table{.encode = &FileCodecProvider::encodeEntry, .decode = &FileCodecProvider::decodeEntry};
        return table;
    }
};

} // namespace haylen::storage
