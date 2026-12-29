#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"

namespace haylen::graphics3d {

// The shafts of light over 3D views, the rays that a bright light casts through a dusty or hazy air past the edges of what hides it, for each directional, spot or point light of the world that asks for them with `lightShafts`. The open sky around the light gives off a glow that fades over its radius from the place of the light, where no surface hides the light: for a directional light where no surface drew, and for a point or spot light where the surfaces lie past it. Each pixel gathers that glow along the line toward the light, with a weight that fades smoothly toward the light, so the edges of what hides the light cast rays, and the shafts take the color of the light, as bright as the light that reaches the camera. The 3D renderer offers one with the default options under the name `lightShafts`.
class LightShafts3D final : public PostEffect3D {
  public:
    // The share of the light that the shafts add to the view, the radius of the glow of the sky around a light as a share of the height of the view, and the share of the way from each pixel toward the light over which the weight of the glow it gathers fades to about a twentieth.
    struct Options {
        float intensity = 1.0F;
        float radius = 0.25F;
        float length = 0.8F;

        // Throws `std::invalid_argument` for an intensity that is not a finite number of at least 0, a radius that is not a finite number above 0, or a length that is not a share above 0 and of at most 1.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit LightShafts3D(graphics::Device& device);
    LightShafts3D(graphics::Device& device, const Options& options);
    ~LightShafts3D() override;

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
