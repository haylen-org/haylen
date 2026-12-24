#pragma once

#include <cstdint>
#include <span>
#include <unordered_map>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/math/Sphere3D.hpp"

namespace haylen::graphics3d {

// What changed in a render world since the frame before, by the places where it changed, so a capture of a part of the world draws again only when something in its reach did. It keeps the place and the content of each instance, light and decal, and in a world that holds still it only compares the versions of the meshes and the materials.
class WorldChanges3D final {
  public:
    // What a capture sees of the world: a sphere around it, the layers that it draws, and whether something changed there.
    struct Reach {
        math::Sphere3D sphere{};
        std::uint32_t layers = 0;
        bool changed = false;
    };

    // Marks each reach in which something changed since the last call, before the renderer clears the changes of the world. The digest of the surroundings tells of what reaches the whole world, such as its sky, and `digest` tells what a material shows, which moves on with the time for one that reads it. The first call marks everything that the world holds.
    void follow(const RenderWorld3D& world, std::uint64_t surroundingsDigest, core::FunctionRef<std::uint64_t(const Material3D&)> digest, std::span<Reach> reaches);

  private:
    // The sphere around an instance, the layers that it shows in, which are none while it is hidden, the version of its pose and its mesh.
    struct Shape {
        math::Sphere3D bounds{};
        std::uint32_t layers = 0;
        std::uint32_t deformVersion = 0;
        std::uint32_t mesh = 0;
    };

    // An instance by its place, with the slot of the material among those of the instance.
    struct Use {
        std::uint32_t place = 0;
        std::uint32_t slot = 0;
    };

    // The digest of a mesh or a material, and the instances that show it.
    struct Content {
        std::uint64_t digest = 0;
        std::vector<Use> uses{};
    };

    using Contents = std::unordered_map<std::uint32_t, Content>;

    void followLights(const RenderWorld3D& world, std::span<Reach> reaches);
    void followDecals(const RenderWorld3D& world, std::span<Reach> reaches);
    void followInstances(const RenderWorld3D& world, std::span<Reach> reaches);
    void followContents(const RenderWorld3D& world, core::FunctionRef<std::uint64_t(const Material3D&)> digest, std::span<Reach> reaches);

    // Lists the meshes and the materials of the instances, and keeps the digests of those that it listed before.
    void listContents(const RenderWorld3D::Instances& instances, core::FunctionRef<std::uint64_t(const Material3D&)> digest);

    // Takes the shape of the instance at a place, and marks what reaches its old one or its new one.
    void takeShape(const RenderWorld3D::Instances& instances, std::uint32_t place, std::span<Reach> reaches);
    void markUses(const Content& content, std::span<Reach> reaches) const noexcept;

    [[nodiscard]] static Shape getShape(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept;
    [[nodiscard]] static math::Sphere3D getLitSphere(const lighting3d::Light3D& light) noexcept;
    static void mark(const math::Sphere3D& bounds, std::uint32_t layers, std::span<Reach> reaches) noexcept;
    static void markLight(const lighting3d::Light3D& light, std::span<Reach> reaches) noexcept;
    static void markDecal(const RenderWorld3D::DecalOptions& decal, std::span<Reach> reaches) noexcept;
    static void markAll(std::span<Reach> reaches) noexcept;

    std::uint64_t surroundings = 0;
    std::uint64_t lightsVersion = 0;
    std::vector<lighting3d::Light3D> lights;
    std::vector<RenderWorld3D::DecalOptions> decals;
    std::vector<Shape> shapes;
    std::uint64_t materialsVersion = 0;
    bool relists = true;
    Contents meshes;
    Contents materials;
};

} // namespace haylen::graphics3d
