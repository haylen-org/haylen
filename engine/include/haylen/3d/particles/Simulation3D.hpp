// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `00cf55a716160c7474f1e3ad9f452d523731380ef317b01c4f40f183045dfd00`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::particles3d {
// Where what a plugin simulates moves. The GPU moves many more points, and the CPU keeps their places in its memory, where `readPositions` reads them.
enum class Simulation3D : std::uint32_t {
    Gpu,
    Cpu,
};

} // namespace haylen::particles3d

namespace haylen::core {

template <> struct EnumNames<haylen::particles3d::Simulation3D> : EnumTable<haylen::particles3d::Simulation3D> {
    static constexpr std::array<Entry, 2> kNames{{{"gpu", Value::Gpu}, {"cpu", Value::Cpu}}};
};

} // namespace haylen::core
