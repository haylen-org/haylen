#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/ai/Perception.hpp"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class Senses2D;

// The sight of an agent, an eye on its body that sees the bodies within a cone after every step of its world: within `range` world units of the eye, within `angle` radians around the direction it looks, which is `forward` in the space of the body, and with a clear line from the eye to the middle of their bounds through the shapes whose category shares a bit with `occluders`. It sees only the bodies with a shape whose category shares a bit with `mask`, and a body it sees stays in view until it passes `loseRange`, so a target at the edge of the range does not flicker. Each body in view is a stimulus of the sight in its perception, with the category of the shape the broad phase found as its team. Without a perception of the options, the sight makes one of its own.
class Sight2D final {
  public:
    struct Options {
        Body2D body;
        std::shared_ptr<ai::Perception> perception{};
        float angle = 2.0943951F;
        float range = 300.0F;
        std::optional<float> loseRange{};
        math::Vec2 eye{};
        math::Vec2 forward{1.0F, 0.0F};
        std::uint32_t mask = ~std::uint32_t{0};
        std::uint32_t occluders = ~std::uint32_t{0};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for a body that is not a live body of the world of the senses, an angle that is not above zero and at most two pi, a range that is not a finite number above zero, a lose range below the range, an eye that is not finite and a forward direction that is zero or not finite, and `std::logic_error` for destroyed senses.
    Sight2D(Senses2D& owner, Options settings);
    ~Sight2D();

    Sight2D(const Sight2D&) = delete;
    Sight2D& operator=(const Sight2D&) = delete;

    // Stops the sight at once, before the object goes. Destroying a destroyed sight does nothing.
    void destroy() noexcept;
    [[nodiscard]] bool isValid() const noexcept {
        return senses != nullptr;
    }

    [[nodiscard]] const Options& getOptions() const noexcept {
        return options;
    }
    [[nodiscard]] const std::shared_ptr<ai::Perception>& getPerception() const noexcept {
        return options.perception;
    }

    // The bodies in view after the last step, in the order the broad phase found them.
    [[nodiscard]] std::span<const Body2D> getVisible() const noexcept {
        return visible;
    }

    // Each setter throws as the constructor does for its value, and the sight looks with it at the next step.
    void setEnabled(bool value);
    void setAngle(float value);
    void setRange(float value);
    void setLoseRange(std::optional<float> value);
    void setEye(math::Vec2 value);
    void setForward(math::Vec2 value);
    void setMask(std::uint32_t value);
    void setOccluders(std::uint32_t value);

    // Draws into a debug drawing the cone as the eye stands now, its two edges and the arc of its range, and a line from the eye to each body in view, with lines that keep the same width on the screen at any zoom, such as to tune the sight. Throws `std::logic_error` once the body of the sight is gone.
    void debugDraw(const debug::DebugDrawClient& target) const;

  private:
    friend class Senses2D;

    // A body that the broad phase found near the eye, with the middle of its bounds and the category of its shape.
    struct Candidate {
        std::uint64_t id = 0;
        math::Vec2 point;
        std::uint32_t team = 0;
        bool visible = false;
    };

    static constexpr float kLineWidth = 1.5F;
    static const math::Color kConeColor;
    static const math::Color kSeenColor;

    static void checkAngle(float value);
    static void checkRange(float value);
    void checkLoseRange(std::optional<float> value) const;

    // Whether the sight looks in this step. One whose body is not enabled sees nothing until the body returns.
    [[nodiscard]] bool isLooking() const;
    [[nodiscard]] float getReach() const noexcept;
    [[nodiscard]] bool wasVisible(std::uint64_t id) const noexcept;

    Senses2D* senses = nullptr;
    Options options;
    std::vector<Body2D> visible;

    // What the sight reads in a step: its eye and the direction it looks in the world, the bodies near the eye and the handles of the bodies in view, sorted, which the step reuses.
    math::Vec2 eyePoint;
    math::Vec2 lookDirection;
    std::vector<Simulation2D::Nearby> nearby;
    std::vector<Candidate> candidates;
    std::vector<std::uint64_t> visibleIds;
};

} // namespace haylen::physics2d
