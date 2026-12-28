// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `53d24b20ee46386bbecf0830c39ab118cafd13d86531f726420514bfef53a27f`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.Screens`, which calls the table of its provider. The screens of plugins in the language of the platform, such as a paywall, a sign-in flow or a payment page, which show over the app until they end with one result through `haylen.platform.NativeReplies`. A runtime provides it where its platform shows such screens, and the engine ends every screen of a platform without it with the code `noHandler`.
class ScreensClient final {
  public:
    // The screen of a plugin that the app asks the platform to open. The platform keeps the id, the plugin, the screen and the state where they survive the end of the process, so a result that arrives after the app started again still reaches it with the state.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SCREENS_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.Screens.Request";

        std::uint64_t id{};
        std::string_view plugin{};
        std::string_view screen{};
        std::string_view params{};
        std::span<const HaylenBytes> buffers{};
        std::span<varn_dataview* const> views{};
        std::string_view state{};
        bool opaque{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformScreensRequest toC(const Request& value) noexcept {
            HaylenPlatformScreensRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = value.id;
            result.plugin = haylen::core::ContractValues::toC(value.plugin);
            result.screen = haylen::core::ContractValues::toC(value.screen);
            result.params = haylen::core::ContractValues::toC(value.params);
            result.buffers = value.buffers.data();
            result.buffersCount = value.buffers.size();
            result.views = value.views.data();
            result.viewsCount = value.views.size();
            result.state = haylen::core::ContractValues::toC(value.state);
            result.opaque = value.opaque;
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenPlatformScreensRequest& value) noexcept {
            Request result;
            result.id = value.id;
            result.plugin = haylen::core::ContractValues::fromC(value.plugin);
            result.screen = haylen::core::ContractValues::fromC(value.screen);
            result.params = haylen::core::ContractValues::fromC(value.params);
            result.buffers = value.buffersCount == 0 ? std::span<const HaylenBytes>() : std::span<const HaylenBytes>(value.buffers, value.buffersCount);
            result.views = value.viewsCount == 0 ? std::span<varn_dataview* const>() : std::span<varn_dataview* const>(value.views, value.viewsCount);
            result.state = haylen::core::ContractValues::fromC(value.state);
            result.opaque = value.opaque;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.Screens";
    static constexpr std::string_view kAbsent = "This platform shows no screens of plugins.";

    ScreensClient() = default;
    explicit ScreensClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformScreensTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void open(const ScreensClient::Request& request) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformScreensRequest requestValue = ScreensClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->open(self, &requestValue, failure.getError());
        failure.check(code, kName, "open");
    }

    void cancel(std::uint64_t id) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->cancel(self, id, failure.getError());
        failure.check(code, kName, "cancel");
    }

  private:
    const HaylenPlatformScreensTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
