#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/ViewEffect3D.hpp"

namespace haylen::graphics3d {

// The global illumination of the voxels of 3D views, the light that the surfaces of the world bounce onto one another whether the view sees them or not. The renderer keeps a volume of voxels around the camera, which its surfaces fill with the light that they send out, and at half the size of the view the effect gathers the light that reaches each surface along rays through that volume, each of which stops at the first surface it meets. It writes the images of indirect light and of reflections, which take the place of the light of the sky for the share of the rays that met a surface, and goes under the light that the effects of the screen found, whatever the order in which a camera names them. It runs on the modern tier of a device whose programs make the volume, and no other device runs it. The 3D renderer offers one with the default options under the name `voxelGlobalIllumination`, and an app adds others with options of their own through `Renderer3D::addEffect`.
class VoxelGlobalIllumination3D final : public ViewEffect3D {
  public:
    // The size of the smallest voxels, the distance in front of the camera where the volume has its middle, such as that of a room that the camera sees from outside, and the farthest that light comes from, in meters, the roughness from which a surface takes its whole reflection from the voxels, below which it takes less the smoother it is and 0 for every surface, and the share of the history that each frame keeps. Views of one world whose effects ask for one size share a volume where its middle lies close together for them, and a view takes the smallest size that its effects ask for.
    struct Options {
        static constexpr float kMinVoxelSize = 0.05F;
        static constexpr float kMaxVoxelSize = 4.0F;

        float voxelSize = 0.25F;
        float centerDistance = 0.0F;
        float distance = 50.0F;
        float roughnessFade = 0.2F;
        float history = 0.95F;

        // Throws `std::invalid_argument` for a size of the voxels outside of its limits, a distance of the middle that is not a finite number from 0, a distance that is not a finite number above 0, a fade outside of 0 to 1 and a history that `Denoiser3D::Options::check` refuses.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit VoxelGlobalIllumination3D(graphics::Device& device);
    VoxelGlobalIllumination3D(graphics::Device& device, const Options& options);
    ~VoxelGlobalIllumination3D() override;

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
