// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `6cb437fb0b515ce09b31b9a16ce4a4397121e7710731710c709d4de618235ab1`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {

// The client of the service `haylen.platform.System`, which calls the table of its provider. What the platform is and what the device and its operating system are, which the runtime of every platform provides.
class SystemClient final {
  public:
    // The operating system, where `port` is the system of the platform of a port of the engine, which the name of the platform tells apart.
    enum class Os : std::uint32_t {
        MacOs,
        Windows,
        Linux,
        Ios,
        IpadOs,
        TvOs,
        VisionOs,
        Android,
        Web,
        Port,
    };

    // What kind of device runs the app.
    enum class DeviceKind : std::uint32_t {
        Desktop,
        Phone,
        Tablet,
        Tv,
        Watch,
        Car,
        Headset,
        Browser,
    };

    // What the device and its operating system are. A text that the platform does not know stays empty and a number stays 0, so nothing is guessed.
    struct Info {
        static constexpr std::uint64_t kType = HAYLEN_PLATFORM_SYSTEM_INFO_TYPE;
        static constexpr std::string_view kTypeName = "haylen.platform.System.Info";

        SystemClient::Os os{};
        std::string_view osVersion{};
        std::string_view deviceModel{};
        std::string_view manufacturer{};
        SystemClient::DeviceKind deviceKind{};
        std::string_view cpuName{};
        std::uint32_t cpuCores{};
        std::uint64_t memoryBytes{};
        float scrollFriction{};
        float touchSlop{};
        float minimumFlingSpeed{};
        float maximumFlingSpeed{};
        float touchTarget{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemInfo toC(const Info& value) noexcept {
            HaylenPlatformSystemInfo result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.os = static_cast<std::uint32_t>(value.os);
            result.osVersion = haylen::core::ContractValues::toC(value.osVersion);
            result.deviceModel = haylen::core::ContractValues::toC(value.deviceModel);
            result.manufacturer = haylen::core::ContractValues::toC(value.manufacturer);
            result.deviceKind = static_cast<std::uint32_t>(value.deviceKind);
            result.cpuName = haylen::core::ContractValues::toC(value.cpuName);
            result.cpuCores = value.cpuCores;
            result.memoryBytes = value.memoryBytes;
            result.scrollFriction = value.scrollFriction;
            result.touchSlop = value.touchSlop;
            result.minimumFlingSpeed = value.minimumFlingSpeed;
            result.maximumFlingSpeed = value.maximumFlingSpeed;
            result.touchTarget = value.touchTarget;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenPlatformSystemInfo& value) noexcept {
            Info result;
            result.os = static_cast<SystemClient::Os>(value.os);
            result.osVersion = haylen::core::ContractValues::fromC(value.osVersion);
            result.deviceModel = haylen::core::ContractValues::fromC(value.deviceModel);
            result.manufacturer = haylen::core::ContractValues::fromC(value.manufacturer);
            result.deviceKind = static_cast<SystemClient::DeviceKind>(value.deviceKind);
            result.cpuName = haylen::core::ContractValues::fromC(value.cpuName);
            result.cpuCores = value.cpuCores;
            result.memoryBytes = value.memoryBytes;
            result.scrollFriction = value.scrollFriction;
            result.touchSlop = value.touchSlop;
            result.minimumFlingSpeed = value.minimumFlingSpeed;
            result.maximumFlingSpeed = value.maximumFlingSpeed;
            result.touchTarget = value.touchTarget;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.platform.System";

    SystemClient() = default;
    explicit SystemClient(HaylenObject object) noexcept : table(static_cast<const HaylenPlatformSystemTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] std::string_view getName() const noexcept {
        return haylen::core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] SystemClient::Info getInfo() const {
        HaylenPlatformSystemInfo result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInfo(self, &result, failure.getError());
        failure.check(code, kName, "getInfo");
        return SystemClient::Info::fromC(result);
    }

    [[nodiscard]] bool hasPointerDevice() const noexcept {
        return table->hasPointerDevice(self);
    }

    [[nodiscard]] bool hasKeyRepeats() const noexcept {
        return table->hasKeyRepeats(self);
    }

    [[nodiscard]] bool hasEdgeBack() const noexcept {
        return table->hasEdgeBack(self);
    }

  private:
    const HaylenPlatformSystemTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::SystemClient::Os> : EnumTable<haylen::platform::SystemClient::Os> {
    static constexpr std::array<Entry, 10> kNames{{{"macOs", Value::MacOs}, {"windows", Value::Windows}, {"linux", Value::Linux}, {"ios", Value::Ios}, {"ipadOs", Value::IpadOs}, {"tvOs", Value::TvOs}, {"visionOs", Value::VisionOs}, {"android", Value::Android}, {"web", Value::Web}, {"port", Value::Port}}};
};

template <> struct EnumNames<haylen::platform::SystemClient::DeviceKind> : EnumTable<haylen::platform::SystemClient::DeviceKind> {
    static constexpr std::array<Entry, 8> kNames{{{"desktop", Value::Desktop}, {"phone", Value::Phone}, {"tablet", Value::Tablet}, {"tv", Value::Tv}, {"watch", Value::Watch}, {"car", Value::Car}, {"headset", Value::Headset}, {"browser", Value::Browser}}};
};

} // namespace haylen::core
