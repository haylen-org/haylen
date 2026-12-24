// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `a311d269d3f906ae0df106241e80c107256ebc3ed5c0851fba0e820b04ca9e0a`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// The border colors that every graphics API with border colors has.
enum class BorderColor : std::uint32_t {
    TransparentBlack,
    OpaqueBlack,
    OpaqueWhite,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::BorderColor> : EnumTable<haylen::gpu::BorderColor> {
    static constexpr std::array<Entry, 3> kNames{{{"transparentBlack", Value::TransparentBlack}, {"opaqueBlack", Value::OpaqueBlack}, {"opaqueWhite", Value::OpaqueWhite}}};
};

} // namespace haylen::core
