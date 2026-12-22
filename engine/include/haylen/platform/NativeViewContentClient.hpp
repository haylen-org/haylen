// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `3aafdd20d6634658c34cc02dab114ec41af4f7dc7baae25813d2c5bf2a89a75d`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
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

    [[nodiscard]] std::uint64_t getWindow() const noexcept {
        return table->getWindow(self);
    }

    [[nodiscard]] std::string_view getAccessible() const noexcept {
        return haylen::core::ContractValues::fromC(table->getAccessible(self));
    }

    void setParams(std::string_view params) const noexcept {
        table->setParams(self, haylen::core::ContractValues::toC(params));
    }

    void setVisible(bool visible) const noexcept {
        table->setVisible(self, visible);
    }

    void pointer(const NativeViewClient::Pointer& pointer) const {
        const HaylenPlatformNativeViewPointer pointerValue = NativeViewClient::Pointer::toC(pointer);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->pointer(self, &pointerValue, failure.getError());
        failure.check(code, kName, "pointer");
    }

    void key(const NativeViewClient::Key& key) const {
        const HaylenPlatformNativeViewKey keyValue = NativeViewClient::Key::toC(key);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->key(self, &keyValue, failure.getError());
        failure.check(code, kName, "key");
    }

    void text(std::string_view text) const noexcept {
        table->text(self, haylen::core::ContractValues::toC(text));
    }

    void focus(NativeViewClient::FocusEntry entry) const noexcept {
        table->focus(self, static_cast<std::uint32_t>(entry));
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformNativeViewContentTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
