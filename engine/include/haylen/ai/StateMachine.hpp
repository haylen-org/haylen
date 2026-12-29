#pragma once

#include <deque>
#include <functional>
#include <map>
#include <string>
#include <string_view>

#include "haylen/core/Signal.hpp"

namespace haylen::ai {

// Runs one named state at a time. A change leaves the current state and enters the next one, and changes requested while a transition runs wait for it to finish, in request order.
class StateMachine final {
  public:
    struct Callbacks {
        std::function<void()> enter;
        std::function<void(float deltaSeconds)> update;
        std::function<void()> exit;
    };

    void add(std::string name, Callbacks callbacks);
    void change(std::string_view name);
    void update(float deltaSeconds);

    [[nodiscard]] bool has(std::string_view name) const;

    // The current state is empty until the first change.
    [[nodiscard]] const std::string& getCurrent() const noexcept {
        return current;
    }
    [[nodiscard]] const std::string& getPrevious() const noexcept {
        return previous;
    }
    [[nodiscard]] double getElapsed() const noexcept {
        return elapsed;
    }

    // Emits every change with the state left, an empty text on the first change, and the state entered, after the `exit` of the old state and before the `enter` of the new one.
    core::Signal<std::string_view, std::string_view> stateChanged;

  private:
    std::map<std::string, Callbacks, std::less<>> states;
    std::deque<std::string> pending;
    std::string current;
    std::string previous;

    // The time adds up in 64 bits, since a sum of 32 bits stops growing by the length of a frame after a few days in one state.
    double elapsed = 0.0;
    bool transitioning = false;
};

} // namespace haylen::ai
