#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Json.hpp"

namespace haylen::platform {

// What the device and its operating system are, which the platform reports once when the app starts. Text the platform does not report stays empty and numbers stay zero, so nothing is guessed.
struct SystemInfo {
    // The operating system, where `Port` is the system of the platform of a port of the engine, which the platform name tells apart.
    enum class Os : std::uint8_t {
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

    enum class DeviceKind : std::uint8_t {
        Desktop,
        Phone,
        Tablet,
        Tv,
        Watch,
        Car,
        Headset,
        Browser,
    };

    enum class Architecture : std::uint8_t {
        Arm64,
        Arm,
        X64,
        X86,
        Wasm32,
        Wasm64,
    };

    Os os = Os::MacOs;
    std::string osVersion{};
    std::string deviceModel{};
    std::string manufacturer{};
    DeviceKind deviceKind = DeviceKind::Desktop;
    std::string cpuName{};
    int cpuCores = 0;

    // The processor architecture the process runs on and the width of its pointers, which the build of the engine decides, so a 32-bit Android library on a 64-bit phone reports `Arm` and 32.
    Architecture architecture = processArchitecture();
    int bits = static_cast<int>(sizeof(void*) * 8);

    // The total memory of the device.
    std::uint64_t memoryBytes = 0;
    std::string gpuName{};

    // How the system takes a finger, as its maker set it: the friction that slows a fling of its lists, the points that a finger travels before a press becomes a drag, and its slowest and its fastest fling in points per second. Android tells them all, and iPhones and iPads the points before a drag alone.
    float scrollFriction = 0.0F;
    float touchSlop = 0.0F;
    float minimumFlingSpeed = 0.0F;
    float maximumFlingSpeed = 0.0F;

    // The least side of what a finger presses in points of the screen, as the guidelines of the system ask for.
    float touchTarget = 0.0F;

    // The info as `haylen.system` reports it, with the enums as their names and every value the platform left empty left out.
    [[nodiscard]] core::Json toJson() const;

    [[nodiscard]] static std::string_view osName(Os value) noexcept;
    [[nodiscard]] static std::string_view deviceKindName(DeviceKind value) noexcept;
    [[nodiscard]] static std::string_view architectureName(Architecture value) noexcept;

    [[nodiscard]] static constexpr Architecture processArchitecture() noexcept {
#if defined(__aarch64__) || defined(_M_ARM64)
        return Architecture::Arm64;
#elif defined(__arm__) || defined(_M_ARM)
        return Architecture::Arm;
#elif defined(__x86_64__) || defined(_M_X64)
        return Architecture::X64;
#elif defined(__i386__) || defined(_M_IX86)
        return Architecture::X86;
#elif defined(__wasm64__)
        return Architecture::Wasm64;
#elif defined(__wasm32__)
        return Architecture::Wasm32;
#else
#error "The engine does not know the processor architecture of this build."
#endif
    }
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::SystemInfo::Os> : EnumTable<haylen::platform::SystemInfo::Os> {
    static constexpr std::array<Entry, 10> kNames{{{"macOs", Value::MacOs}, {"windows", Value::Windows}, {"linux", Value::Linux}, {"ios", Value::Ios}, {"ipadOs", Value::IpadOs}, {"tvOs", Value::TvOs}, {"visionOs", Value::VisionOs}, {"android", Value::Android}, {"web", Value::Web}, {"port", Value::Port}}};
};

template <> struct EnumNames<haylen::platform::SystemInfo::DeviceKind> : EnumTable<haylen::platform::SystemInfo::DeviceKind> {
    static constexpr std::array<Entry, 8> kNames{{{"desktop", Value::Desktop}, {"phone", Value::Phone}, {"tablet", Value::Tablet}, {"tv", Value::Tv}, {"watch", Value::Watch}, {"car", Value::Car}, {"headset", Value::Headset}, {"browser", Value::Browser}}};
};

template <> struct EnumNames<haylen::platform::SystemInfo::Architecture> : EnumTable<haylen::platform::SystemInfo::Architecture> {
    static constexpr std::array<Entry, 6> kNames{{{"arm64", Value::Arm64}, {"arm", Value::Arm}, {"x64", Value::X64}, {"x86", Value::X86}, {"wasm32", Value::Wasm32}, {"wasm64", Value::Wasm64}}};
};

} // namespace haylen::core
