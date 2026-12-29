#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Failure.hpp"
#include "haylen/core/FailureSource.hpp"

namespace haylen::content {

// A failure of protected content, named by a code so callers can tell a damaged install from a missing key, a network that is down or a rejected update, with what else is known about it. Messages and details name files the app knows, manifests, packs and IDs, and never keys or decrypted bytes.
class Error final : public std::runtime_error, public core::FailureSource {
  public:
    enum class Code {
        UnsupportedFormat,
        UnsupportedVersion,
        CorruptHeader,
        CorruptIndex,
        CorruptChunk,
        CorruptCatalog,
        CorruptManifest,
        InvalidOffset,
        ChunkAuthenticationFailed,
        ChunkHashMismatch,
        CatalogAuthenticationFailed,
        ManifestSignatureInvalid,
        ManifestIncompatible,
        ManifestRollbackRejected,
        UnknownKeyId,
        KeyUnavailable,
        MissingChunk,
        MissingShard,
        MissingManifest,
        ModuleBytecodeIncompatible,
        Offline,
        Timeout,
        Cancelled,
        NetworkFailed,
        TlsFailed,
        RangeUnsupported,
        UnexpectedHttpStatus,
        UpdateInterrupted,
        DiskFull,
        PermissionDenied,
        CacheCorrupt,
        StoreAssetUnavailable,
    };

    // What else is known about a failure. Every field is empty when it does not apply. The path is the path of the file in the package that the app reads, the IDs are the hexadecimal IDs of the manifest, the pack, the plain content, the stored record and the content key involved, the platform is the content profile of the app, and the source code is the code that a source of packs gave its failure, such as `notOwned`.
    struct Details {
        std::optional<int> httpStatus{};
        std::optional<std::uint64_t> requiredBytes{};
        std::optional<std::uint64_t> availableBytes{};
        std::string platformMessage{};
        std::string path{};
        std::string manifestId{};
        std::string packId{};
        std::string contentId{};
        std::string storedId{};
        std::string keyId{};
        std::string platform{};
        std::string sourceCode{};

        // Whether the share of storage that the system or the browser gives the app ran out instead of the room of the device.
        bool overQuota = false;
    };

    Error(Code errorCode, const std::string& message);
    Error(Code errorCode, const std::string& message, Details errorDetails);

    [[nodiscard]] Code getCode() const noexcept {
        return code;
    }
    [[nodiscard]] const Details& getDetails() const noexcept {
        return details;
    }

    // The layers that a failure passes through add what they know, such as the file that a reader reads or the pack of a record.
    [[nodiscard]] Details& getDetails() noexcept {
        return details;
    }

    // Whether trying again may succeed without a new build of the app, such as when a network comes back or a server recovers. A damaged install, a missing key or a rejected manifest stays as it is.
    [[nodiscard]] bool isRetryable() const noexcept;

    // The failure with the name of the code, whose data holds `retryable` and every detail that is known under its name, such as `httpStatus`.
    [[nodiscard]] core::Failure getFailure() const override;

    // The name of a code as Lua and events read it, such as `offline`.
    [[nodiscard]] static std::string_view getCodeName(Code value) noexcept;

  private:
    Code code;
    Details details;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::Error::Code> : EnumTable<haylen::content::Error::Code> {
    static constexpr std::array<Entry, 32> kNames{{
        {"unsupportedFormat", Value::UnsupportedFormat}, {"unsupportedVersion", Value::UnsupportedVersion}, {"corruptHeader", Value::CorruptHeader}, {"corruptIndex", Value::CorruptIndex}, {"corruptChunk", Value::CorruptChunk}, {"corruptCatalog", Value::CorruptCatalog}, {"corruptManifest", Value::CorruptManifest}, {"invalidOffset", Value::InvalidOffset}, {"chunkAuthenticationFailed", Value::ChunkAuthenticationFailed}, {"chunkHashMismatch", Value::ChunkHashMismatch}, {"catalogAuthenticationFailed", Value::CatalogAuthenticationFailed}, {"manifestSignatureInvalid", Value::ManifestSignatureInvalid}, {"manifestIncompatible", Value::ManifestIncompatible}, {"manifestRollbackRejected", Value::ManifestRollbackRejected}, {"unknownKeyId", Value::UnknownKeyId}, {"keyUnavailable", Value::KeyUnavailable}, {"missingChunk", Value::MissingChunk}, {"missingShard", Value::MissingShard}, {"missingManifest", Value::MissingManifest}, {"moduleBytecodeIncompatible", Value::ModuleBytecodeIncompatible}, {"offline", Value::Offline}, {"timeout", Value::Timeout}, {"cancelled", Value::Cancelled}, {"networkFailed", Value::NetworkFailed}, {"tlsFailed", Value::TlsFailed}, {"rangeUnsupported", Value::RangeUnsupported}, {"unexpectedHttpStatus", Value::UnexpectedHttpStatus}, {"updateInterrupted", Value::UpdateInterrupted}, {"diskFull", Value::DiskFull}, {"permissionDenied", Value::PermissionDenied}, {"cacheCorrupt", Value::CacheCorrupt}, {"storeAssetUnavailable", Value::StoreAssetUnavailable},
    }};
};

} // namespace haylen::core
