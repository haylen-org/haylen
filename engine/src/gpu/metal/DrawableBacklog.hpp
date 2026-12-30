#pragma once

#include <algorithm>
#include <chrono>

namespace haylen::gpu::metal {

// Finds out that the frames of the window reach the screen one refresh later than they could. The frames start at the refreshes of the display, and the thread rests between the end of one and the start of the next. A frame that comes late takes that rest away: the next frame finds every drawable taken, waits for the one that the display gives back at the next refresh, and ends as the frame after it is due, which waits in turn. Nothing ends that by itself, so the input of every later frame shows one refresh later. In that state a frame waits longer for its drawable than the thread rested before it, while the GPU has nothing left to draw. One refresh without a frame gives the thread its rest back, and the screen changes in it too, since the display shows a drawable that waited.
// An app whose work on the processor takes about a whole refresh falls back into that state by itself, so a frame left out buys it nothing and costs a picture. The rule therefore measures how long each one helped, and waits longer before the next after one that did not. A thread that works for less than two fifths of the time between two frames is behind only because of late frames, such as the first ones of a scene, so it waits a small part of that pause.
class DrawableBacklog final {
  public:
    using Duration = std::chrono::steady_clock::duration;

    // The frames in a row that wait longer than the thread rests before one is left out, so a single late drawable costs no frame.
    static constexpr int kFrames = 3;

    // The frames until the next late state that a frame left out has to buy to count as help, less than a second at 60 refreshes, so an app with one late frame in every second gets each of them back.
    static constexpr int kHelped = 50;

    // The frames until another one may be left out after one that did not help. Each further one that does not help doubles them up to the longest pause, and each one that helps halves them, so an app loses no more than about one picture in a hundred.
    static constexpr int kPause = 240;
    static constexpr int kLongestPause = 1920;

    // The part of that pause that an app waits whose thread is free for most of the time, half a second at 60 refreshes after the first one that did not help.
    static constexpr int kFreeShare = 8;

    // Counts a frame by its wait for its drawable, by the rest of the thread before it and by the time since the last frame got its drawable, with whether the GPU had finished every earlier frame as the wait ended, since a GPU that is slow holds the drawables as well and still draws the last frame then.
    void count(Duration wait, Duration rest, Duration interval, bool gpuIdle) noexcept {
        const bool late = wait > rest && gpuIdle;
        const bool free = (wait + rest) * 5 > interval * 3;
        waited = late ? std::min(waited + 1, kFrames) : 0;
        waitedFree = late && free ? std::min(waitedFree + 1, kFrames) : 0;
        passed = std::min(passed + 1, kLongestPause);
        behind = behind || waited == kFrames;
        if (!behind) {
            calm = std::min(calm + 1, kHelped);
        }
    }

    // Whether the app leaves out the frame of this refresh. The player asks once as each frame starts, and a frame that then draws nothing into the window counts nothing, so it changes no pause.
    [[nodiscard]] bool leaveOut() noexcept {
        if (waited < kFrames) {
            return false;
        }

        waited = 0;
        const int wait = waitedFree == kFrames ? pause / kFreeShare : pause;
        if (passed < wait) {
            return false;
        }

        const int shorter = pause > kPause ? pause / 2 : 0;
        const int longer = std::clamp(pause * 2, kPause, kLongestPause);
        pause = calm == kHelped ? shorter : longer;
        passed = 0;
        calm = 0;
        behind = false;
        return true;
    }

  private:
    int waited = 0;

    // The frames in a row that waited while the thread was free for most of the time.
    int waitedFree = 0;

    // The frames since the last one left out, and how many of them the next one has to wait for.
    int passed = kLongestPause;
    int pause = 0;

    // The frames from the last one left out until the frames came late again, and whether they did.
    int calm = kHelped;
    bool behind = false;
};

} // namespace haylen::gpu::metal
