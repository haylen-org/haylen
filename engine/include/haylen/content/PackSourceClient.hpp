// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `7476ca29f901e3ca441cec78a25d69eee8fa95fc914b342f41f773a31d702fbe`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::content {

// The client of the interface `haylen.content.PackSource`, which calls the table of its provider. Delivers packs, the content that a store installs apart from the app, such as an expansion that a store delivers on request. When the app loads an asset of a pack that the device lacks, the content manager asks each source in turn before it downloads from the content server. The registry lets the source go once with `release`, and no call reaches it after that.
class PackSourceClient final {
  public:
    // What a source reports about the pack it delivers.
    enum class EventKind : std::uint32_t {
        Progress,
        Delivered,
        Absent,
        Failed,
    };

    // What a source reports about the pack it delivers.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_PACK_SOURCE_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.PackSource.Event";

        PackSourceClient::EventKind kind{};
        std::uint64_t receivedBytes{};
        std::uint64_t totalBytes{};
        std::string_view folder{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentPackSourceEvent toC(const Event& value) noexcept {
            HaylenContentPackSourceEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.receivedBytes = value.receivedBytes;
            result.totalBytes = value.totalBytes;
            result.folder = haylen::core::ContractValues::toC(value.folder);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenContentPackSourceEvent& value) noexcept {
            Event result;
            result.kind = static_cast<PackSourceClient::EventKind>(value.kind);
            result.receivedBytes = value.receivedBytes;
            result.totalBytes = value.totalBytes;
            result.folder = haylen::core::ContractValues::fromC(value.folder);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.content.PackSource";

    PackSourceClient() = default;
    explicit PackSourceClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentPackSourceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->acquire == nullptr) {
            return "the function \"acquire\"";
        }
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    void acquire(std::string_view pack, HaylenCallback events) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->acquire(self, haylen::core::ContractValues::toC(pack), events, failure.getError());
        failure.check(code, kName, "acquire");
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenContentPackSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::PackSourceClient::EventKind> : EnumTable<haylen::content::PackSourceClient::EventKind> {
    static constexpr std::array<Entry, 4> kNames{{{"progress", Value::Progress}, {"delivered", Value::Delivered}, {"absent", Value::Absent}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
