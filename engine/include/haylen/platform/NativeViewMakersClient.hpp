// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `bb2c2769e93fe5af0410884cd13b7f8057a7a84cd482391a1f766380665a3ce0`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewMakerClient.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.NativeViewMakers`, which calls the table of its provider. The makers of the native views of plugins that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which the platforms that show the views of engine parts ask for the view of a `nativeView` node. A view of a plugin holds one maker at a time.
class NativeViewMakersClient final {
  public:
    static constexpr std::string_view kName = "haylen.platform.NativeViewMakers";
    static constexpr std::string_view kAbsent = "This platform makes no native views of engine parts, so a maker that a plugin adds never makes a view.";

    NativeViewMakersClient() = default;
    explicit NativeViewMakersClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewMakersTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(std::string_view plugin, std::string_view view, NativeViewMakerClient maker, HaylenOwner owner) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(plugin), haylen::core::ContractValues::toC(view), maker.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle maker) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, maker, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenPlatformNativeViewMakersTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
