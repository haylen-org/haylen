// The command "haylen engine contract" generates this file from `engine/contract/content.json`, and the digest of the rest of the file is `e216c7849ab098057c11602cb1f49bf5d52cfae81f14dd58f6188480f970d06b`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenContent.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::content {

// The client of the service `haylen.content.Downloads`, which calls the table of its provider. The content that the app downloads: whether an asset is on the device, the assets to bring before a level needs them, and the updates of the content, such as for a screen of a plugin that shows the downloads.
class DownloadsClient final {
  public:
    // What the content manager does.
    enum class Status : std::uint32_t {
        Idle,
        Checking,
        Downloading,
        Ready,
        Failed,
    };

    // What the content manager does now.
    struct State {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_DOWNLOADS_STATE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.Downloads.State";

        DownloadsClient::Status status{};
        std::uint64_t generation{};
        std::uint64_t receivedBytes{};
        std::uint64_t totalBytes{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentDownloadsState toC(const State& value) noexcept {
            HaylenContentDownloadsState result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.status = static_cast<std::uint32_t>(value.status);
            result.generation = value.generation;
            result.receivedBytes = value.receivedBytes;
            result.totalBytes = value.totalBytes;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static State fromC(const HaylenContentDownloadsState& value) noexcept {
            State result;
            result.status = static_cast<DownloadsClient::Status>(value.status);
            result.generation = value.generation;
            result.receivedBytes = value.receivedBytes;
            result.totalBytes = value.totalBytes;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The end of a download.
    struct Finished {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_DOWNLOADS_FINISHED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.Downloads.Finished";

        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentDownloadsFinished toC(const Finished& value) noexcept {
            HaylenContentDownloadsFinished result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Finished fromC(const HaylenContentDownloadsFinished& value) noexcept {
            Finished result;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // The answer of a check of the channel.
    struct Checked {
        static constexpr std::uint64_t kType = HAYLEN_CONTENT_DOWNLOADS_CHECKED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.content.Downloads.Checked";

        bool available{};
        std::uint64_t generation{};
        std::uint64_t downloadBytes{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenContentDownloadsChecked toC(const Checked& value) noexcept {
            HaylenContentDownloadsChecked result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.available = value.available;
            result.generation = value.generation;
            result.downloadBytes = value.downloadBytes;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Checked fromC(const HaylenContentDownloadsChecked& value) noexcept {
            Checked result;
            result.available = value.available;
            result.generation = value.generation;
            result.downloadBytes = value.downloadBytes;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.content.Downloads";

    DownloadsClient() = default;
    explicit DownloadsClient(HaylenObject object) noexcept : table(static_cast<const HaylenContentDownloadsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] DownloadsClient::State getState() const {
        HaylenContentDownloadsState result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getState(self, &result, failure.getError());
        failure.check(code, kName, "getState");
        return DownloadsClient::State::fromC(result);
    }

    [[nodiscard]] bool isLocal(std::string_view path) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isLocal(self, haylen::core::ContractValues::toC(path), &result, failure.getError());
        failure.check(code, kName, "isLocal");
        return result;
    }

    [[nodiscard]] bool isGroupLocal(std::string_view group) const {
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->isGroupLocal(self, haylen::core::ContractValues::toC(group), &result, failure.getError());
        failure.check(code, kName, "isGroupLocal");
        return result;
    }

    void prefetch(std::span<const HaylenString> paths, HaylenOwner owner, HaylenCallback finished) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prefetch(self, paths.data(), paths.size(), owner, finished, failure.getError());
        failure.check(code, kName, "prefetch");
    }

    void check(HaylenOwner owner, HaylenCallback checked) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->check(self, owner, checked, failure.getError());
        failure.check(code, kName, "check");
    }

    void download(HaylenOwner owner, HaylenCallback finished) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->download(self, owner, finished, failure.getError());
        failure.check(code, kName, "download");
    }

    void apply() const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->apply(self, failure.getError());
        failure.check(code, kName, "apply");
    }

    void cancel() const noexcept {
        table->cancel(self);
    }

  private:
    const HaylenContentDownloadsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::content

namespace haylen::core {

template <> struct EnumNames<haylen::content::DownloadsClient::Status> : EnumTable<haylen::content::DownloadsClient::Status> {
    static constexpr std::array<Entry, 5> kNames{{{"idle", Value::Idle}, {"checking", Value::Checking}, {"downloading", Value::Downloading}, {"ready", Value::Ready}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
