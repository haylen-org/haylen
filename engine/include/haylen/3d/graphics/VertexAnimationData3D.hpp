#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// The frames of the clips of a mesh on the CPU, the place, the normal and the tangent of every vertex at each frame, which `VertexAnimation3D::create` takes to the GPU as a texture that the vertex stage reads, so thousands of instances play their clips without a skeleton. A place takes 16 bits along each axis of the box around every frame, and a direction 8 bits for each of its two numbers. The file `.vertexanimation` holds the same data.
class VertexAnimationData3D final {
  public:
    // The vertices of a mesh at one moment, in the order of the vertices of the mesh.
    struct Frame {
        std::vector<math::Vec3> positions{};
        std::vector<math::Vec3> normals{};
        std::vector<math::Vec3> tangents{};

        // Takes the vertices of a mesh as they are, such as one that a simulation or `MeshTools3D::pose` moved.
        [[nodiscard]] static Frame fromMesh(const MeshData3D& mesh);
    };

    // The frames of a new clip at a fixed rate. The last frame of a clip that loops blends into its first one, so the clip leaves out the frame that repeats the first.
    struct Sequence {
        std::string name{};
        float framesPerSecond = 30.0F;
        bool loop = true;
        std::vector<Frame> frames{};
    };

    // A clip among the frames of every clip.
    struct Clip {
        std::string name{};
        std::uint32_t firstFrame = 0;
        std::uint32_t frameCount = 0;
        float framesPerSecond = 30.0F;
        bool loop = true;

        // The seconds that the clip takes from its first frame back to it when it loops, or to its last one.
        [[nodiscard]] float getDuration() const noexcept;

        friend bool operator==(const Clip&, const Clip&) = default;
    };

    // A vertex between two frames of a clip, whose normal and tangent are zero where the mesh has none.
    struct Vertex {
        math::Vec3 position{};
        math::Vec3 normal{};
        math::Vec3 tangent{};
    };

    // The most clips and material slots that one animation holds, the texels of each row of its texture and the most texels of its texture, whose rows a device may bound further.
    static constexpr std::size_t kMaxClips = 64;
    static constexpr std::size_t kMaxMaterials = 1024;
    static constexpr std::size_t kTexelsPerRow = 2048;
    static constexpr std::size_t kMaxTexels = kTexelsPerRow * 16384;

    // Packs the frames of the clips. The mesh gives the triangles, the submeshes, the levels of detail, the texture coordinates and the colors, and every frame moves its vertices, with the normals and the tangents that the mesh has, while its skin and its morph targets stay out. The materials name the material of a model for each material slot of the mesh, or none for a slot without one, and an empty list names none. Throws `std::invalid_argument` as `MeshData3D::validate` does, for no clips, more than `kMaxClips`, a clip without a name or frames, with the name of another or with a rate that is not a finite number above 0, a frame with another count of vertices than the mesh or values that are not finite, materials of another count than the slots or more than `kMaxMaterials`, and more frames than the texture holds.
    [[nodiscard]] static VertexAnimationData3D fromFrames(const MeshData3D& mesh, std::span<const Sequence> sequences, std::vector<std::optional<std::size_t>> materials = {});

    // Throws `std::invalid_argument` for more frames of a mesh of that many vertices than the texture of an animation holds.
    static void checkSize(std::size_t frames, std::size_t vertices, bool tangents);

    // The mesh at the first frame of the first clip, whose box and sphere hold every frame of every clip.
    [[nodiscard]] const MeshData3D& getMesh() const noexcept {
        return mesh;
    }
    [[nodiscard]] std::span<const Clip> getClips() const noexcept {
        return clips;
    }

    // The place of the material of each slot among the materials of the model that the animation came from.
    [[nodiscard]] std::span<const std::optional<std::size_t>> getMaterials() const noexcept {
        return materials;
    }

    // The box around every frame, along whose axes the places of the vertices run from 0 to 65535.
    [[nodiscard]] const math::Box3D& getBox() const noexcept {
        return box;
    }

    // The texels of the frames one after another, four bytes each, as `haylen/3d/vertexanimation3d.glsl` reads them, and the texels that each vertex takes in a frame, 3 for a mesh with tangents and 2 for one without.
    [[nodiscard]] std::span<const std::uint8_t> getTexels() const noexcept {
        return texels;
    }
    [[nodiscard]] std::size_t getVertexTexels() const noexcept {
        return mesh.tangents.empty() ? 2 : 3;
    }

    // Returns a vertex at the seconds of a clip as the vertex stage moves it, wrapped for a clip that loops and held at the ends of another. Throws `std::out_of_range` for a clip or a vertex that the animation lacks and `std::invalid_argument` for seconds that are not finite.
    [[nodiscard]] Vertex sample(std::size_t clip, float seconds, std::size_t vertex) const;

    // Writes the animation as the bytes of a `.vertexanimation` file, and reads one, whose bytes may be hostile. The reader throws `std::runtime_error` that names the file for bytes that break any rule of the format.
    [[nodiscard]] std::vector<std::uint8_t> encode() const;
    [[nodiscard]] static VertexAnimationData3D decode(std::span<const std::uint8_t> bytes, std::string_view file);

  private:
    friend class VertexAnimationFile3D;

    static constexpr float kPlaceSteps = 65535.0F;
    static constexpr float kDirectionSteps = 127.0F;

    static void checkSequences(const MeshData3D& mesh, std::span<const Sequence> sequences);
    static void checkFrame(const MeshData3D& mesh, const Sequence& sequence, const Frame& frame);

    // Checks the slots of the materials against those of the submeshes, and fills an empty list.
    void fitMaterials();

    // Puts the mesh at the first frame and gives it the bounds of every frame.
    void placeMesh();
    void packVertex(const Frame& frame, std::size_t vertex);
    void packPlace(float value, float low, float size);
    void packDirection(math::Vec3 direction);
    [[nodiscard]] Vertex readVertex(std::size_t frame, std::size_t vertex) const;
    [[nodiscard]] static math::Vec3 readDirection(const std::uint8_t* bytes);

    MeshData3D mesh;
    std::vector<Clip> clips;
    std::vector<std::optional<std::size_t>> materials;
    math::Box3D box;
    std::vector<std::uint8_t> texels;
};

} // namespace haylen::graphics3d
