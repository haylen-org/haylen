#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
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
#include "haylen/math/DVec3.hpp"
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

// A render world as the rays of `haylen/3d/trace3d.glsl` and the paths of `haylen/3d/pathmaterial3d.glsl` read it, in storage buffers that every view of the world shares: the tree over its instances, the meshes with their trees, the materials with their textures, and the lights. It reaches the GPU over several frames, so no frame waits for it. A scene that images read is made once the world held still for a frame, since every image of a world that moves starts again. A scene that follows its world is made again and again while the world moves, beside the last whole one, which rays go on to read until the next one takes its place in one frame. A scene that is made once keeps the world as it was then, whatever moves later.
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

    // An instance of the scene, or a copy of a batch, by the box that it fills, with a digest of everything that tells how its surfaces look, so whatever a reader made of them stands while the digest does.
    struct Surface {
        math::Box3D box{};
        std::uint64_t digest = 0;
    };

    // The vectors of the record of a light.
    static constexpr std::size_t kLightVectors = 5;

    // The most levels of the tree of the world and of the deepest tree of a mesh together, which the stack of a ray holds.
    static constexpr int kMaxDepth = 60;

    TraceScene3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& cache) noexcept;

    // Makes a scene once, of the instances of the world that share a layer with those given.
    TraceScene3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& cache, std::uint32_t onceLayers) noexcept;

    // Whether the device runs the programs that read a scene.
    [[nodiscard]] static bool canTrace(const gpu::Device::Capabilities& capabilities) noexcept;

    // Whether the places of the world that changed since the frame before change the scene, which a character that a skin bends and any other instance that no ray meets leave as it is.
    [[nodiscard]] bool isTouched(const RenderWorld3D& world) const noexcept;

    // Brings the buffers up to date before the passes of the frame, with the lights of the world as each reader of the scene sees them, whether an instance of the world changed since the frame before, and whether the scene follows a world that moves.
    void update(const RenderWorld3D& world, std::span<const std::span<const lighting3d::Light3D>> seenLights, bool changed, bool follows, std::uint64_t frame);

    // Records the copies of the textures that changed, before the paths of the frame run.
    void renderTextures();

    // Whether the buffers hold the world as it is now, or why not.
    [[nodiscard]] State getState() const noexcept {
        return state;
    }

    // Whether the buffers still hold what the meshes, the materials and the textures of the scene hold now, which the app may change before the next update.
    [[nodiscard]] bool isCurrent() const noexcept;

    // Whether the places of the instances were taken from the world, for the scene that stands or the next one.
    [[nodiscard]] bool isPlaced() const noexcept {
        return standing || (draft && draft->placed);
    }

    // Whether the buffers hold a whole scene that rays may read, which is one of a moment ago while the world moves.
    [[nodiscard]] bool isStanding() const noexcept {
        return standing;
    }

    // The node of the buffers that every ray starts at, for a scene that stands.
    [[nodiscard]] std::uint32_t getRoot() const noexcept {
        return static_cast<std::uint32_t>(region * worldNodes);
    }

    // The origin of the world when the scene that stands was made, which its places count from.
    [[nodiscard]] const math::DVec3& getOrigin() const noexcept {
        return shown.origin;
    }

    [[nodiscard]] const std::string& getReason() const noexcept {
        return reason;
    }

    // Grows with everything that changes what a path finds besides the lights.
    [[nodiscard]] std::uint64_t getRevision() const noexcept {
        return revision + textures.getRevision();
    }

    // Grows with every change of the textures of the scene, whose colors the digests of the surfaces leave out.
    [[nodiscard]] std::uint64_t getTexturesRevision() const noexcept {
        return textures.getRevision();
    }

    // Grows with every change of the list of the surfaces, which `getSurfaces` returns for a scene that stands.
    [[nodiscard]] std::uint64_t getSurfacesRevision() const noexcept {
        return revision;
    }
    [[nodiscard]] std::span<const Surface> getSurfaces();

    // The lights of a view, by the place of its list in the last update, for a scene that stands.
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

    // A mesh of the scene with its content.
    struct SceneMesh {
        Mesh3D mesh{};
        TraceMeshes3D::Found found{};
    };

    // The counts of the nodes, triangles and vertices of meshes, which tell where the next mesh goes and what a place holds.
    struct Extent {
        std::size_t nodes = 0;
        std::size_t triangles = 0;
        std::size_t points = 0;

        [[nodiscard]] bool holds(const Extent& other) const noexcept {
            return other.nodes <= nodes && other.triangles <= triangles && other.points <= points;
        }
    };

    // A place for a mesh in the buffers: the revision of the content that it holds, or 0 for a free one, its first node, triangle and vertex there with the room that follows them, and the content itself until the buffers hold all of it.
    struct LaidMesh {
        std::uint64_t revision = 0;
        std::shared_ptr<const TraceMesh3D> mesh{};
        std::uint32_t firstNode = 0;
        std::uint32_t firstTriangle = 0;
        std::uint32_t firstPoint = 0;
        Extent room{};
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
        std::uint32_t place = 0;
        std::uint64_t content = 0;
    };

    // An instance of the tree by its place in the world, with the digest of its surface besides its materials.
    struct Placed {
        math::Box3D box{};
        std::uint64_t digest = 0;
        std::uint32_t place = 0;
    };

    // The tree of the world with its instances in the order of its leaves.
    struct Tree {
        std::vector<Words> nodes{};
        std::vector<Words> places{};
        std::vector<Placed> placed{};
        int depth = 0;
    };

    // The world as a scene shows it: its origin, its meshes with the place of the mesh of each instance, its materials with the material of each submesh, and how a view draws each instance.
    struct Listing {
        math::DVec3 origin{};
        std::vector<SceneMesh> meshes{};
        std::vector<std::uint32_t> meshPlaces{};
        std::vector<SceneMaterial> materials{};
        std::vector<std::uint32_t> entries{};
        std::vector<std::uint32_t> firstEntries{};
        std::vector<Role> roles{};
    };

    // The scene that takes the place of the one that stands once the buffers hold all of it: its list, whose instances have their places once the content of every mesh came, its region of the buffers, its tree with the vectors of it that the buffers hold, and the instances of that tree once they hold all of it.
    struct Draft {
        Listing list{};
        bool placed = false;
        std::size_t region = 0;
        std::optional<Tree> tree{};
        std::size_t written = 0;
        std::vector<Placed> surfaces{};
        bool uploaded = false;
    };

    // The place where the upload of the first of the meshes that wait goes on.
    struct Upload {
        std::size_t part = 0;
        std::size_t vector = 0;
    };

    // The lights of the world as one view sees them, since the air dims them by the height of its eye.
    struct LightList {
        std::vector<Words> records;
        Lights lights{};
    };

    // Lets go of the scene that is made, whose tree a worker may still build.
    void dropDraft() noexcept;

    // Ends the scene as one that the device cannot trace, until the world changes.
    void refuse(std::string why);

    // Takes the meshes and the materials that changed since the scene that stands was made. Returns whether a content still comes, and marks the scene as stale once it shows another world than the one there is.
    [[nodiscard]] bool followShown(bool follows, std::uint64_t frame);

    // Takes the next scene as far as the content of its meshes allows.
    void advanceDraft(const RenderWorld3D& world, bool changed, bool follows, std::uint64_t frame);

    // Puts the next scene, whose tree and meshes the buffers hold, in the place of the one that stands.
    void finishDraft();

    // Lists the meshes of the instances, each once.
    void listMeshes(const RenderWorld3D& world, Listing& list) const;

    // Lists the materials of the instances, each once, and the material of each submesh, once the content of every mesh came, so the submeshes are those of the level that the content holds.
    void listMaterials(const RenderWorld3D& world, Listing& list) const;

    // Takes the content of the meshes. Returns whether all of them came. A scene that follows its world takes the last content of a mesh whose next one is on its way, and waits for no mesh whose vertices the app writes, which it leaves out until its first content came. A scene that is made once takes the last content too, and waits for the first one of every mesh.
    [[nodiscard]] bool findMeshes(Listing& list, bool follows, std::uint64_t frame);

    // Notes the materials that changed. Returns whether paths follow the same ones as before.
    [[nodiscard]] bool followMaterials();
    void pickRoles(const RenderWorld3D& world, Listing& list) const;

    // Whether paths could meet the instance, whatever its mesh and its materials hold: one that shows in the layers of the scene, holds its shape, draws a mesh and lies in no clip group that cuts it.
    [[nodiscard]] bool isTraceable(const RenderWorld3D::Instances& instances, std::size_t place) const noexcept;
    [[nodiscard]] static std::uint32_t findOuterGroup(const RenderWorld3D& world, std::uint32_t group) noexcept;

    // Finds places for the meshes in the buffers, after the regions of the trees of the world: the places that contents left which no scene names any more, and then those after the last mesh. Without room for them it lays the meshes of the list alone out again, and no scene stands until they came. A device whose buffers hold one region alone makes the next tree of a scene that follows its world over the last one, and the scene stands in between. Returns whether the buffers of the device hold the meshes.
    [[nodiscard]] bool layMeshes(const Listing& list, std::size_t instanceCount, bool follows);
    [[nodiscard]] bool layAnew(const Listing& list, std::size_t instanceCount, std::size_t regions, bool follows);
    void addMesh(const SceneMesh& mesh);
    void freeMeshes(const Listing& list);
    [[nodiscard]] static Extent measure(const SceneMesh& mesh) noexcept;
    [[nodiscard]] const LaidMesh* findLaid(std::uint64_t content) const noexcept;

    // Whether the buffers have room for so much, and whether the device has.
    [[nodiscard]] bool hasRoom(const Extent& extent) const noexcept;
    [[nodiscard]] bool fits(const Extent& extent) const noexcept;
    void placeInstances(const RenderWorld3D& world, const Listing& list, std::size_t instanceCount);
    [[nodiscard]] static Tree buildTree(std::span<const Instance> instances);
    [[nodiscard]] static std::uint64_t digest(const Instance& instance) noexcept;

    // Writes as much of the tree of the world and then of the meshes as a frame takes.
    void upload();
    [[nodiscard]] std::size_t uploadTree(std::size_t budget);
    void uploadMeshes(std::size_t budget);

    // Makes the links of nodes, which count from the start of their tree, count from the start of the buffers.
    static void moveLinks(std::span<Words> nodes, std::size_t firstNode, std::size_t firstLeaf) noexcept;

    // Copies vectors of a part of a mesh into `scratch` with its links counted from the start of the buffers.
    void copyVectors(const LaidMesh& mesh, Part part, std::span<const Words> vectors);

    // Writes the materials, the materials of the submeshes and the lights that changed for the scene that stands. Returns whether the device holds them.
    [[nodiscard]] bool writeRecords(std::span<const std::span<const lighting3d::Light3D>> seenLights, math::Vec3 offset);

    // Makes the records of the lights of a view, whose places count from the origin of the scene that stands, by the offset that the origin of the world lies from it. Returns whether they hold other light than before.
    [[nodiscard]] bool makeLights(std::span<const lighting3d::Light3D> seen, math::Vec3 offset, LightList& list);
    [[nodiscard]] static std::array<Words, kLightVectors> makeLight(const lighting3d::Light3D& light, math::Vec3 offset) noexcept;

    [[nodiscard]] static const std::vector<Words>& getVectors(const TraceMesh3D& mesh, Part part) noexcept;
    [[nodiscard]] static Words pack(math::Vec3 vector, float last) noexcept;
    [[nodiscard]] static Words pack(math::Vec4 vector) noexcept;
    [[nodiscard]] bool fits(std::size_t vectors) const noexcept;
    [[nodiscard]] std::size_t getRoom(Part part) const noexcept;

    // Makes the buffer of a part hold the vectors, with room to grow. Returns whether it made a new one, which is empty.
    bool reserve(Part part, std::size_t vectors);
    void write(Part part, std::size_t vector, std::span<const Words> words);

    graphics::Device& device;
    core::JobSystem& jobs;
    TraceMeshes3D& meshCache;
    TraceTextures3D textures;
    TraceMaterials3D materialRecords;
    std::array<graphics::Buffer, kPartCount> buffers;

    // The layers of the instances that the scene takes, and whether it is made once.
    std::uint32_t layers = std::numeric_limits<std::uint32_t>::max();
    bool once = false;

    State state = State::Preparing;
    std::string reason;
    std::uint64_t revision = 0;

    // Counts the scenes that were made, so the tree of an earlier one is dropped when it arrives.
    std::uint64_t generation = 0;
    bool stale = true;
    bool refused = false;
    bool empty = false;
    bool materialsChanged = true;

    // The scene that the buffers hold, or the last one that the device refused, and the next one.
    Listing shown;
    std::vector<Placed> shownPlaces;
    std::optional<Draft> draft;
    bool standing = false;

    // The regions for a tree of the world in the buffers, each with room for so many nodes and half as many instances, and the one of the scene that stands, with whether the device had no room for two. The meshes follow them, those that wait for their upload in its order.
    std::size_t regionCount = 0;
    bool single = false;
    std::size_t worldNodes = 0;
    std::size_t region = 0;
    std::vector<LaidMesh> laid;
    std::unordered_map<std::uint64_t, std::size_t> laidPlaces;
    Extent laidExtent;
    std::deque<std::size_t> waiting;
    std::vector<std::uint8_t> named;
    Upload uploading;
    std::vector<Words> scratch;

    // The surfaces of the scene that stands, as of a revision.
    std::vector<Surface> shownSurfaces;
    std::vector<std::uint64_t> materialDigests;
    std::uint64_t surfacesRevision = 0;

    std::vector<Words> entryRecords;
    std::vector<LightList> lightLists;
    std::vector<Words> nextLightRecords;
    core::LifetimeSource owner;
};

} // namespace haylen::graphics3d
