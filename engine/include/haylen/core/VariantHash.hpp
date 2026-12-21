#pragma once

#include <cstdint>

#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::core {

// Mixes values into the hash of a state, such as the hash of a step that the snapshots compare between machines, with the same result on every platform: the kind of each value, its numbers by their bits, its text with its length and the items of a list or a map in order. An object mixes only its kind, since its address differs between machines.
class VariantHash final {
  public:
    static void mix(Fnv1a<std::uint64_t>& hash, const Variant& value);
};

} // namespace haylen::core
