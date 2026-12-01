#pragma once

#include <memory>

#include "haylen/3d/graphics/ViewEffect3D.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics3d {

// The ambient occlusion of the surfaces of 3D views, which darkens the ambient and hemisphere light in creases, corners and the gaps between objects, where the surfaces around a point hide much of the sky above it. It measures at half the size of the view how many points spread through the hemisphere above each surface lie behind what the view sees, then blurs that at the size of the view across surfaces of one depth only, so the darkening of one surface never bleeds onto another, and writes the occlusion image of the view. The 3D renderer offers one with the default options under the name `ambientOcclusion`, and an app adds others with options of their own through `Renderer3D::addEffect`.
class AmbientOcclusion3D final : public ViewEffect3D {
  public:
    // The radius in meters within which surfaces hide one another, the strength of the darkening, and the bias, the share of the radius by which a surface must lie in front of a point to hide it, which keeps flat surfaces from darkening themselves.
    struct Options {
        float radius = 0.5F;
        float intensity = 1.0F;
        float bias = 0.05F;

        // Throws `std::invalid_argument` for a radius that is not a finite number above 0, an intensity below 0 and a bias outside 0 to 1.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    AmbientOcclusion3D(graphics::Device& device, core::JobSystem& jobs);
    AmbientOcclusion3D(graphics::Device& device, core::JobSystem& jobs, const Options& options);
    ~AmbientOcclusion3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    bool render(const Surfaces& surfaces) override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
