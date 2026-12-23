#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3D.hpp"

namespace haylen::graphics3d {

// The fast approximate antialiasing of 3D views, which smooths the edges that one frame shows in one pass over the light of the view, without the history and the motion of temporal antialiasing and without the memory of samples, at the cost of a softer image and of edges thinner than a pixel, which no frame alone shows. The 3D renderer offers one with the default options under the name `fxaa`, and an app adds others with options of their own through `Renderer3D::addAntialiasing`.
class Fxaa3D final : public Antialiasing3D {
  public:
    // The contrast of brightness, as a share of the brightest light around a pixel, under which the pixel holds no edge, the contrast under which dim pixels hold none, and how much a pixel that differs from all its neighbors blends toward them, from 0 to 1.
    struct Options {
        float edgeThreshold = 0.125F;
        float edgeThresholdMin = 0.0312F;
        float subpixel = 0.75F;

        // Throws `std::invalid_argument` for thresholds that are not finite numbers from 0 to 1 or a subpixel share outside 0 to 1.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Fxaa3D(graphics::Device& device);
    Fxaa3D(graphics::Device& device, const Options& options);
    ~Fxaa3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float enlargement) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
