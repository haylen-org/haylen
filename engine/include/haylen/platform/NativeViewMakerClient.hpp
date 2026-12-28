// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `9e9a3c4c47d8bd06b7f747ba42ad36616d8fae04a100b7b3a672bb3d2f49de03`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/platform/NativeViewContentClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"

namespace haylen::platform {

// The client of the interface `haylen.platform.NativeViewMaker`, which calls the table of its provider. The maker of one native view of a plugin, which a plugin adds to `haylen.platform.NativeViewMakers` and which makes the content of every node that names its plugin and its view.
class NativeViewMakerClient final {
  public:
    // The view that a node asks a maker for.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_NATIVE_VIEW_MAKER_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.NativeViewMaker.Request";

        std::uint64_t id{};
        std::string_view params{};
        NativeViewsClient::Mode mode{};
        NativeViewsClient::Interaction interaction{};
        bool focusable{};
        std::uint64_t parent{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformNativeViewMakerRequest toC(const Request& value) noexcept {
            HaylenPlatformNativeViewMakerRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.params = haylen::core::ContractValues::toC(value.params);
            result.mode = static_cast<std::uint32_t>(value.mode);
            result.interaction = static_cast<std::uint32_t>(value.interaction);
            result.focusable = value.focusable;
            result.parent = value.parent;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenPlatformNativeViewMakerRequest& value) noexcept {
            Request result;
            result.id = value.id;
            result.params = haylen::core::ContractValues::fromC(value.params);
            result.mode = static_cast<NativeViewsClient::Mode>(value.mode);
            result.interaction = static_cast<NativeViewsClient::Interaction>(value.interaction);
            result.focusable = value.focusable;
            result.parent = value.parent;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.NativeViewMaker";

    NativeViewMakerClient() = default;
    explicit NativeViewMakerClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformNativeViewMakerTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->make == nullptr) {
            return "the function \"make\"";
        }
        return {};
    }

    [[nodiscard]] NativeViewContentClient make(const NativeViewMakerClient::Request& request, HaylenCallback events) const {
        const HaylenPlatformNativeViewMakerRequest requestValue = NativeViewMakerClient::Request::toC(request);
        HaylenObject result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->make(self, &requestValue, events, &result, failure.getError());
        failure.check(code, kName, "make");
        failure.requireWhole<NativeViewContentClient>(result, kName, "make");
        return NativeViewContentClient(result);
    }

  private:
    const HaylenPlatformNativeViewMakerTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
