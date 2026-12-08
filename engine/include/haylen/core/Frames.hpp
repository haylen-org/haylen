#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The requests of the frames of an app that redraws on change, the completeness of the frame that draws, which plugins push from their hooks instead of the engine asking each of them in every frame, and the markers of the frames, which any thread reads.
class Frames final {
  public:
    // Where the engine is in its frames: the number of the frame that runs, or of the last one that ran, from 1, the interned name of the stage whose hooks run, or 0 between frames, and the number of the last frame that drew.
    struct Marker {
        std::uint64_t frame = 0;
        HaylenName stage = 0;
        std::uint64_t drawn = 0;
    };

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

    // Moves the markers as the engine starts a frame, enters the stage of the interned name and ends a frame that drew or not.
    void beginFrame() noexcept;
    void enterStage(HaylenName stage) noexcept;
    void endFrame(bool drew) noexcept;

    [[nodiscard]] Marker getMarker() const noexcept;

  private:
    std::vector<Lifetime> requests;
    bool incomplete = false;
    std::atomic<std::uint64_t> frame = 0;
    std::atomic<HaylenName> stage = 0;
    std::atomic<std::uint64_t> drawn = 0;
};

} // namespace haylen::core
