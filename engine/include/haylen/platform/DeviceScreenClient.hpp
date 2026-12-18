// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `e07067a1c544c22019838bd7676a7dbcfdba02abc03c40c01b9144e96efa4cbb`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Rect.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.DeviceScreen`, which calls the table of its provider. What the screen of a phone, a tablet or a TV holds around the app: the safe area, the orientation and its lock, the status bar, the gestures of the system at its edges, a fold and cutouts. The runtime of a platform provides it where its screen has any of them.
class DeviceScreenClient final {
  public:
    // The shape of the screen as the person holds the device.
    enum class Orientation : std::uint32_t {
        Landscape,
        Portrait,
        Any,
    };

    // How the status bar shows over the app.
    enum class StatusBar : std::uint32_t {
        Hidden,
        Auto,
        Light,
        Dark,
    };

    // How the gestures of the system at the edges of the screen answer a swipe.
    enum class SystemGestures : std::uint32_t {
        System,
        Deferred,
        AutoHideIndicator,
    };

    // The direction that a fold runs across the window.
    enum class FoldAxis : std::uint32_t {
        Vertical,
        Horizontal,
    };

    // How far a fold is opened.
    enum class FoldState : std::uint32_t {
        Flat,
        HalfOpened,
    };

    // The insets of the screen area that the interface of the app must avoid, in framebuffer pixels.
    struct Insets {
        float left{};
        float top{};
        float right{};
        float bottom{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDeviceScreenInsets toC(const Insets& value) noexcept {
            HaylenPlatformDeviceScreenInsets result{};
            result.header.type = HAYLEN_PLATFORM_DEVICE_SCREEN_INSETS_TYPE;
            result.header.next = value.next;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            return result;
        }
        [[nodiscard]] static Insets fromC(const HaylenPlatformDeviceScreenInsets& value) noexcept {
            Insets result;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            result.next = value.header.next;
            return result;
        }
    };

    // The fold of a foldable device, or the hinge between the two screens of a dual-screen device, across the window.
    struct Fold {
        bool present{};
        math::Rect bounds{};
        DeviceScreenClient::FoldAxis axis{};
        DeviceScreenClient::FoldState state{};
        bool separating{};
        bool occluding{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDeviceScreenFold toC(const Fold& value) noexcept {
            HaylenPlatformDeviceScreenFold result{};
            result.header.type = HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_TYPE;
            result.header.next = value.next;
            result.present = value.present;
            result.bounds = core::ContractValues::toC(value.bounds);
            result.axis = static_cast<std::uint32_t>(value.axis);
            result.state = static_cast<std::uint32_t>(value.state);
            result.separating = value.separating;
            result.occluding = value.occluding;
            return result;
        }
        [[nodiscard]] static Fold fromC(const HaylenPlatformDeviceScreenFold& value) noexcept {
            Fold result;
            result.present = value.present;
            result.bounds = core::ContractValues::fromC(value.bounds);
            result.axis = static_cast<DeviceScreenClient::FoldAxis>(value.axis);
            result.state = static_cast<DeviceScreenClient::FoldState>(value.state);
            result.separating = value.separating;
            result.occluding = value.occluding;
            result.next = value.header.next;
            return result;
        }
    };

    // The parts of the screen over the window that show no content, such as a notch or the hole of a camera.
    struct Cutouts {
        std::span<const HaylenRect> areas{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDeviceScreenCutouts toC(const Cutouts& value) noexcept {
            HaylenPlatformDeviceScreenCutouts result{};
            result.header.type = HAYLEN_PLATFORM_DEVICE_SCREEN_CUTOUTS_TYPE;
            result.header.next = value.next;
            result.areas = value.areas.data();
            result.areasCount = value.areas.size();
            return result;
        }
        [[nodiscard]] static Cutouts fromC(const HaylenPlatformDeviceScreenCutouts& value) noexcept {
            Cutouts result;
            result.areas = value.areasCount == 0 ? std::span<const HaylenRect>() : std::span<const HaylenRect>(value.areas, value.areasCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.DeviceScreen";
    static constexpr std::string_view kAbsent = "The screen of this platform is a landscape screen whose whole area is safe, without a status bar, gestures of the system, a fold or cutouts, and its window does not turn, so it takes no lock of its orientation.";

    DeviceScreenClient() = default;
    explicit DeviceScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformDeviceScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] DeviceScreenClient::Insets getSafeAreaInsets() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformDeviceScreenInsets result{};
        table->getSafeAreaInsets(self, &result);
        return DeviceScreenClient::Insets::fromC(result);
    }

    [[nodiscard]] DeviceScreenClient::Orientation getOrientation() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<DeviceScreenClient::Orientation>(table->getOrientation(self));
    }

    void lockOrientation(DeviceScreenClient::Orientation orientation, HaylenCallback answer) const {
        if (table == nullptr) {
            throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->lockOrientation(self, static_cast<std::uint32_t>(orientation), answer, failure.getError());
        failure.check(code, kName, "lockOrientation");
    }

    void setStatusBar(DeviceScreenClient::StatusBar value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setStatusBar(self, static_cast<std::uint32_t>(value));
    }

    [[nodiscard]] float getStatusBarHeight() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->getStatusBarHeight(self);
    }

    void setSystemGestures(DeviceScreenClient::SystemGestures value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setSystemGestures(self, static_cast<std::uint32_t>(value));
    }

    [[nodiscard]] DeviceScreenClient::Fold getFold() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformDeviceScreenFold result{};
        table->getFold(self, &result);
        return DeviceScreenClient::Fold::fromC(result);
    }

    [[nodiscard]] DeviceScreenClient::Cutouts getCutouts() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformDeviceScreenCutouts result{};
        table->getCutouts(self, &result);
        return DeviceScreenClient::Cutouts::fromC(result);
    }

  private:
    const HaylenPlatformDeviceScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::DeviceScreenClient::Orientation> {
    using Value = haylen::platform::DeviceScreenClient::Orientation;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"landscape", Value::Landscape}, {"portrait", Value::Portrait}, {"any", Value::Any}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::StatusBar> {
    using Value = haylen::platform::DeviceScreenClient::StatusBar;

    static constexpr std::array<std::pair<std::string_view, Value>, 4> kNames{{{"hidden", Value::Hidden}, {"auto", Value::Auto}, {"light", Value::Light}, {"dark", Value::Dark}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::SystemGestures> {
    using Value = haylen::platform::DeviceScreenClient::SystemGestures;

    static constexpr std::array<std::pair<std::string_view, Value>, 3> kNames{{{"system", Value::System}, {"deferred", Value::Deferred}, {"autoHideIndicator", Value::AutoHideIndicator}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::FoldAxis> {
    using Value = haylen::platform::DeviceScreenClient::FoldAxis;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::FoldState> {
    using Value = haylen::platform::DeviceScreenClient::FoldState;

    static constexpr std::array<std::pair<std::string_view, Value>, 2> kNames{{{"flat", Value::Flat}, {"halfOpened", Value::HalfOpened}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
