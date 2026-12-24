// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `7a63a474739807e59b27d49e4441f541b55e07fb14e6aee35db9ae3ccedd10e6`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::particles3d {
// Where what a plugin simulates moves. The GPU moves many more points, and the CPU keeps their places in its memory, where `readPositions` reads them.
enum class SimulationMode3D : std::uint32_t {
    Gpu,
    Cpu,
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::SimulationMode3D> : EnumTable<haylen::particles3d::SimulationMode3D> {
    static constexpr std::array<Entry, 2> kNames{{{"gpu", Value::Gpu}, {"cpu", Value::Cpu}}};
};

} // namespace haylen::core
