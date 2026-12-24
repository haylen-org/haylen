// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `12e950cedd628adfe811d7b23a03b97c2ada5b6d0e579d32f70d597308381254`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewClient.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.NativeViewContent`, which calls the table of its provider. The content of one native view that a `haylen.platform.NativeViewMaker` made, which the platform drives on the frame thread and lets go once with `release`, after which no call reaches it.
class NativeViewContentClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.NativeViewContent";

    NativeViewContentClient() = default;
    explicit NativeViewContentClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewContentTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->release == nullptr) {
            return "the function \"release\"";
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getWindow() const noexcept {
        if (table->getWindow == nullptr) {
            return 0;
        }
        return table->getWindow(self);
    }

    [[nodiscard]] std::string_view getAccessible() const noexcept {
        if (table->getAccessible == nullptr) {
            return {};
        }
        return haylen::core::ContractValues::fromC(table->getAccessible(self));
    }

    void setParams(std::string_view params) const {
        if (table->setParams == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The content takes no parameters once it is made.");
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setParams(self, haylen::core::ContractValues::toC(params), failure.getError());
        failure.check(code, kName, "setParams");
    }

    void setVisible(bool visible) const noexcept {
        if (table->setVisible == nullptr) {
            return;
        }
        table->setVisible(self, visible);
    }

    void pointer(const NativeViewClient::Pointer& pointer) const {
        if (table->pointer == nullptr) {
            return;
        }
        const HaylenPlatformNativeViewPointer pointerValue = NativeViewClient::Pointer::toC(pointer);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pointer(self, &pointerValue, failure.getError());
        failure.check(code, kName, "pointer");
    }

    void key(const NativeViewClient::Key& key) const {
        if (table->key == nullptr) {
            return;
        }
        const HaylenPlatformNativeViewKey keyValue = NativeViewClient::Key::toC(key);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->key(self, &keyValue, failure.getError());
        failure.check(code, kName, "key");
    }

    void text(std::string_view text) const noexcept {
        if (table->text == nullptr) {
            return;
        }
        table->text(self, haylen::core::ContractValues::toC(text));
    }

    void focus(NativeViewClient::FocusEntry entry) const noexcept {
        if (table->focus == nullptr) {
            return;
        }
        table->focus(self, static_cast<std::uint32_t>(entry));
    }

    void release() const noexcept {
        if (table->release == nullptr) {
            return;
        }
        table->release(self);
    }

  private:
    const HaylenPlatformNativeViewContentTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
