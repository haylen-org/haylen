// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `8ae854ffc1492333669fb501fe45c58d034a8c1c8d7a5af2758a05728fa971f0`.
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.TurnScreen`, which calls the table of its provider. The screen that asks the person to turn the device, on a platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS always does and Android does on large screens. While the system leaves the shape of the window free, the engine fits the design of an app of one orientation into a window of the other shape, and covers the window with this screen while such a window fills its screen, where only turning the device gives the app its shape.
class TurnScreenClient final {
  public:
    // The orientation that the person turns the device to.
    enum class Orientation : std::uint32_t {
        Landscape,
        Portrait,
    };

    // What the screen shows.
    struct Request {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_TURN_SCREEN_REQUEST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.TurnScreen.Request";

        TurnScreenClient::Orientation orientation{};
        haylen::math::Color background{0.0F, 0.0F, 0.0F, 0.0F};
        haylen::math::Color darkBackground{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformTurnScreenRequest toC(const Request& value) noexcept {
            HaylenPlatformTurnScreenRequest result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.orientation = static_cast<std::uint32_t>(value.orientation);
            result.background = haylen::core::ContractValues::toC(value.background);
            result.darkBackground = haylen::core::ContractValues::toC(value.darkBackground);
            return result;
        }
        [[nodiscard]] static Request fromC(const HaylenPlatformTurnScreenRequest& value) noexcept {
            Request result;
            result.orientation = static_cast<TurnScreenClient::Orientation>(value.orientation);
            result.background = haylen::core::ContractValues::fromC(value.background);
            result.darkBackground = haylen::core::ContractValues::fromC(value.darkBackground);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.TurnScreen";
    static constexpr std::string_view kAbsent = "The windows of this platform take the orientations of the app, as the windows of phones do, so the person never turns the device to give a window the shape of the app.";

    TurnScreenClient() = default;
    explicit TurnScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformTurnScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] bool isWindowShapeFree() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isWindowShapeFree(self);
    }

    [[nodiscard]] bool isWindowFillingScreen() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isWindowFillingScreen(self);
    }

    void show(const TurnScreenClient::Request& request) const {
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        const HaylenPlatformTurnScreenRequest requestValue = TurnScreenClient::Request::toC(request);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, &requestValue, failure.getError());
        failure.check(code, kName, "show");
    }

    void hide() const noexcept {
        if (table == nullptr) {
            return;
        }
        table->hide(self);
    }

  private:
    const HaylenPlatformTurnScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::TurnScreenClient::Orientation> : EnumTable<haylen::platform::TurnScreenClient::Orientation> {
    static constexpr std::array<Entry, 2> kNames{{{"landscape", Value::Landscape}, {"portrait", Value::Portrait}}};
};

} // namespace haylen::core
