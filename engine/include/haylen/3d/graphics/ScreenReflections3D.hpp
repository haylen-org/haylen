#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3D.hpp"

namespace haylen::graphics3d {

// The reflections of the screen of 3D views, which show what a view sees in the surfaces that mirror it, such as a polished floor or a puddle. At half the size of the view it marches a ray from each surface smoother than the most rough along its reflection, spread by its roughness, through the depth that the view sees, and where the ray meets a surface that faces it, takes the light that the view drew there in the frame before. A denoiser gathers the rays over the frames and blurs them across surfaces of one depth, and the result goes into the image of reflections, which replaces the reflection of the sky of the lit surfaces by the share that the rays found, fading near the edges of the view, toward the end of the rays and toward the most rough. Where a ray finds nothing, a surface keeps reflecting the sky. The 3D renderer offers one with the default options under the name `screenReflections`, and an app adds others with options of their own through `Renderer3D::addEffect`.
class ScreenReflections3D final : public ViewEffect3D {
  public:
    // The farthest a ray travels and the thickness that a surface takes behind what the view sees, in meters, the roughness from which surfaces reflect only the sky, and the share of the history that each frame keeps.
    struct Options {
        float distance = 10.0F;
        float thickness = 0.3F;
        float maxRoughness = 0.6F;
        float history = 0.9F;

        // Throws `std::invalid_argument` for a distance or a thickness that is not a finite number above 0, a roughness outside 0 to 1 and a history that `Denoiser3D::Options::check` refuses.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit ScreenReflections3D(graphics::Device& device);
    ScreenReflections3D(graphics::Device& device, const Options& options);
    ~ScreenReflections3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Outputs getOutputs(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    bool render(const Surfaces& surfaces) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
