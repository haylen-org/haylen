// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `b2de9b4692dd1a47a921144750898e314b734de1028c3860a1b41e6f929f3386`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {
// What the handles of a surface that the GPU device draws into are.
enum class GpuSurfaceKind : std::uint32_t {
    MetalLayer,
    Win32,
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
    static constexpr std::array<Entry, 8> kNames{{{"metalLayer", Value::MetalLayer}, {"win32", Value::Win32}, {"xlib", Value::Xlib}, {"wayland", Value::Wayland}, {"android", Value::Android}, {"webCanvas", Value::WebCanvas}, {"gl", Value::Gl}, {"port", Value::Port}}};
};

} // namespace haylen::core
