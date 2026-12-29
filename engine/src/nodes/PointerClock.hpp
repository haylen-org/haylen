#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/input/GestureRecognizer.hpp"
#include "haylen/input/PressSeries.hpp"

namespace haylen::nodes {

// The time and the frame that the pointers over the trees of one dimension share, with the settings of the gestures, the points that a finger travels before it drags and the pixels in a point of the screen, which tells the pointers of every tree that a frame starts.
class PointerClock final {
  public:
    // The pointers over the nodes of one tree, which bring their long presses and end what went off as a frame starts.
    class Follower {
      public:
        virtual ~Follower() = default;
        virtual void update() = 0;
    };

    // Tells the follower of every frame until it is gone.
    void add(const std::shared_ptr<Follower>& follower);

    // Starts a frame after the seconds. A failure of a listener reaches the caller once the pointers of every tree ran.
    void beginFrame(double elapsed, const input::GestureRecognizer::Settings& gestures, float slopPoints, float pixels);

    [[nodiscard]] double getSeconds() const noexcept {
        return seconds;
    }
    [[nodiscard]] std::uint64_t getFrame() const noexcept {
        return frame;
    }
    [[nodiscard]] float getLongPressDuration() const noexcept {
        return longPressDuration;
    }
    [[nodiscard]] const input::PressSeries& getPressSeries() const noexcept {
        return pressSeries;
    }
    [[nodiscard]] float getSlopPoints() const noexcept {
        return slop;
    }
    [[nodiscard]] float getPixelsPerPoint() const noexcept {
        return pixelsPerPoint;
    }

  private:
    std::vector<std::weak_ptr<Follower>> followers;

    // The followers that a frame tells, since a listener may add a tree.
    std::vector<std::shared_ptr<Follower>> telling;
    double seconds = 0.0;
    std::uint64_t frame = 0;
    float longPressDuration = 0.0F;
    input::PressSeries pressSeries{};
    float slop = 0.0F;
    float pixelsPerPoint = 1.0F;
};

} // namespace haylen::nodes
