// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `551dbfaafb7538d30888b354f2988aff2d64a4d70b4c067d49e8b29653a5429a`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {
// What the handles of a surface that the GPU device draws into are.
enum class GpuSurfaceKind : std::uint32_t {
    MetalLayer,
    Win32,
    DirectComposition,
    Xlib,
    Wayland,
    Android,
    WebCanvas,
    Gl,
    Port,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::GpuSurfaceKind> : EnumTable<haylen::platform::GpuSurfaceKind> {
    static constexpr std::array<Entry, 9> kNames{{{"metalLayer", Value::MetalLayer}, {"win32", Value::Win32}, {"directComposition", Value::DirectComposition}, {"xlib", Value::Xlib}, {"wayland", Value::Wayland}, {"android", Value::Android}, {"webCanvas", Value::WebCanvas}, {"gl", Value::Gl}, {"port", Value::Port}}};
};

} // namespace haylen::core
