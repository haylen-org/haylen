#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "3d/graphics/TraceMaterials3D.hpp"
#include "3d/graphics/TraceMesh3D.hpp"
#include "3d/graphics/TraceMeshes3D.hpp"
#include "3d/graphics/TraceTextures3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::core {
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// A render world as the rays of `haylen/3d/trace3d.glsl` and the paths of `haylen/3d/pathmaterial3d.glsl` read it, in storage buffers that every view of the world shares: the tree over its instances, the meshes with their trees, the materials with their textures, and the lights. It is made once the world held still for a frame and reaches the GPU over several frames, so no frame waits for it.
class TraceScene3D final {
  public:
    // `Empty` is a world without a surface that a path meets, and `Unsupported` one that the device cannot trace, for the reason that `getReason` tells.
    enum class State : std::uint8_t {
        Preparing,
        Ready,
        Empty,
        Unsupported,
    };

    // Where the records of the lights of a view stand: the first vector of them, their count, and how many of them light from every side, which come first, with a hash of what they hold.
    struct Lights {
        std::uint32_t first = 0;
        std::uint32_t count = 0;
        std::uint32_t surrounding = 0;
        std::uint64_t digest = 0;
    };

    // The vectors of the record of a light.
    static constexpr std::size_t kLightVectors = 5;

    // The most levels of the tree of the world and of the deepest tree of a mesh together, which the stack of a ray holds.
    static constexpr int kMaxDepth = 60;

