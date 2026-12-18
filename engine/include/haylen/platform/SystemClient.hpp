// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `aaa3e373d200135887aedbeba407783550d2993df05a024ac4bce24310a1cdb9`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenPlatform.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumNames.hpp"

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
        Browser,
    };

    // What the device and its operating system are. A text that the platform does not know stays empty and a number stays 0, so nothing is guessed.
    struct Info {
        SystemClient::Os os{};
        std::string_view osVersion{};
        std::string_view deviceModel{};
        std::string_view manufacturer{};
        SystemClient::DeviceKind deviceKind{};
        std::string_view cpuName{};
        std::uint32_t cpuCores{};
        std::uint64_t memoryBytes{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenPlatformSystemInfo toC(const Info& value) noexcept {
            HaylenPlatformSystemInfo result{};
            result.header.type = HAYLEN_PLATFORM_SYSTEM_INFO_TYPE;
            result.header.next = value.next;
            result.os = static_cast<std::uint32_t>(value.os);
            result.osVersion = core::ContractValues::toC(value.osVersion);
            result.deviceModel = core::ContractValues::toC(value.deviceModel);
            result.manufacturer = core::ContractValues::toC(value.manufacturer);
            result.deviceKind = static_cast<std::uint32_t>(value.deviceKind);
            result.cpuName = core::ContractValues::toC(value.cpuName);
            result.cpuCores = value.cpuCores;
            result.memoryBytes = value.memoryBytes;
            return result;
        }
        [[nodiscard]] static Info fromC(const HaylenPlatformSystemInfo& value) noexcept {
            Info result;
            result.os = static_cast<SystemClient::Os>(value.os);
            result.osVersion = core::ContractValues::fromC(value.osVersion);
            result.deviceModel = core::ContractValues::fromC(value.deviceModel);
            result.manufacturer = core::ContractValues::fromC(value.manufacturer);
            result.deviceKind = static_cast<SystemClient::DeviceKind>(value.deviceKind);
            result.cpuName = core::ContractValues::fromC(value.cpuName);
            result.cpuCores = value.cpuCores;
            result.memoryBytes = value.memoryBytes;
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
        return core::ContractValues::fromC(table->getName(self));
    }

    [[nodiscard]] SystemClient::Info getInfo() const {
        HaylenPlatformSystemInfo result{};
        core::ContractGuard::Collector failure;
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

  private:
    const HaylenPlatformSystemTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::SystemClient::Os> {
    using Value = haylen::platform::SystemClient::Os;

    static constexpr std::array<std::pair<std::string_view, Value>, 9> kNames{{{"macOs", Value::MacOs}, {"windows", Value::Windows}, {"linux", Value::Linux}, {"ios", Value::Ios}, {"ipadOs", Value::IpadOs}, {"tvOs", Value::TvOs}, {"android", Value::Android}, {"web", Value::Web}, {"port", Value::Port}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

template <> struct EnumNames<haylen::platform::SystemClient::DeviceKind> {
    using Value = haylen::platform::SystemClient::DeviceKind;

    static constexpr std::array<std::pair<std::string_view, Value>, 5> kNames{{{"desktop", Value::Desktop}, {"phone", Value::Phone}, {"tablet", Value::Tablet}, {"tv", Value::Tv}, {"browser", Value::Browser}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
