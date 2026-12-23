#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The attributes of the instances of a world and of the copies of its batches in one image of floats, `Mesh3D::kDeformationWidth` texels wide, one texel for each attribute, which the vertex stages of surface and raw shaders read as `haylen/3d/attributes3d.glsl` describes. The attributes of an instance lie one after another, and after them its place in the light map of its material when it asks for one, which `haylen_light_map_place` reads. Those of the copies of a batch lie the same way one copy after another once the copies hold attributes or places of their own.
class InstanceAttributes3D final {
  public:
    // The texture slot of the image, as `haylen/3d/attributes3d.glsl` binds it. The image takes the sampler of single texels of the deformations.
    static constexpr std::size_t kSlot = 22;

    // The first texel of the attributes of an instance or of the first copy of its batch, the count of the attributes of each, whether a place in the light map follows them, and the texels from one copy to the next, 0 while the copies share those of the instance.
    struct Range {
        // The fraction that the count of a record carries for a place in the light map, so the shader reads both from one number.
        static constexpr float kPlacedShare = 0.5F;

        int first = 0;
        int count = 0;
        int step = 0;
        bool placed = false;

        // The count of the attributes as the record of an instance holds it.
        [[nodiscard]] float getRecordCount() const noexcept {
            return static_cast<float>(count) + (placed ? kPlacedShare : 0.0F);
        }

        friend bool operator==(const Range&, const Range&) = default;
    };

    // Takes the attributes of the world once they changed, before the renderer takes the changes of the world, and writes the rows that changed into the image with the frame. Returns the bytes it sends. Throws `std::runtime_error` for more attributes than the images of the device hold.
    std::size_t update(graphics::Device& device, graphics::FrameComposer& composer, const RenderWorld3D& world);

    [[nodiscard]] Range getRange(std::uint32_t place) const noexcept {
        return place < ranges.size() ? ranges[place] : Range{};
    }

    // Whether the last update moved the attributes of an instance in the image, which the records of the instances name.
    [[nodiscard]] bool hasMoved() const noexcept {
        return moved;
    }

    // The image, or none while no instance ever held attributes.
    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }

  private:
    void lay(const RenderWorld3D::Instances& instances, std::uint32_t place);
    void prepareImage(graphics::Device& device, int rows, int maxRows);

    std::vector<Range> ranges;
    std::vector<Range> laidRanges;
    std::vector<math::Vec4> texels;
    std::vector<math::Vec4> laid;
    graphics::GpuObject<gpu::Device::Image> image;
    int imageRows = 0;
    std::uint64_t version = 0;
    bool moved = false;
};

} // namespace haylen::graphics3d
