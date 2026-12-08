#pragma once

#include <vector>

#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The requests of the frames of an app that redraws on change and the completeness of the frame that draws, which plugins push from their hooks instead of the engine asking each of them in every frame.
class Frames final {
  public:
    // Asks an app that redraws on change for the next frame for an owner whose drawing moves by itself, such as a player that plays or a list that glides. The owner asks again in every frame while what it shows moves, and a request whose owner ended before the next frame lapses. Asking allocates nothing once the owners of the requests were seen.
    void requestFrame(const Lifetime& owner);

    // Marks the frame that draws as incomplete, from a hook of a stage that draws, such as the UI while a picture it shows has not arrived, so the platform keeps showing its splash screen and an app that redraws on change draws the next frame.
    void markIncomplete() noexcept;

    // Takes the requests that owners made since the last call and returns whether one of their owners lives.
    bool takeRequests() noexcept;

    // Starts the frame that draws as complete, until a hook marks it.
    void beginDrawing() noexcept;

    [[nodiscard]] bool isIncomplete() const noexcept {
        return incomplete;
    }

  private:
    std::vector<Lifetime> requests;
    bool incomplete = false;
};

} // namespace haylen::core
