// The command "haylen engine contract" generates this file from `engine/contract/gpu.json`, and the digest of the rest of the file is `55cfda9ba891b007c5bcd5a6c8f63db794b30a590adf98f35d5643ae6138851e`.
#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::gpu {
// A comparison of a new value with the one that is there.
enum class CompareFunction : std::uint32_t {
    Never,
    Less,
    Equal,
    LessEqual,
    Greater,
    NotEqual,
    GreaterEqual,
    Always,
};

} // namespace haylen::gpu

namespace haylen::core {

template <> struct EnumNames<haylen::gpu::CompareFunction> : EnumTable<haylen::gpu::CompareFunction> {
    static constexpr std::array<Entry, 8> kNames{{{"never", Value::Never}, {"less", Value::Less}, {"equal", Value::Equal}, {"lessEqual", Value::LessEqual}, {"greater", Value::Greater}, {"notEqual", Value::NotEqual}, {"greaterEqual", Value::GreaterEqual}, {"always", Value::Always}}};
};

} // namespace haylen::core
