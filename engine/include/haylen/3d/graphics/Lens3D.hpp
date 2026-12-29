#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"

namespace haylen::graphics3d {

// The marks that a real lens and film leave on 3D views, in one pass: the bend of a lens, which bulges the image out or pinches it in toward its edges and scales it to fill the view again, the split of the colors toward the edges, a sharpening of edges, the darkened corners of a vignette and the grain of film, which changes in every frame unless the person asked the system for less motion. The 3D renderer offers one with the default options, which change nothing, under the name `lens`.
class Lens3D final : public PostEffect3D {
  public:
    // The split of the colors at the corners as a share of half the height of the image, the bend from -0.9, which bulges the image out, to 0.9, which pinches it in, the share of sharpening from 0 to 1, the darkening of the vignette from 0 to 1 with the share of the way from the middle of each edge that it fades over and how round it is, from the shape of the image at 0 to a circle at 1, and the strength of the grain from 0 to 1 with its size in pixels.
    struct Options {
        float chromaticAberration = 0.0F;
        float distortion = 0.0F;
        float sharpen = 0.0F;
        float vignette = 0.0F;
        float vignetteSmoothness = 0.5F;
        float vignetteRoundness = 0.0F;
        float grain = 0.0F;
        float grainSize = 1.5F;

        // Throws `std::invalid_argument` for an option outside its range or that is not a finite number.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Lens3D(graphics::Device& device);
    Lens3D(graphics::Device& device, const Options& options);
    ~Lens3D() override;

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
