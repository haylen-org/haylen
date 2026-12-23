#pragma once

#include <cstddef>
#include <span>

#include "net/StateLayout.hpp"
#include "net/StateLink.hpp"
#include "net/StateObjects.hpp"

namespace haylen::net {

// Puts the objects of a packet that arrived into the store of the objects, where a state that arrives after a newer one or after the removal of its object has no effect.
class StateArrivals final {
  public:
    StateArrivals() = delete;

    static void apply(const StateLink::Received& received, StateObjects& objects, std::span<const StateLayout> layouts, std::size_t history, bool authority);

  private:
    static void applyRemoval(const StateLink::Entry& entry, StateObjects& objects);

    // Returns the object of an entry, which a whole state adds when this player does not have it, or null for a state that arrives too late.
    [[nodiscard]] static StateObject* place(const StateLink::Entry& entry, const StateLink::Received& received, StateObjects& objects, std::span<const StateLayout> layouts, std::size_t history);
    static void applyWhole(const StateLink::Entry& entry, StateObject& object, std::uint64_t step, std::span<const std::uint32_t> words);
    static void addState(const StateLink::Entry& entry, StateObject& object, std::uint64_t step, std::span<const std::uint32_t> words);
};

} // namespace haylen::net
