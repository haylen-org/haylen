// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `bee1e4536b5870a39a1d3c4007c902ee3cc61277c5d44dc5fd221f880a1b34a2`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// A graphics API that a GPU device draws through. The device of the headless platform draws through none, and `port` is the API of the device that a port of the engine to another platform adds, since a build holds at most one port.
enum class Api : std::uint32_t {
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

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Api> : EnumTable<haylen::gpu::Api> {
    static constexpr std::array<Entry, 10> kNames{{{"none", Value::None}, {"metal", Value::Metal}, {"direct3D11", Value::Direct3D11}, {"direct3D12", Value::Direct3D12}, {"vulkan", Value::Vulkan}, {"openGl", Value::OpenGl}, {"openGlEs", Value::OpenGlEs}, {"webGl2", Value::WebGl2}, {"webGpu", Value::WebGpu}, {"port", Value::Port}}};
};

} // namespace haylen::core
