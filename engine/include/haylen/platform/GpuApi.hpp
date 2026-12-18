// The command "haylen engine contract" generates this file from `engine/contract/platform.json`, and the digest of the rest of the file is `46657933180db868937faaec0e49a01c8d91c9a1da860e49636673b3acca3543`.
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <utility>

#include "haylen/core/EnumNames.hpp"

namespace haylen::platform {
// A graphics API that a GPU device draws through, with the names of `gpu::Device::kApiNames`.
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

template <> struct EnumNames<haylen::platform::GpuApi> {
    using Value = haylen::platform::GpuApi;

    static constexpr std::array<std::pair<std::string_view, Value>, 10> kNames{{{"none", Value::None}, {"metal", Value::Metal}, {"direct3D11", Value::Direct3D11}, {"direct3D12", Value::Direct3D12}, {"vulkan", Value::Vulkan}, {"openGl", Value::OpenGl}, {"openGlEs", Value::OpenGlEs}, {"webGl2", Value::WebGl2}, {"webGpu", Value::WebGpu}, {"port", Value::Port}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
