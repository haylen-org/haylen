#pragma once

#include <array>
#include <cstdint>

#include "haylen/core/EnumTable.hpp"

namespace haylen::core {

// The order of the bytes of an integer or a float in a binary message: the least significant byte first, as every processor of the engine keeps them, or the most significant first, as many protocols of the network write them.
enum class ByteOrder : std::uint8_t {
    Little,
    Big,
};

template <> struct EnumNames<ByteOrder> : EnumTable<ByteOrder> {
    static constexpr std::array<Entry, 2> kNames{{{"little", Value::Little}, {"big", Value::Big}}};
};

} // namespace haylen::core
