// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `052d62f49220803fc495f3f45adb860e7cc85b3dfcc344bb99c32b6864c8bde9`.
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

// The client of the service `haylen.platform.Bridge`, which calls the table of its provider. The calls to the methods of plugins, their screens and their events, for code that is no script, such as a language runtime or a plugin that builds on the native part of another one. A plugin answers through `haylen.platform.BridgeHandlers` or a native part of its platform, and sends its events through `haylen.platform.NativeReplies`.
class BridgeClient final {
  public:
    // A call to a method of a plugin.
    struct Call {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_BRIDGE_CALL_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Bridge.Call";

        std::string_view method{};
        std::string_view params{};
        std::span<const HaylenBytes> buffers{};
        double timeout{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBridgeCall toC(const Call& value) noexcept {
            HaylenPlatformBridgeCall result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.method = haylen::core::ContractValues::toC(value.method);
            result.params = haylen::core::ContractValues::toC(value.params);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.timeout = value.timeout;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Call fromC(const HaylenPlatformBridgeCall& value) noexcept {
            Call result;
            result.method = haylen::core::ContractValues::fromC(value.method);
            result.params = haylen::core::ContractValues::fromC(value.params);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.timeout = value.timeout;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // A screen of a plugin that shows over the app until it ends with one result, such as a paywall or a sign-in flow.
    struct Screen {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_BRIDGE_SCREEN_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Bridge.Screen";

        std::string_view plugin{};
        std::string_view screen{};
        std::string_view params{};
        std::span<const HaylenBytes> buffers{};
        std::string_view state{};
        bool translucent{};
        double timeout{};
        HaylenOwner owner{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBridgeScreen toC(const Screen& value) noexcept {
            HaylenPlatformBridgeScreen result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.screen = haylen::core::ContractValues::toC(value.screen);
            result.params = haylen::core::ContractValues::toC(value.params);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.state = haylen::core::ContractValues::toC(value.state);
            result.translucent = value.translucent;
            result.timeout = value.timeout;
            result.owner = value.owner;
            return result;
        }
        [[nodiscard]] static Screen fromC(const HaylenPlatformBridgeScreen& value) noexcept {
            Screen result;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.screen = haylen::core::ContractValues::fromC(value.screen);
            result.params = haylen::core::ContractValues::fromC(value.params);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.state = haylen::core::ContractValues::fromC(value.state);
            result.translucent = value.translucent;
            result.timeout = value.timeout;
            result.owner = value.owner;
            result.next = value.header.next;
            return result;
        }
    };

    // How a call or a screen ended, valid while the callback runs.
    struct Answer {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_BRIDGE_ANSWER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Bridge.Answer";

        bool ok{};
        std::string_view value{};
        std::span<const HaylenBytes> buffers{};
        std::span<varn_dataview* const> views{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBridgeAnswer toC(const Answer& value) noexcept {
            HaylenPlatformBridgeAnswer result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.ok = value.ok;
            result.value = haylen::core::ContractValues::toC(value.value);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.views = value.views.data();
            result.viewsCount = value.views.size();
            return result;
        }
        [[nodiscard]] static Answer fromC(const HaylenPlatformBridgeAnswer& value) noexcept {
            Answer result;
            result.ok = value.ok;
            result.value = haylen::core::ContractValues::fromC(value.value);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.views = value.viewsCount == 0 ? std::span<varn_dataview* const>() : std::span<varn_dataview* const>(value.views, value.viewsCount);
            result.next = value.header.next;
            return result;
        }
    };

    // An event of a plugin, valid while the listener runs.
    struct Event {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_BRIDGE_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Bridge.Event";

        std::string_view payload{};
        std::span<const HaylenBytes> buffers{};
        std::span<varn_dataview* const> views{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformBridgeEvent toC(const Event& value) noexcept {
            HaylenPlatformBridgeEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.payload = haylen::core::ContractValues::toC(value.payload);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.views = value.views.data();
            result.viewsCount = value.views.size();
            return result;
        }
        [[nodiscard]] static Event fromC(const HaylenPlatformBridgeEvent& value) noexcept {
            Event result;
            result.payload = haylen::core::ContractValues::fromC(value.payload);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.views = value.viewsCount == 0 ? std::span<varn_dataview* const>() : std::span<varn_dataview* const>(value.views, value.viewsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Bridge";

    BridgeClient() = default;
    explicit BridgeClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformBridgeTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle call(const BridgeClient::Call& call, HaylenCallback answer) const {
        const HaylenPlatformBridgeCall callValue = BridgeClient::Call::toC(call);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->call(self, &callValue, answer, &result, failure.getError());
        failure.check(code, kName, "call");
        return result;
    }

    [[nodiscard]] HaylenHandle openScreen(const BridgeClient::Screen& screen, HaylenCallback answer) const {
        const HaylenPlatformBridgeScreen screenValue = BridgeClient::Screen::toC(screen);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->openScreen(self, &screenValue, answer, &result, failure.getError());
        failure.check(code, kName, "openScreen");
        return result;
    }

    void cancel(HaylenHandle call) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, call, failure.getError());
        failure.check(code, kName, "cancel");
    }

    HaylenHandle listen(std::string_view event, HaylenCallback listener, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listen(self, haylen::core::ContractValues::toC(event), listener, owner, &result, failure.getError());
        failure.check(code, kName, "listen");
        return result;
    }

    void removeListener(HaylenHandle listener) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->removeListener(self, listener, failure.getError());
        failure.check(code, kName, "removeListener");
    }

  private:
    const HaylenPlatformBridgeTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
