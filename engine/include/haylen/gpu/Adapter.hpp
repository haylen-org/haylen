// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `fb8b9adea05d4ebe2a6300cb52b48f8f140da0ef25649c505b2846e6ac0acee5`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// Which adapter a GPU device draws with. A device whose graphics API does not tell its GPUs apart or has no software rasterizer takes the adapter that its system gives it.
enum class Adapter : std::uint32_t {
    HighPerformance,
    LowPower,
    Software,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::Adapter> : EnumTable<haylen::gpu::Adapter> {
    static constexpr std::array<Entry, 3> kNames{{{"highPerformance", Value::HighPerformance}, {"lowPower", Value::LowPower}, {"software", Value::Software}}};
};

} // namespace haylen::core
