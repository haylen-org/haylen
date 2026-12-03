#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3D.hpp"

namespace haylen::graphics3d {

// The global illumination of the screen of 3D views, the light that the surfaces a view sees bounce onto one another, such as the red of a wall on the floor beside it. At half the size of the view it marches a ray from each surface into a direction spread over its hemisphere by the cosine, through the depth that the view sees, and where the ray meets a surface that faces it, takes the light that the view drew there in the frame before. A denoiser gathers the rays over the frames and blurs them across surfaces of one depth, and the result goes into the image of indirect light, which the lit surfaces of the view add to their diffuse light, taking the light of the sky only for the share of the rays that met nothing. It runs on the modern tier, and on the portable tier it is a fallback that writes nothing, so the surfaces take the light of the sky alone. The 3D renderer offers one with the default options under the name `screenGlobalIllumination`, and an app adds others with options of their own through `Renderer3D::addEffect`.
class ScreenGlobalIllumination3D final : public ViewEffect3D {
  public:
    // The farthest a ray travels and the thickness that a surface takes behind what the view sees, in meters, and the share of the history that each frame keeps.
    struct Options {
        float distance = 2.0F;
        float thickness = 0.3F;
        float history = 0.95F;

        // Throws `std::invalid_argument` for a distance or a thickness that is not a finite number above 0 and a history that `Denoiser3D::Options::check` refuses.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit ScreenGlobalIllumination3D(graphics::Device& device);
    ScreenGlobalIllumination3D(graphics::Device& device, const Options& options);
    ~ScreenGlobalIllumination3D() override;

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
