// The command "haylen engine contract" generates this file from `engine/contract/storage.json`, and the digest of the rest of the file is `f1c19f1cf827a980703f54a146a1bcc07b69668d2d4aefed8bc09dcb5625190d`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenStorage.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::storage {

// The client of the service `haylen.storage.FileCodec`, which calls the table of its provider. How the bytes of the files of the app reach the disk, such as a plugin that encrypts the saves. The storage encodes every file that it writes and decodes every file that it reads, the slots, the preferences and the resume state among them, while the files of an app group and those that a script writes through the module `fs` stay as they are. No plugin of the engine provides it, and the storage then writes the bytes as they are. An app that starts to use a codec finds the files of before, so `decode` returns bytes that it did not write as they came.
class FileCodecClient final {
  public:
    // A part of the bytes that a codec answers.
    struct Chunk {
        static constexpr std::uint64_t kType = HAYLEN_STORAGE_FILE_CODEC_CHUNK_TYPE;
        static constexpr std::string_view kTypeName = "haylen.storage.FileCodec.Chunk";

        std::span<const std::byte> bytes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenStorageFileCodecChunk toC(const Chunk& value) noexcept {
            HaylenStorageFileCodecChunk result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.bytes = haylen::core::ContractValues::toC(value.bytes);
            return result;
        }
        [[nodiscard]] static Chunk fromC(const HaylenStorageFileCodecChunk& value) noexcept {
            Chunk result;
            result.bytes = haylen::core::ContractValues::fromC(value.bytes);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.storage.FileCodec";
    static constexpr std::string_view kAbsent = "No plugin of the app encodes the files of the storage.";

    FileCodecClient() = default;
    explicit FileCodecClient(HaylenObject object) noexcept : table(static_cast<const HaylenStorageFileCodecTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void encode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->encode(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(bytes), output, failure.getError());
        failure.check(code, kName, "encode");
    }

    void decode(std::string_view path, std::span<const std::byte> bytes, HaylenSink output) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(bytes), output, failure.getError());
        failure.check(code, kName, "decode");
    }

  private:
    const HaylenStorageFileCodecTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::storage
