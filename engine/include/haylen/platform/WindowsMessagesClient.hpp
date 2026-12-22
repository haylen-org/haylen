// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `ec31b3f53d398b9200ab01bf527e19356a117aba55e1a376bda6ce34ffac917b`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/platform/WindowsMessageHookClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.WindowsMessages`, which calls the table of its provider. The hooks that see the messages that the message queue of the window of the app receives on Windows before the window procedure does, such as the messages of a tray icon, of a hot key or of a device that a plugin registers, and that may keep a message from the window. The hooks see each message in the order that they were added, and the messages that Windows sends to the window procedure directly never reach them.
class WindowsMessagesClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.WindowsMessages";
    static constexpr std::string_view kAbsent = "This platform is not Windows, so it has no messages of Windows.";

    WindowsMessagesClient() = default;
    explicit WindowsMessagesClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformWindowsMessagesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(WindowsMessageHookClient hook, HaylenOwner owner) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, hook.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle hook) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, hook, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPlatformWindowsMessagesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
