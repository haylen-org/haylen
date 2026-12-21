// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9e7ae8d9732f26bc9b1afe5f8e9e42127c119fe5fb13225f7824a50fc3f36261`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.NativeView`, which calls the table of its provider. One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that.
class NativeViewClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.NativeView";

    NativeViewClient() = default;
    explicit NativeViewClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void update(const NativeViewsClient::Frame& frame) const {
        const HaylenPlatformNativeViewsFrame frameValue = NativeViewsClient::Frame::toC(frame);
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->update(self, &frameValue, failure.getError());
        failure.check(code, kName, "update");
    }

    void setParams(std::string_view params) const noexcept {
        table->setParams(self, core::ContractValues::toC(params));
    }

    void focus() const noexcept {
        table->focus(self);
    }

    void release() const noexcept {
        table->release(self);
    }

  private:
    const HaylenPlatformNativeViewTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
