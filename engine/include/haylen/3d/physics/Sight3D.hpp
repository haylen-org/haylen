#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/ai/Perception.hpp"
#include "haylen/math/Segment3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class Senses3D;

// The sight of an agent, an eye on its body that sees the bodies within a cone after every step of its world: within `range` meters of the eye, within `angle` radians around the direction it looks, which is `forward` in the space of the body, and with a clear line from the eye to the middle of their bounds through the bodies that `occluders` names. It sees only the bodies whose category shares a bit with `mask`, and a body it sees stays in view until it passes `loseRange`, so a target at the edge of the range does not flicker. Each body in view is a stimulus of the sight in its perception, with the category of the body as its team. Without a perception of the options, the sight makes one of its own.
class Sight3D final {
  public:
    struct Options {
        Body3D body;
        std::shared_ptr<ai::Perception> perception{};
        float angle = 2.0943951F;
        float range = 20.0F;
        std::optional<float> loseRange{};
        math::Vec3 eye{};
        math::Vec3 forward{0.0F, 0.0F, -1.0F};
        std::uint32_t mask = ~std::uint32_t{0};
        std::uint32_t occluders = ~std::uint32_t{0};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for a body that is not a live body of the world of the senses, an angle that is not above zero and at most two pi, a range that is not a finite number above zero, a lose range below the range, an eye that is not finite and a forward direction that is zero or not finite, and `std::logic_error` for destroyed senses.
    Sight3D(Senses3D& owner, Options settings);
    ~Sight3D();

    Sight3D(const Sight3D&) = delete;
    Sight3D& operator=(const Sight3D&) = delete;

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
    [[nodiscard]] std::span<const Body3D> getVisible() const noexcept {
        return visible;
    }

    // Each setter throws as the constructor does for its value, and the sight looks with it at the next step.
    void setEnabled(bool value);
    void setAngle(float value);
    void setRange(float value);
    void setLoseRange(std::optional<float> value);
    void setEye(math::Vec3 value);
    void setForward(math::Vec3 value);
    void setMask(std::uint32_t value);
    void setOccluders(std::uint32_t value);

    // Fills `lines` with the outline of the cone as the eye stands now, from the eye to the rim at the range and around the rim in `rimSegments` lines, and a line from the eye to each body in view, such as to draw the sight while tuning it. Throws `std::logic_error` once the body of the sight is gone.
    void getDebugLines(std::vector<math::Segment3D>& lines, std::size_t rimSegments = 24) const;

  private:
    friend class Senses3D;

    // A body that the broad phase found near the eye, with the middle of its bounds and its category.
    struct Candidate {
        std::uint64_t id = 0;
        math::Vec3 point;
        std::uint32_t team = 0;
        bool visible = false;
    };

    static void checkAngle(float value);
    static void checkRange(float value);
    void checkLoseRange(std::optional<float> value) const;

    // Whether the sight looks in this step. One whose body is not enabled sees nothing until the body returns.
    [[nodiscard]] bool isLooking() const;
    [[nodiscard]] float getReach() const noexcept;
    [[nodiscard]] bool wasVisible(std::uint64_t id) const noexcept;

    Senses3D* senses = nullptr;
    Options options;
    std::vector<Body3D> visible;

    // What the sight reads in a step: its eye and the direction it looks in the world, the bodies near the eye and the ids of the bodies in view, sorted, which the step reuses.
    math::Vec3 eyePoint;
    math::Vec3 lookDirection;
    std::vector<std::uint64_t> nearby;
    std::vector<Candidate> candidates;
    std::vector<std::uint64_t> visibleIds;
};

} // namespace haylen::physics3d
