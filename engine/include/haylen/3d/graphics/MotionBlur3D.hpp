#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"

namespace haylen::graphics3d {

// The blur of motion of 3D views, which spreads each pixel along the motion of what it shows since the frame before, so each object blurs by its own speed over what lies behind it and the turn of the camera blurs the whole view, as the shutter of a camera does. While the person asked the system for less motion, views show their light without it. The 3D renderer offers one with the default options under the name `motionBlur`.
class MotionBlur3D final : public PostEffect3D {
  public:
    // The share of the motion of a frame that the shutter keeps open, the most a pixel blurs over as a share of the height of the image, and the lookups along the motion, from 4 to 32. Where something moves past what lies beside it a pixel takes about twice as many, along its own motion and along the one that passes it, and an odd count leaves one out of its own.
    struct Options {
        float intensity = 0.5F;
        float maxLength = 0.05F;
        int samples = 12;

        // Throws `std::invalid_argument` for an intensity outside 0 to 1, a length outside 0 to 0.25, or samples outside 4 to 32.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit MotionBlur3D(graphics::Device& device);
    MotionBlur3D(graphics::Device& device, const Options& options);
    ~MotionBlur3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    struct State;
    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
