#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Lifetime.hpp"

namespace haylen::core {

// The requests of the frames of an app that redraws on change, the completeness of the frame that draws, which plugins push from their hooks instead of the engine asking each of them in every frame, the time of the frames that could draw and the markers of the frames, which any thread reads.
class Frames final {
  public:
    // Where the engine is in its frames: the number of the frame that runs, or of the last one that ran, from 1, the interned name of the stage whose hooks run, or 0 between frames, and in `drawn` the number of the last frame that drew, which grows by the skipped frames too and so counts no drawn ones.
    struct Marker {
        std::uint64_t frame = 0;
        HaylenName stage = 0;
        std::uint64_t drawn = 0;
    };

    // Asks an app that redraws on change for the next frame for an owner whose drawing moves by itself, such as a player that plays or a list that glides. The owner asks again in every frame while what it shows moves, and a request whose owner ended before the next frame lapses. Asking allocates nothing once the owners of the requests were seen.
    void requestFrame(const Lifetime& owner);

    // Asks an app that redraws on change for the frame that comes once the seconds of `getTime` passed, for an owner whose drawing changes at a known moment, such as a caret that blinks or a message that leaves after its time, so the frames between draw nothing. An owner holds one such request, at the earliest moment it asked for, which lapses once the frame comes or the owner ends. Asking allocates nothing once the owners of the requests were seen. Throws std::invalid_argument for seconds that are negative or not finite.
    void requestFrameAfter(const Lifetime& owner, double seconds);

    // Marks the frame that draws as incomplete, from a hook of a stage that draws or of the stage `haylen.stage.endFrame`, such as the UI while a picture it shows has not arrived or the 3D graphics while the pipelines of its views compile, so the platform keeps showing its splash screen and an app that redraws on change draws the next frame.
    void markIncomplete() noexcept;

    // Takes the requests that owners made since the last call and the timed requests whose moment came, and returns whether one of their owners lives.
    bool takeRequests() noexcept;

    // Starts the frame that draws as complete, until a hook marks it.
    void beginDrawing() noexcept;

    [[nodiscard]] bool isIncomplete() const noexcept {
        return incomplete;
    }

    // The seconds that the frames which could draw took, without the time of an app that was halted, in the background, covered or without area, so the time of the UI and of the timed requests passes while an app that redraws on change skips the frames that nothing changed in.
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }

    // Moves the markers and the time as the engine starts a frame that takes the seconds and could draw or not, enters the stage of the interned name and ends a frame that drew or not.
    void beginFrame(double seconds, bool drawable) noexcept;
    void enterStage(HaylenName stage) noexcept;
    void endFrame(bool drew) noexcept;

    [[nodiscard]] Marker getMarker() const noexcept;

  private:
    struct Wake {
        Lifetime owner;
        double time = 0.0;
    };

    std::vector<Lifetime> requests;
    std::vector<Wake> wakes;
    double time = 0.0;
    bool incomplete = false;
    std::atomic<std::uint64_t> frame = 0;
    std::atomic<HaylenName> stage = 0;
    std::atomic<std::uint64_t> drawn = 0;
};

} // namespace haylen::core
