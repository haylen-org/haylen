// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `c93cefea2161a8b1d9348153f28a120c3f112d239b36e84e7ce8602cd558bb54`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// What the native handles of a surface that a GPU device draws into are.
enum class SurfaceKind : std::uint32_t {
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

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::SurfaceKind> : EnumTable<haylen::gpu::SurfaceKind> {
    static constexpr std::array<Entry, 9> kNames{{{"metalLayer", Value::MetalLayer}, {"win32", Value::Win32}, {"directComposition", Value::DirectComposition}, {"xlib", Value::Xlib}, {"wayland", Value::Wayland}, {"android", Value::Android}, {"webCanvas", Value::WebCanvas}, {"gl", Value::Gl}, {"port", Value::Port}}};
};

} // namespace haylen::core
