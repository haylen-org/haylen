#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The palettes and the morph weights of the deformed instances of a world in one image of floats, `Mesh3D::kDeformationWidth` texels wide, which the vertex stages of 3D read as `haylen/3d/deform3d.glsl` describes. Each deformed instance takes two directory texels and two blocks of texels after them, each block the rows of the matrix of each joint as three texels, or the real and the dual part of its dual quaternion and a texel that nothing reads for an instance whose skin bends by dual quaternions, and then the weights, four to a texel. The blocks take turns, so a new palette or new weights go into the block that the instance does not show, and the other block keeps those of the frame before, which the motion of the G-buffer reads. The first directory texel names the first texels of the palette and the weights of this frame and of the frame before, the first texel of a palette of dual quaternions as a negative number, and the second names the first vertex of the instance in the storage buffer of bent positions and the count of its vertices, and the record of the instance names its first directory texel, so a change of the palette or the weights leaves the records of the instance and of the copies of its batch as they are. The image keeps a copy on the CPU and sends the rows that changed once a frame. On a device that bends deformed instances in compute programs, `MeshDeformation3D::preskins`, the storage buffer holds the positions of every deformed instance, three floats for each vertex, and each instance that casts shadows is bent there by the program `preskin3d` in the frames where its palette or its weights changed, once for every shadow map that it casts into. An instance of a mesh made with the option `motion` holds the weight 0 and then the weight 1 of the one target of its mesh, of which this frame reads the first and the frame before the second while the vertices move, and its shadows read its vertices as they are.
class Deformations3D final {
  public:
    // The texture slots of the image of the world and of the deformation image of the mesh, the slot of their sampler, and the storage slot of the bent positions in the vertex stages, as `haylen/3d/deform3d.glsl` binds them.
    static constexpr std::size_t kWorldSlot = 20;
    static constexpr std::size_t kMeshSlot = 21;
    static constexpr std::size_t kSamplerSlot = 10;
    static constexpr std::size_t kPositionsStorage = 4;

    // Takes the palettes and the weights of the deformed instances of the world that changed, before the renderer takes the changes of the world, which the teleports of the instances are part of, and writes the rows that changed into the image with the frame. With `preskins`, it also lists the instances that cast shadows whose positions `preskin` bends in the frame. Returns the bytes it sends. Allocates nothing while the deformed instances and the image keep their size. Throws `std::runtime_error` for more palettes and weights than the images of the device hold, and with `preskins` for more vertices than its storage buffers hold and for a mesh with more vertices than one dispatch of the device bends.
    std::size_t update(graphics::Device& device, graphics::FrameComposer& composer, const RenderWorld3D& world, bool preskins);

    // Bends the positions of the instances that the last update listed in a compute pass of the frame, through the compute pipeline of the program `preskin3d`, before any shadow map draws, and forgets them, so a second call does nothing, while an instance that a frame lists without bending it stays listed in the next update.
    void preskin(graphics::Device& device, graphics::FrameComposer& composer, gpu::Device::Pipeline pipeline);

    // The texel of the directory of the instance at a place of the world, which its record holds, 0 for an instance that the image does not deform.
    [[nodiscard]] int getDirectory(std::uint32_t place) const noexcept {
        return place < directories.size() ? directories[place] : 0;
    }
    [[nodiscard]] gpu::Device::Image getImage() const noexcept {
        return image.get();
    }

    // The storage buffer of the bent positions of the deformed instances, which the shadow maps of a device that bends them read.
    [[nodiscard]] const graphics::Buffer& getPositions() const noexcept {
        return positions;
    }

    // Whether the last update changed a palette or weights of an instance, and whether it laid the blocks out again, which moves the directories that the records of the deformed instances name.
    [[nodiscard]] bool hasChanged() const noexcept {
        return changed;
    }
    [[nodiscard]] bool hasMoved() const noexcept {
        return moved;
    }

  private:
    // What the image holds for the instance of a slot of the world: the generation of the slot, 0 for none, its first directory texel, the texels of one block, the block it shows, the version of its palette and weights there, whether each block holds dual quaternions, its first vertex in the storage buffer of bent positions with the count of its vertices and the version of the mesh that holds them, the version of the palette and the weights that its bent positions hold, or nothing while they hold none, and the layout that placed its blocks, which is an older one for an instance that no longer deforms.
    struct Entry {
        std::uint32_t generation = 0;
        int first = 0;
        int texels = 0;
        int shown = 0;
        std::uint32_t version = 0;
        std::array<bool, 2> dualQuaternions{};
        std::uint32_t firstVertex = 0;
        std::uint32_t vertexCount = 0;
        std::uint32_t meshVersion = 0;
        std::optional<std::uint32_t> bent{};
        std::uint32_t layout = 0;
    };

    // An instance that the next compute pass bends: the slot of its entry with the version of the palette and the weights that it bends by, its first directory texel, the workgroups of its vertices and the deformation image of its mesh.
    struct Bend {
        std::uint32_t slot = 0;
        std::uint32_t version = 0;
        int directory = 0;
        int groups = 0;
        gpu::Device::Image mesh{};
    };

    // The texels of the directory of each instance, the invocations of a workgroup of the program `preskin3d`, and the slots of its uniform block and of the storage buffer that it writes.
    static constexpr int kDirectoryTexels = 2;
    static constexpr std::uint32_t kWorkgroupSize = 64;
    static constexpr std::size_t kParamsBlock = 0;
    static constexpr std::size_t kBentStorage = 0;

    [[nodiscard]] static int getBlockTexels(const Mesh3D& mesh) noexcept;
    [[nodiscard]] static std::uint32_t countBentVertices(const Mesh3D& mesh) noexcept;
    [[nodiscard]] static std::uint32_t getShape(const Mesh3D& mesh) noexcept;
    [[nodiscard]] bool needsLayout(const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places) const noexcept;
    void lay(graphics::Device& device, const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places, int maxRows, bool preskins);
    void listBends(graphics::Device& device, const RenderWorld3D::Instances& instances, std::span<const std::uint32_t> places);
    static void writeBlock(std::span<float> values, const RenderWorld3D::Instances& instances, std::uint32_t place, int first) noexcept;

    // Writes the dual quaternion of the rotation and the translation of the matrix of each joint over its rows, the rotation of the matrix with its axes made of length one.
    static void writeDualQuaternions(std::span<float> rows) noexcept;
    static void writeDirectory(std::span<float> values, const Entry& entry, int joints, bool turned) noexcept;
    void preparePositions(graphics::Device& device, std::size_t vertices);
    void prepareImage(graphics::Device& device, int maxRows);
    void markRows(int first, int count) noexcept;

    std::vector<Entry> entries;
    std::vector<Bend> bends;
    std::vector<std::int32_t> paramWords;
    graphics::Buffer params;
    graphics::Buffer positions;
    std::size_t positionsCapacity = 0;
    std::vector<int> directories;
    std::vector<float> texels;
    std::vector<float> laid;
    std::size_t laidCount = 0;
    std::uint32_t layout = 0;
    graphics::GpuObject<gpu::Device::Image> image;
    int imageRows = 0;
    int dirtyFirst = 0;
    int dirtyEnd = 0;
    bool changed = false;
    bool moved = false;
};

} // namespace haylen::graphics3d
