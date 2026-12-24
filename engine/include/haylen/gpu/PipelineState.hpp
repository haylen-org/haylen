// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `b5e4925770839330f9a030b3ce0c69aea8ac960b8ed9510328a1bdfe9229870d`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// How far a device came with a pipeline.
enum class PipelineState : std::uint32_t {
    Ready,
    Compiling,
    Failed,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::PipelineState> : EnumTable<haylen::gpu::PipelineState> {
    static constexpr std::array<Entry, 3> kNames{{{"ready", Value::Ready}, {"compiling", Value::Compiling}, {"failed", Value::Failed}}};
};

} // namespace haylen::core
