#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/ai/Perception.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class Senses2D;

// The hearing of an agent, an ear on its body that hears the noises of its senses after every step of its world: the noises within `range` world units of the ear and within their own range, whose team shares a bit with `mask`. A noise is as strong as its loudness, fading to nothing at its range. With `occlusion` above zero, a noise whose line to the ear crosses a shape whose category shares a bit with `occluders`, other than the shapes of the bodies of the noise and of the ear, loses that share of its strength, so an occlusion of 1 blocks it. Each noise heard is a stimulus of the hearing in its perception. Without a perception of the options, the hearing makes one of its own.
class Hearing2D final {
  public:
    struct Options {
        Body2D body;
        std::shared_ptr<ai::Perception> perception{};
        float range = 500.0F;
        math::Vec2 ear{};
        std::uint32_t mask = ~std::uint32_t{0};
        float occlusion = 0.0F;
        std::uint32_t occluders = ~std::uint32_t{0};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for a body that is not a live body of the world of the senses, a range that is not a finite number above zero, an ear that is not finite and an occlusion out of 0 to 1, and `std::logic_error` for destroyed senses.
    Hearing2D(Senses2D& owner, Options settings);
    ~Hearing2D();

    Hearing2D(const Hearing2D&) = delete;
    Hearing2D& operator=(const Hearing2D&) = delete;

    // Stops the hearing at once, before the object goes. Destroying a destroyed hearing does nothing.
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

    // Each setter throws as the constructor does for its value.
    void setEnabled(bool value);
    void setRange(float value);
    void setEar(math::Vec2 value);
    void setMask(std::uint32_t value);
    void setOcclusion(float value);
    void setOccluders(std::uint32_t value);

  private:
    friend class Senses2D;

    static void checkRange(float value);
    static void checkOcclusion(float value);
    static void requireRays(const Senses2D& owner, float occlusion);

    // Whether the hearing listens in this step. One whose body is not enabled hears nothing until the body returns.
    [[nodiscard]] bool isListening() const;

    Senses2D* senses = nullptr;
    Options options;

    // The ear in the world in a step and the strength of each noise of the step at the ear, which the step reuses.
    math::Vec2 earPoint;
    std::vector<float> strengths;
};

} // namespace haylen::physics2d
