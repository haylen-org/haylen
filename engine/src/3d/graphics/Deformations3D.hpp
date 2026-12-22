#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The palettes and the morph weights of the deformed instances of a world in one image of floats, `Mesh3D::kDeformationWidth` texels wide, which the vertex stages of 3D read as `haylen/deform3d.glsl` describes. Each deformed instance takes a directory texel and two blocks of texels after it, each block the rows of the matrix of each joint as three texels, or the real and the dual part of its dual quaternion and a texel that nothing reads for an instance whose skin bends by dual quaternions, and then the weights, four to a texel. The blocks take turns, so a new palette or new weights go into the block that the instance does not show, and the other block keeps those of the frame before, which the motion of the G-buffer reads. The directory names the first texels of the palette and the weights of this frame and of the frame before, the first texel of a palette of dual quaternions as a negative number, and the record of the instance names its directory, so a change of the palette or the weights leaves the records of the instance and of the copies of its batch as they are. The image keeps a copy on the CPU and sends the rows that changed once a frame.
class Deformations3D final {
  public:
    // Takes the palettes and the weights of the deformed instances of the world that changed, before the renderer takes the changes of the world, which the teleports of the instances are part of, and writes the rows that changed into the image with the frame. Returns the bytes it sends. Allocates nothing while the deformed instances and the image keep their size. Throws `std::runtime_error` for more palettes and weights than the images of the device hold.
    std::size_t update(graphics::Device& device, graphics::FrameComposer& composer, const RenderWorld3D& world);

    // The texel of the directory of the instance at a place of the world, which its record holds, 0 for an instance that the image does not deform.
    [[nodiscard]] int getDirectory(std::uint32_t place) const noexcept {
        return place < directories.size() ? directories[place] : 0;
    }
    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }

    // Whether the last update changed a palette or weights of an instance, and whether it laid the blocks out again, which moves the directories that the records of the deformed instances name.
    [[nodiscard]] bool hasChanged() const noexcept {
        return changed;
    }
    [[nodiscard]] bool hasMoved() const noexcept {
        return moved;
    }

  private:
    // What the image holds for the instance of a slot of the world: the generation of the slot, 0 for none, its directory texel, the texels of one block, the block it shows, the version of its palette and weights there, and whether each block holds dual quaternions.
    struct Entry {
        std::uint32_t generation = 0;
        int first = 0;
        int texels = 0;
        int shown = 0;
        std::uint32_t version = 0;
        std::array<bool, 2> dualQuaternions{};
    };

    [[nodiscard]] static int getBlockTexels(const Mesh3D& mesh) noexcept;
    [[nodiscard]] bool needsLayout(const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places) const noexcept;
    void lay(const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places, int maxRows);
    static void writeBlock(std::span<float> values, const RenderWorld3D::Instances& instances, std::uint32_t place, int first) noexcept;

    // Writes the dual quaternion of the rotation and the translation of the matrix of each joint over its rows, the rotation of the matrix with its axes made of length one.
    static void writeDualQuaternions(std::span<float> rows) noexcept;
    static void writeDirectory(std::span<float> values, const Entry& entry, int joints, bool turned) noexcept;
    void prepareImage(graphics::Device& device, int maxRows);
    void markRows(int first, int count) noexcept;

    std::vector<Entry> entries;
    std::vector<int> directories;
    std::vector<float> texels;
    std::vector<float> laid;
    std::size_t laidCount = 0;
    graphics::GpuObject<gpu::Device::Image> image;
    int imageRows = 0;
    int dirtyFirst = 0;
    int dirtyEnd = 0;
    bool changed = false;
    bool moved = false;
};

} // namespace haylen::graphics3d
