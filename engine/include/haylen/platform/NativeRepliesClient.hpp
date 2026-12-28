// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e05fa36fc9f015410a94837840c57ae6565ae96fbe322fc9b1e410c49c76a010`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.NativeReplies`, which calls the table of its provider. What the native parts of plugins answer the engine, which the runtime of every platform hands over from any thread: the results of calls, their events and the ends of screens. Results and events that arrive while no app runs are dropped, besides the events that engine parts keep for the next app, and the end of a screen waits for the next app. The plugin of the runtime provides it.
class NativeRepliesClient final {
  public:
    // The answer to a call or the end of a screen.
    struct Reply {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_REPLIES_REPLY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeReplies.Reply";

        std::uint64_t id{};
        bool ok{};
        std::string_view value{};
        std::span<const HaylenBytes> buffers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeRepliesReply toC(const Reply& value) noexcept {
            HaylenPlatformNativeRepliesReply result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.ok = value.ok;
            result.value = haylen::core::ContractValues::toC(value.value);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            return result;
        }
        [[nodiscard]] static Reply fromC(const HaylenPlatformNativeRepliesReply& value) noexcept {
            Reply result;
            result.id = value.id;
            result.ok = value.ok;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An event of a plugin for the app.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_REPLIES_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeReplies.Event";

        std::string_view name{};
        std::string_view payload{};
        std::span<const HaylenBytes> buffers{};
        bool retain{};
        bool batched{};
        bool keep{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeRepliesEvent toC(const Event& value) noexcept {
            HaylenPlatformNativeRepliesEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.payload = haylen::core::ContractValues::toC(value.payload);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.retain = value.retain;
            result.batched = value.batched;
            result.keep = value.keep;
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformNativeRepliesEvent& value) noexcept {
            Event result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.payload = haylen::core::ContractValues::fromC(value.payload);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.retain = value.retain;
            result.batched = value.batched;
            result.keep = value.keep;
            result.next = value.header.next;
            return result;
        }
    };

    // The end of a screen that the platform kept across the end of the process.
    struct Restored {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_REPLIES_RESTORED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeReplies.Restored";

        std::string_view plugin{};
        std::string_view screen{};
        std::string_view state{};
        bool ok{};
        std::string_view value{};
        std::span<const HaylenBytes> buffers{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeRepliesRestored toC(const Restored& value) noexcept {
            HaylenPlatformNativeRepliesRestored result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.screen = haylen::core::ContractValues::toC(value.screen);
            result.state = haylen::core::ContractValues::toC(value.state);
            result.ok = value.ok;
            result.value = haylen::core::ContractValues::toC(value.value);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            return result;
        }
        [[nodiscard]] static Restored fromC(const HaylenPlatformNativeRepliesRestored& value) noexcept {
            Restored result;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.screen = haylen::core::ContractValues::fromC(value.screen);
            result.state = haylen::core::ContractValues::fromC(value.state);
            result.ok = value.ok;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeReplies";

    NativeRepliesClient() = default;
    explicit NativeRepliesClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeRepliesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void resolve(const NativeRepliesClient::Reply& reply) const {
        const HaylenPlatformNativeRepliesReply replyValue = NativeRepliesClient::Reply::toC(reply);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->resolve(self, &replyValue, failure.getError());
        failure.check(code, kName, "resolve");
    }

    void emit(const NativeRepliesClient::Event& event) const {
        const HaylenPlatformNativeRepliesEvent eventValue = NativeRepliesClient::Event::toC(event);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->emit(self, &eventValue, failure.getError());
        failure.check(code, kName, "emit");
    }

    void finishScreen(const NativeRepliesClient::Reply& reply) const {
        const HaylenPlatformNativeRepliesReply replyValue = NativeRepliesClient::Reply::toC(reply);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->finishScreen(self, &replyValue, failure.getError());
        failure.check(code, kName, "finishScreen");
    }

    void restoreScreen(const NativeRepliesClient::Restored& restored) const {
        const HaylenPlatformNativeRepliesRestored restoredValue = NativeRepliesClient::Restored::toC(restored);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restoreScreen(self, &restoredValue, failure.getError());
        failure.check(code, kName, "restoreScreen");
    }

    [[nodiscard]] std::uint64_t addListener(std::string_view event) const {
        uint64_t result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->addListener(self, haylen::core::ContractValues::toC(event), &result, failure.getError());
        failure.check(code, kName, "addListener");
        return result;
    }

    void removeListener(std::uint64_t listener) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeListener(self, listener, failure.getError());
        failure.check(code, kName, "removeListener");
    }

  private:
    const HaylenPlatformNativeRepliesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
