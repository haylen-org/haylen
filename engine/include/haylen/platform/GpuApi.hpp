// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `be1f66bda8f612ebcdadeb31ab4a8f2374e15fc6691ae3ee03f3386f19f565de`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::platform {
// A graphics API that a GPU device draws through, with the names of `core::EnumNames<gpu::Device::Api>`.
enum class GpuApi : std::uint32_t {
    None,
    Metal,
    Direct3D11,
    Direct3D12,
    Vulkan,
    OpenGl,
    OpenGlEs,
    WebGl2,
    WebGpu,
    Port,
};

} // namespace haylen::platform

namespace haylen::core {

template <> struct EnumNames<haylen::platform::GpuApi> : EnumTable<haylen::platform::GpuApi> {
    static constexpr std::array<Entry, 10> kNames{{{"none", Value::None}, {"metal", Value::Metal}, {"direct3D11", Value::Direct3D11}, {"direct3D12", Value::Direct3D12}, {"vulkan", Value::Vulkan}, {"openGl", Value::OpenGl}, {"openGlEs", Value::OpenGlEs}, {"webGl2", Value::WebGl2}, {"webGpu", Value::WebGpu}, {"port", Value::Port}}};
};

} // namespace haylen::core
