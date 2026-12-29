// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6680d0fabdbb05e9f99cf38f2bc5f4bf3afb94eb29520db27d438419dceb47c8`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Rect2D.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.SystemDisplays`, which calls the table of its provider. The displays of the device and where the window of the app shows among them, which the runtime of every platform provides, since every platform has at least the display that shows the app. The engine lists them with the displays that plugins add through `haylen.platform.Displays`.
class SystemDisplaysClient final {
  public:
    // A mode that a display can run in for exclusive fullscreen, in pixels.
    struct Mode {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SYSTEM_DISPLAYS_MODE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.SystemDisplays.Mode";

        std::uint32_t width{};
        std::uint32_t height{};
        float refreshRate{};
        float pixelDensity{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemDisplaysMode toC(const Mode& value) noexcept {
            HaylenPlatformSystemDisplaysMode result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.refreshRate = value.refreshRate;
            result.pixelDensity = value.pixelDensity;
            return result;
        }
        [[nodiscard]] static Mode fromC(const HaylenPlatformSystemDisplaysMode& value) noexcept {
            Mode result;
            result.width = value.width;
            result.height = value.height;
            result.refreshRate = value.refreshRate;
            result.pixelDensity = value.pixelDensity;
            result.next = value.header.next;
            return result;
        }
    };

    // A display of the device.
    struct Display {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SYSTEM_DISPLAYS_DISPLAY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.SystemDisplays.Display";

        std::string_view id{};
        std::string_view name{};
        haylen::math::Rect2D bounds{};
        haylen::math::Rect2D workArea{};
        float pixelDensity{};
        float refreshRate{};
        float headroom{};
        bool primary{};
        std::span<const HaylenPlatformSystemDisplaysMode> modes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemDisplaysDisplay toC(const Display& value) noexcept {
            HaylenPlatformSystemDisplaysDisplay result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.id = haylen::core::ContractValues::toC(value.id);
            result.name = haylen::core::ContractValues::toC(value.name);
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.workArea = haylen::core::ContractValues::toC(value.workArea);
            result.pixelDensity = value.pixelDensity;
            result.refreshRate = value.refreshRate;
            result.headroom = value.headroom;
            result.primary = value.primary;
            result.modes = value.modes.data();
            result.modesCount = value.modes.size();
            return result;
        }
        [[nodiscard]] static Display fromC(const HaylenPlatformSystemDisplaysDisplay& value) noexcept {
            Display result;
            result.id = haylen::core::ContractValues::fromC(value.id);
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.workArea = haylen::core::ContractValues::fromC(value.workArea);
            result.pixelDensity = value.pixelDensity;
            result.refreshRate = value.refreshRate;
            result.headroom = value.headroom;
            result.primary = value.primary;
            result.modes = value.modesCount == 0 ? std::span<const HaylenPlatformSystemDisplaysMode>() : std::span<const HaylenPlatformSystemDisplaysMode>(value.modes, value.modesCount);
            result.next = value.header.next;
            return result;
        }
    };

    // The displays of the device.
    struct List {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SYSTEM_DISPLAYS_LIST_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.SystemDisplays.List";

        std::span<const HaylenPlatformSystemDisplaysDisplay> displays{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemDisplaysList toC(const List& value) noexcept {
            HaylenPlatformSystemDisplaysList result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.displays = value.displays.data();
            result.displaysCount = value.displays.size();
            return result;
        }
        [[nodiscard]] static List fromC(const HaylenPlatformSystemDisplaysList& value) noexcept {
            List result;
            result.displays = value.displaysCount == 0 ? std::span<const HaylenPlatformSystemDisplaysDisplay>() : std::span<const HaylenPlatformSystemDisplaysDisplay>(value.displays, value.displaysCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.SystemDisplays";

    SystemDisplaysClient() = default;
    explicit SystemDisplaysClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSystemDisplaysTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] SystemDisplaysClient::List getDisplays() const {
        HaylenPlatformSystemDisplaysList result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getDisplays(self, &result, failure.getError());
        failure.check(code, kName, "getDisplays");
        return SystemDisplaysClient::List::fromC(result);
    }

    [[nodiscard]] std::string_view getWindowDisplayId() const {
        HaylenString result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWindowDisplayId(self, &result, failure.getError());
        failure.check(code, kName, "getWindowDisplayId");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] bool hasUnlistedDisplays() const noexcept {
        return table->hasUnlistedDisplays(self);
    }

    void requestEveryScreen(HaylenCallback answer) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestEveryScreen(self, answer, failure.getError());
        failure.check(code, kName, "requestEveryScreen");
    }

    [[nodiscard]] haylen::math::Rect2D getWindowFrame() const {
        HaylenRect result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getWindowFrame(self, &result, failure.getError());
        failure.check(code, kName, "getWindowFrame");
        return haylen::core::ContractValues::fromC(result);
    }

  private:
    const HaylenPlatformSystemDisplaysTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform
