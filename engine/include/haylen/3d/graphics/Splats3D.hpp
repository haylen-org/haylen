#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

// Shared handle to a cloud of gaussian splats on the GPU, such as a capture of a real place, which an instance of a render world draws with `RenderWorld3D::setSplats`. The renderer draws each splat as the ellipse that its ellipsoid of a gaussian covers on the screen, in the color of its spherical harmonics in the direction that the eye sees it from, without the lights of the world, and blends the splats from the farthest to the nearest for every view in the color space of the cloud, before the cloud covers what lies behind it as light of the view. A cloud casts no shadow. The images of the cloud keep each splat in 40 bytes and its higher harmonics in 1 byte for each number, which is 88 bytes for a splat of degree 3 and 112 for one of degree 4. They go back to the GPU device after the last handle goes away.
class Splats3D final {
    struct State;

  public:
    struct Options {
        std::string_view label{};
    };

    // The images that the programs of the renderer read the splats from: the center of each splat with the radius of its cutoff, its rotation, its scale with the reach of its higher harmonics and the color of its first harmonic with its opacity in three texels, and its higher harmonics as bytes of that reach.
    struct Images {
        graphics::Texture centers;
        graphics::Texture shapes;
        graphics::Texture harmonics;
    };

    // The texels in a row of the images of a cloud, and the rows of a layer of the images that hold several texels for each splat.
    static constexpr int kImageSize = 2048;
    static constexpr int kShapeTexels = 3;

    Splats3D() = default;

    // Makes a cloud in steps, so the frame thread does no work for each splat and a large cloud spreads its images over frames.
    class Upload final {
      public:
        // Validates the data and packs the images of the cloud, on any thread, and keeps nothing of `data`. Throws as `create` does.
        Upload(const SplatData3D& data, const gpu::Device::Capabilities& capabilities, const Options& options);

        // Makes the next image of the cloud on the frame thread, and returns true once nothing is left, and true again for every later call.
        bool step(graphics::Device& device);

        // The cloud, once every step ran. Throws `std::logic_error` while steps are left.
        [[nodiscard]] Splats3D finish();

      private:
        // How many steps the images take, one for each image and one for what stands for the cloud among the instances.
        static constexpr int kSteps = 4;

        std::shared_ptr<State> made;
        std::string label;
        std::vector<math::Vec4> centers;
        std::vector<std::uint16_t> shapes;
        std::vector<std::uint8_t> harmonics;
        bool sorts = false;
        int steps = 0;
    };

    // Makes the cloud in one go on the frame thread. Throws `std::invalid_argument` as `SplatData3D::validate` does, and `std::runtime_error` for a device that samples no images of floats or of half floats, or for a cloud larger than the images of the device hold.
    [[nodiscard]] static Splats3D create(graphics::Device& device, const SplatData3D& data, const Options& options);
    [[nodiscard]] static Splats3D create(graphics::Device& device, const SplatData3D& data);

    [[nodiscard]] bool isValid() const noexcept {
        return state != nullptr;
    }

    // The splats of the cloud, the degree of their spherical harmonics, their color space and the box around them out to their cutoff in the space of the cloud.
    [[nodiscard]] std::size_t size() const;
    [[nodiscard]] int getDegree() const;
    [[nodiscard]] SplatData3D::ColorSpace getColorSpace() const;
    [[nodiscard]] const math::Box3D& getBounds() const;

    // The mesh and the material that stand for the cloud among the instances of a render world, which only bound it and place it among the blended surfaces, since the renderer draws the splats from the images.
    [[nodiscard]] const Mesh3D& getMesh() const;
    [[nodiscard]] const Material3D& getMaterial() const;

    // The images of the cloud, the texels that the higher harmonics of each splat take, and the centers of the splats with the radii of their cutoffs, which stay on the CPU only for a device that sorts no splats with compute programs.
    [[nodiscard]] const Images& getImages() const;
    [[nodiscard]] int getHarmonicTexels() const;
    [[nodiscard]] std::span<const math::Vec4> getCenters() const;

    [[nodiscard]] bool operator==(const Splats3D& other) const noexcept {
        return state == other.state;
    }

  private:
    explicit Splats3D(std::shared_ptr<State> value) noexcept : state(std::move(value)) {}

    [[nodiscard]] const State& getState() const;
    static void checkDevice(const gpu::Device::Capabilities& capabilities, std::size_t count, int harmonicTexels);
    [[nodiscard]] static std::vector<math::Vec4> packCenters(const SplatData3D& data);
    [[nodiscard]] static std::vector<std::uint16_t> packShapes(const SplatData3D& data, std::size_t texels);
    [[nodiscard]] static std::vector<std::uint8_t> packHarmonics(const SplatData3D& data, int harmonicTexels, std::size_t texels);
    [[nodiscard]] static float getReach(const SplatData3D& data, std::size_t splat);
    [[nodiscard]] static graphics::Texture makeLayers(graphics::Device& device, std::size_t texels, gpu::Device::PixelFormat format, std::span<const std::byte> bytes);
    [[nodiscard]] static std::size_t getLayerTexels(std::size_t texels) noexcept;
    [[nodiscard]] static int getRows(std::size_t texels) noexcept;
    [[nodiscard]] static Mesh3D makeMesh(graphics::Device& device, const math::Box3D& bounds, std::string_view label);
    [[nodiscard]] static Material3D makeMaterial();

    std::shared_ptr<State> state;
};

} // namespace haylen::graphics3d
