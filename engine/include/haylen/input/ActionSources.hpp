#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::input {

// The actions of the app that a system with bindings of its own reads for the app, such as the action set of OpenXR that an XR session generates from the action map, whose screens let a person move an action to another button. A source names an action of the app and the layouts of the devices that it stands in for, and while the source is there, every action map reads the action from the source in place of its bindings to the controls of those layouts, while its other bindings, such as keys, still read. The first source of an action answers while several are there.
class ActionSources final {
  public:
    // What a source reads, which `update` sets: the value of a button or an axis and the vector of a vector action.
    struct Source {
        std::uint64_t id = 0;
        std::string action;
        std::vector<std::string> layouts;
        float value = 0.0F;
        math::Vec2 vector{};
    };

    // Adds a source of an action, at rest, until the owner ends or `remove` takes it out, and returns its number. Throws `std::invalid_argument` for an empty name of an action or a source without layouts.
    [[nodiscard]] std::uint64_t add(std::string action, std::vector<std::string> layouts, core::Lifetime owner);

    // Sets what a source reads from the next update of the action maps on. A source that is gone keeps nothing.
    void update(std::uint64_t source, float value, math::Vec2 vector) noexcept;

    void remove(std::uint64_t source) noexcept;

    // Whether a source is there, which it is until `remove` takes it out or its owner ends.
    [[nodiscard]] bool contains(std::uint64_t source) const noexcept;

    // The first source of an action whose owner did not end, or null.
    [[nodiscard]] const Source* find(std::string_view action) const noexcept;

    // Whether a source stands in for the bindings of its action to the controls of a layout.
    [[nodiscard]] static bool standsIn(const Source& source, std::string_view layout) noexcept;

    void clear() noexcept;

  private:
    struct Entry {
        Source source;
        core::Lifetime owner;
    };

    void prune() noexcept;

    std::vector<Entry> entries;
    std::uint64_t next = 1;
};

} // namespace haylen::input
