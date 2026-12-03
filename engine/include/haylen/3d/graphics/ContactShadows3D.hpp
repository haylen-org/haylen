#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3D.hpp"

namespace haylen::graphics3d {

// The contact shadows of 3D views, the short shadows where a surface meets another, such as the feet of a character on the ground or a cup on a table, which shadow maps miss for want of texels. From each pixel of the view it marches a short ray toward each of the first three lights of the view that ask for contact shadows through the depth that the view sees, and a surface in front of the ray holds back the light of that light at the pixel, fading toward the end of the ray. The starts of the steps move every frame, and a denoiser gathers them over the frames, while a device that draws into no images of half floats takes the steps where they lie. The shadows of each light go into a channel of the occlusion image, which the lit surfaces of the view multiply the direct light of that light by. The 3D renderer offers one with the default options under the name `contactShadows`, and an app adds others with options of their own through `Renderer3D::addEffect`.
class ContactShadows3D final : public ViewEffect3D {
  public:
    // The length of the rays and the thickness that a surface takes behind what the view sees, in meters, and the share of the history that each frame keeps.
    struct Options {
        float length = 0.25F;
        float thickness = 0.1F;
        float history = 0.8F;

        // Throws `std::invalid_argument` for a length or a thickness that is not a finite number above 0 and a history that `Denoiser3D::Options::check` refuses.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit ContactShadows3D(graphics::Device& device);
    ContactShadows3D(graphics::Device& device, const Options& options);
    ~ContactShadows3D() override;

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
