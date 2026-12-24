#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/ai/Perception.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

class Senses3D;

// The hearing of an agent, an ear on its body that hears the noises of its senses after every step of its world: the noises within `range` meters of the ear and within their own range, whose team shares a bit with `mask`. A noise is as strong as its loudness, fading to nothing at its range. With `occlusion` above zero, a noise whose line to the ear crosses a body that `occluders` names, other than the bodies of the noise and of the ear, loses that share of its strength, so an occlusion of 1 blocks it. Each noise heard is a stimulus of the hearing in its perception. Without a perception of the options, the hearing makes one of its own.
class Hearing3D final {
  public:
    struct Options {
        Body3D body;
        std::shared_ptr<ai::Perception> perception{};
        float range = 30.0F;
        math::Vec3 ear{};
        std::uint32_t mask = ~std::uint32_t{0};
        float occlusion = 0.0F;
        std::uint32_t occluders = ~std::uint32_t{0};
        bool enabled = true;
    };

    // Throws `std::invalid_argument` for a body that is not a live body of the world of the senses, a range that is not a finite number above zero, an ear that is not finite and an occlusion out of 0 to 1, and `std::logic_error` for destroyed senses.
    Hearing3D(Senses3D& owner, Options settings);
    ~Hearing3D();

    Hearing3D(const Hearing3D&) = delete;
    Hearing3D& operator=(const Hearing3D&) = delete;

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
    void setEar(math::Vec3 value);
    void setMask(std::uint32_t value);
    void setOcclusion(float value);
    void setOccluders(std::uint32_t value);

  private:
    friend class Senses3D;

    static void checkRange(float value);
    static void checkOcclusion(float value);
    static void requireRays(const Senses3D& owner, float occlusion);

    // Whether the hearing listens in this step. One whose body is not enabled hears nothing until the body returns.
    [[nodiscard]] bool isListening() const;

    Senses3D* senses = nullptr;
    Options options;

    // The ear in the world in a step and the strength of each noise of the step at the ear, which the step reuses.
    math::Vec3 earPoint;
    std::vector<float> strengths;
};

} // namespace haylen::physics3d
