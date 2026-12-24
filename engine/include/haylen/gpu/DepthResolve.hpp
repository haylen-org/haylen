// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `730b84c22ac42ae0192211f59e093c4f35411665231457f2097bedce583a429a`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How a depth resolve turns the samples of each pixel into one depth.
enum class DepthResolve : std::uint32_t {
    SampleZero,
    Min,
    Max,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::DepthResolve> : EnumTable<haylen::gpu::DepthResolve> {
    static constexpr std::array<Entry, 3> kNames{{{"sampleZero", Value::SampleZero}, {"min", Value::Min}, {"max", Value::Max}}};
};

} // namespace haylen::core
