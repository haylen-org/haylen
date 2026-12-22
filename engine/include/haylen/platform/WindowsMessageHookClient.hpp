// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `389129999267e777acac8995a01ee084d32b38fb4525c46060465ee570228510`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.WindowsMessageHook`, which calls the table of its provider. A hook that a plugin adds to `haylen.platform.WindowsMessages`, which sees each message of the queue of the window of the app on Windows.
class WindowsMessageHookClient final {
  public:
    // A message of the queue, as the `MSG` of Windows holds it.
    struct Message {
        std::uint64_t window{};
        std::uint32_t message{};
        std::uint64_t wParam{};
        std::int64_t lParam{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformWindowsMessageHookMessage toC(const Message& value) noexcept {
            HaylenPlatformWindowsMessageHookMessage result{};
            result.header.type = HAYLEN_PLATFORM_WINDOWS_MESSAGE_HOOK_MESSAGE_TYPE;
            result.header.next = value.next;
            result.window = value.window;
            result.message = value.message;
            result.wParam = value.wParam;
            result.lParam = value.lParam;
            return result;
        }
        [[nodiscard]] static Message fromC(const HaylenPlatformWindowsMessageHookMessage& value) noexcept {
            Message result;
            result.window = value.window;
            result.message = value.message;
            result.wParam = value.wParam;
            result.lParam = value.lParam;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.WindowsMessageHook";

    WindowsMessageHookClient() = default;
    explicit WindowsMessageHookClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWindowsMessageHookTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool message(const WindowsMessageHookClient::Message& message) const {
        const HaylenPlatformWindowsMessageHookMessage messageValue = WindowsMessageHookClient::Message::toC(message);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->message(self, &messageValue, &result, failure.getError());
        failure.check(code, kName, "message");
        return result;
    }

  private:
    const HaylenPlatformWindowsMessageHookTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
