#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"

namespace haylen::input {

// The triggers that plugins add next to the triggers of the engine, which turn the bindings of a button action into its presses. An action of an action map names an added trigger by its name in the `type` of its `trigger`, such as `fighting.charge`, and the map asks the trigger in each update while the action reads, with the one number that it keeps for the action between the updates.
class Triggers final {
  public:
    // What the bindings of an action did in one update.
    struct Frame {
        std::string_view action;
        bool bound = false;
        float boundSeconds = 0.0F;
        float frameSeconds = 0.0F;
        float seconds = 0.0F;
        double memory = 0.0;
    };

    // Whether the action is down, with the number that the map keeps for it until the next update.
    struct Press {
        bool down = false;
        double memory = 0.0;
    };

    using Trigger = std::function<Press(const Frame& frame)>;

    // Adds a trigger under a name of the id of its plugin and a word, until the owner ends or `remove` takes it out, and returns its number. Throws `std::invalid_argument` for a name without the id of a plugin in front and for a name that another trigger takes.
    [[nodiscard]] std::uint64_t add(std::string name, Trigger trigger, core::Lifetime owner);
    void remove(std::uint64_t trigger) noexcept;

    // Whether a trigger is there, which it is until `remove` takes it out or its owner ends.
    [[nodiscard]] bool contains(std::uint64_t trigger) const noexcept;

    // The trigger of a name whose owner did not end, or null.
    [[nodiscard]] const Trigger* find(std::string_view name) const noexcept;

    // Whether a name has the form of the name of an added trigger, the id of a plugin, a dot and a word in camel case.
    [[nodiscard]] static bool isAddedName(std::string_view name) noexcept;

    void clear() noexcept;

  private:
    struct Entry {
        std::uint64_t id = 0;
        std::string name;
        Trigger trigger;
        core::Lifetime owner;
    };

    void prune() noexcept;

    std::vector<Entry> entries;
    std::uint64_t next = 1;
};

} // namespace haylen::input