    TraceScene3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& cache) noexcept;

    // Whether the device runs the programs that read a scene.
    [[nodiscard]] static bool canTrace(const gpu::Device::Capabilities& capabilities) noexcept;

    // Brings the buffers up to date before the passes of the frame, with the lights of the world as each view that traces it sees them and whether an instance of the world changed since the frame before.
    void update(const RenderWorld3D& world, std::span<const std::span<const lighting3d::Light3D>> seenLights, bool changed, std::uint64_t frame);

    // Records the copies of the textures that changed, before the paths of the frame run.
    void renderTextures();

    [[nodiscard]] State getState() const noexcept {
        return state;
    }
    [[nodiscard]] const std::string& getReason() const noexcept {
        return reason;
    }

    // Grows with everything that changes what a path finds besides the lights.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision + textures.getRevision();
    }

    // The lights of a view, by the place of its list in the last update, for a scene that is ready.
    [[nodiscard]] const Lights& getLights(std::size_t list) const noexcept {
        return lightLists[list].lights;
    }

    // Whether the paths show the surface of the instance at the place in the stead of its draw, or show a finer level of the thing that the instance stands for, for a scene that is ready.
    [[nodiscard]] bool replaces(std::size_t place, const Material3D& material) const noexcept;

    // Binds the buffers and the texture array of the scene in the slots that the shaders name.
    void bind(gpu::Device::ComputeBindings& bindings) const;

  private:
    using Words = TraceMesh3D::Words;

    // How a view that shows the paths draws an instance: as every view does, not at all where the paths meet its surfaces, or not at all because a finer level that they meet stands for it.
    enum class Role : std::uint8_t {
        Drawn,
        Traced,
        StoodFor,
    };

    // The storage buffers by their slots.
    enum class Part : std::uint8_t {
        Nodes,
        Triangles,
        Points,
        Places,
        Details,
        Records,
    };

    static constexpr std::size_t kPartCount = 6;
    static constexpr std::array<Part, 4> kMeshParts{Part::Nodes, Part::Triangles, Part::Points, Part::Details};
    static constexpr std::size_t kTextureSlot = 1;
    static constexpr std::size_t kPlaceVectors = 8;
    static constexpr std::size_t kUploadVectors = (std::size_t{8} << 20U) / sizeof(Words);
    static constexpr std::size_t kFirstWorldNodes = 256;

    static constexpr std::uint32_t kCastsShadows = 1;
    static constexpr std::uint32_t kReceivesShadows = 2;
    static constexpr std::uint32_t kShadowOnly = 4;

    // A mesh of the scene with its content, and its first node, triangle and vertex in the buffers.
    struct SceneMesh {
        Mesh3D mesh{};
        TraceMeshes3D::Found found{};
        std::uint32_t firstNode = 0;
        std::uint32_t firstTriangle = 0;
        std::uint32_t firstPoint = 0;
    };

    struct SceneMaterial {
        Material3D material{};
        std::uint32_t version = 0;
        bool traced = false;
    };

    // An instance of the scene, or a copy of a batch, before the tree over them.
    struct Instance {
        math::Mat4 transform{};
        math::Color tint = math::Color::white();
        math::Color copyTint = math::Color::white();
        math::Box3D box{};
        std::uint32_t root = 0;
        std::uint32_t entry = 0;
        std::uint32_t flags = 0;
        std::uint32_t layers = 0;
    };

    // The tree of the world with its instances in the order of its leaves.
    struct Tree {
        std::vector<Words> nodes{};
        std::vector<Words> places{};
        int depth = 0;
    };

    // The place where the upload of the meshes goes on.
    struct Upload {
        std::size_t mesh = 0;
        std::size_t part = 0;
        std::size_t vector = 0;
    };

    // The lights of the world as one view sees them, since the air dims them by the height of its eye.
    struct LightList {
        std::vector<Words> records;
        Lights lights{};
    };

    // Forgets the instances, whose tree a worker may still build.
    void restart() noexcept;

    // Ends the scene as one that the device cannot trace, until the world changes.
    void refuse(std::string why);

    // Lists the meshes of the instances, each once.
    void listMeshes(const RenderWorld3D& world);

    // Lists the materials of the instances, each once, and the material of each submesh, once the content of every mesh came, so the submeshes are those of the level that the content holds.
    void listMaterials(const RenderWorld3D& world);

    // Takes the content of the meshes. Returns whether all of them came.
    [[nodiscard]] bool findMeshes(std::uint64_t frame);

    // Notes the materials that changed. Returns whether paths follow the same ones as before.
    [[nodiscard]] bool followMaterials();
    void pickRoles(const RenderWorld3D& world);

    // Whether paths could meet the instance, whatever its mesh and its materials hold: one that shows, holds its shape, draws a mesh and lies in no clip group that cuts it.
    [[nodiscard]] static bool isTraceable(const RenderWorld3D::Instances& instances, std::size_t place) noexcept;
    [[nodiscard]] static std::uint32_t findOuterGroup(const RenderWorld3D& world, std::uint32_t group) noexcept;

    // Lays the meshes out in the buffers after room for the tree of the world. Returns whether the buffers of the device hold them.
    [[nodiscard]] bool layMeshes(std::size_t instanceCount);
    void placeInstances(const RenderWorld3D& world, std::size_t instanceCount);
    [[nodiscard]] static Tree buildTree(std::span<const Instance> instances);

    // Writes as much of the tree of the world and then of the meshes as a frame takes.
    void upload();
    [[nodiscard]] std::size_t uploadTree(std::size_t budget);
    void uploadMeshes(std::size_t budget);

    // Copies vectors of a part of a mesh into `scratch` with its links counted from the start of the buffers.
    void copyVectors(const SceneMesh& mesh, Part part, std::span<const Words> vectors);

    // Writes the materials, the materials of the submeshes and the lights that changed. Returns whether the device holds them.
    [[nodiscard]] bool writeRecords(std::span<const std::span<const lighting3d::Light3D>> seenLights);

    // Makes the records of the lights of a view. Returns whether they hold other light than before.
    [[nodiscard]] bool makeLights(std::span<const lighting3d::Light3D> seen, LightList& list);
    [[nodiscard]] static std::array<Words, kLightVectors> makeLight(const lighting3d::Light3D& light) noexcept;

    [[nodiscard]] static const std::vector<Words>& getVectors(const TraceMesh3D& mesh, Part part) noexcept;
    [[nodiscard]] static Words pack(math::Vec3 vector, float last) noexcept;
    [[nodiscard]] static Words pack(math::Vec4 vector) noexcept;
    [[nodiscard]] bool fits(std::size_t vectors) const noexcept;

    // Makes the buffer of a part hold the vectors, with room to grow. Returns whether it made a new one, which is empty.
    bool reserve(Part part, std::size_t vectors);
    void write(Part part, std::size_t vector, std::span<const Words> words);

    graphics::Device& device;
    core::JobSystem& jobs;
    TraceMeshes3D& meshCache;
    TraceTextures3D textures;
    TraceMaterials3D materialRecords;
    std::array<graphics::Buffer, kPartCount> buffers;

    State state = State::Preparing;
    std::string reason;
    std::uint64_t revision = 0;

    // Counts the lists of instances, so the tree of an earlier list is dropped when it arrives.
    std::uint64_t generation = 0;
    bool listed = false;
    bool placed = false;
    bool materialsChanged = true;

    std::vector<SceneMesh> meshes;
    std::vector<std::uint32_t> meshPlaces;
    std::vector<SceneMaterial> materials;
    std::vector<std::uint32_t> entries;
    std::vector<std::uint32_t> firstEntries;
    std::vector<Role> roles;

    // The revisions of the meshes that the buffers hold, and the nodes that they leave for the tree of the world.
    std::vector<std::uint64_t> laidMeshes;
    std::size_t worldNodes = 0;
    std::optional<Tree> tree;
    std::size_t treeWritten = 0;
    bool treeUploaded = false;
    std::optional<Upload> uploading;
    std::vector<Words> scratch;

    std::vector<Words> entryRecords;
    std::vector<LightList> lightLists;
    std::vector<Words> nextLightRecords;
    core::LifetimeSource owner;
};

} // namespace haylen::graphics3d
