#pragma once

#include <functional>

#include "haylen/core/ProcessMode.hpp"
#include "haylen/core/ProcessModeSourceClient.hpp"

namespace haylen::core {

// Turns the source of the mode that a timer or a tween of the mode `inherit` follows, which a call of the plugin contract hands over, into the function of the mode that the timer or the tween keeps.
class ParentMode final {
  public:
    // Takes the source, which the function releases once the timer or the tween lets go of it, or returns an empty function for a missing source.
    [[nodiscard]] static std::function<ProcessMode()> follow(ProcessModeSourceClient source);

  private:
    // Releases the source once the last copy of the function goes away.
    class Held final {
      public:
        explicit Held(ProcessModeSourceClient value) noexcept : source(value) {}
        ~Held();

        Held(const Held&) = delete;
        Held& operator=(const Held&) = delete;

        [[nodiscard]] ProcessMode getProcessMode() const noexcept {
            return source.getProcessMode();
        }

      private:
        ProcessModeSourceClient source;
    };
};

} // namespace haylen::core
