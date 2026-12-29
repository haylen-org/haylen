// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `437564fe9bd8dc76d0806ed2f8f2029a7b30c6ea6dbb8807c8b7fb3555f08431`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/EdgeInsets.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.DeviceScreen`, which calls the table of its provider. What the screen of a phone, a tablet, a watch or a TV holds around the app: the safe area, the orientation and its lock, the status bar, the gestures of the system at its edges, a fold, cutouts, a round shape and the ambient mode. The runtime of a platform provides it where its screen has any of them.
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

    // The fold of a foldable device, or the hinge between the two screens of a dual-screen device, across the window.
    struct Fold {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_DEVICE_SCREEN_FOLD_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.DeviceScreen.Fold";

        bool present{};
        haylen::math::Rect2D bounds{};
        DeviceScreenClient::FoldAxis axis{};
        DeviceScreenClient::FoldState state{};
        bool separating{};
        bool occluding{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDeviceScreenFold toC(const Fold& value) noexcept {
            HaylenPlatformDeviceScreenFold result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.present = value.present;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.axis = static_cast<std::uint32_t>(value.axis);
            result.state = static_cast<std::uint32_t>(value.state);
            result.separating = value.separating;
            result.occluding = value.occluding;
            return result;
        }
        [[nodiscard]] static Fold fromC(const HaylenPlatformDeviceScreenFold& value) noexcept {
            Fold result;
            result.present = value.present;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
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
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_DEVICE_SCREEN_CUTOUTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.DeviceScreen.Cutouts";

        std::span<const HaylenRect> areas{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDeviceScreenCutouts toC(const Cutouts& value) noexcept {
            HaylenPlatformDeviceScreenCutouts result{};
            result.header.type = kType;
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

    // The ambient mode of the screen of a watch, which keeps the app on the screen dimmed and still while the person does not look at it.
    struct Ambient {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_DEVICE_SCREEN_AMBIENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.DeviceScreen.Ambient";

        bool active{};
        bool lowBit{};
        bool burnInProtection{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformDeviceScreenAmbient toC(const Ambient& value) noexcept {
            HaylenPlatformDeviceScreenAmbient result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.active = value.active;
            result.lowBit = value.lowBit;
            result.burnInProtection = value.burnInProtection;
            return result;
        }
        [[nodiscard]] static Ambient fromC(const HaylenPlatformDeviceScreenAmbient& value) noexcept {
            Ambient result;
            result.active = value.active;
            result.lowBit = value.lowBit;
            result.burnInProtection = value.burnInProtection;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.DeviceScreen";
    static constexpr std::string_view kAbsent = "The screen of this platform is a rectangular landscape screen whose whole area is safe, without a status bar, a navigation bar, gestures of the system, a fold, cutouts or an ambient mode, and its window does not turn, so it takes no lock of its orientation.";

    DeviceScreenClient() = default;
    explicit DeviceScreenClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformDeviceScreenTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] EdgeInsets getSafeAreaInsets() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformEdgeInsets result{};
        table->getSafeAreaInsets(self, &result);
        return EdgeInsets::fromC(result);
    }

    [[nodiscard]] DeviceScreenClient::Orientation getOrientation() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return static_cast<DeviceScreenClient::Orientation>(table->getOrientation(self));
    }

    void lockOrientation(DeviceScreenClient::Orientation orientation, HaylenCallback answer) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(answer);
        });
        // clang-format on
        if (table == nullptr) {
            throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(kAbsent));
        }
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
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

    void setNavigationBarVisible(bool value) const noexcept {
        if (table == nullptr) {
            return;
        }
        table->setNavigationBarVisible(self, value);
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

    [[nodiscard]] bool isRound() const noexcept {
        if (table == nullptr) {
            return {};
        }
        return table->isRound(self);
    }

    [[nodiscard]] DeviceScreenClient::Ambient getAmbient() const noexcept {
        if (table == nullptr) {
            return {};
        }
        HaylenPlatformDeviceScreenAmbient result{};
        table->getAmbient(self, &result);
        return DeviceScreenClient::Ambient::fromC(result);
    }

  private:
    const HaylenPlatformDeviceScreenTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::DeviceScreenClient::Orientation> : EnumTable<haylen::platform::DeviceScreenClient::Orientation> {
    static constexpr std::array<Entry, 3> kNames{{{"landscape", Value::Landscape}, {"portrait", Value::Portrait}, {"any", Value::Any}}};
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::StatusBar> : EnumTable<haylen::platform::DeviceScreenClient::StatusBar> {
    static constexpr std::array<Entry, 4> kNames{{{"hidden", Value::Hidden}, {"auto", Value::Auto}, {"light", Value::Light}, {"dark", Value::Dark}}};
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::SystemGestures> : EnumTable<haylen::platform::DeviceScreenClient::SystemGestures> {
    static constexpr std::array<Entry, 3> kNames{{{"system", Value::System}, {"deferred", Value::Deferred}, {"autoHideIndicator", Value::AutoHideIndicator}}};
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::FoldAxis> : EnumTable<haylen::platform::DeviceScreenClient::FoldAxis> {
    static constexpr std::array<Entry, 2> kNames{{{"vertical", Value::Vertical}, {"horizontal", Value::Horizontal}}};
};

template <> struct EnumNames<haylen::platform::DeviceScreenClient::FoldState> : EnumTable<haylen::platform::DeviceScreenClient::FoldState> {
    static constexpr std::array<Entry, 2> kNames{{{"flat", Value::Flat}, {"halfOpened", Value::HalfOpened}}};
};

} // namespace haylen::core
