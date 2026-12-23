#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include "3d/particles/RibbonMesh3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/particles/EmitterConfig3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::particles3d {

class EmitterSimulation3D;
class GpuEmitter3D;
class ParticleKit3D;

// Shows the particles of a simulation and of its children in a render world: the quads or meshes as copies of one batch, sorted for the viewer where their blending depends on the order, the trails as one mesh and the lights as lights of the world.
class EmitterView3D final {
  public:
    // Keeps where the views of the frame look from. The first view on the screen counts, or the first one of all when none shows there.
    void see(const graphics3d::RenderWorld3D::View& seen) noexcept;

    // Brings what the world shows up to the simulation, which costs nothing while the simulation and the viewer hold still.
    void prepare(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit);
    void leave(graphics3d::RenderWorld3D& world) noexcept;
    [[nodiscard]] bool owns(graphics3d::MeshInstance3D instance) const noexcept;

  private:
    // The view of a child with the simulation it shows, which tells whether a new configuration put another one in its place.
    struct Child {
        std::weak_ptr<const EmitterSimulation3D> simulation{};
        std::unique_ptr<EmitterView3D> view{};
    };

    // The moment of a simulation that the world shows.
    struct Shown {
        std::uint64_t revision = 0;
        std::uint64_t look = 0;
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        float scale = 1.0F;

        friend bool operator==(const Shown&, const Shown&) = default;
    };

    void showSurfaces(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit);
    void hideSurfaces(graphics3d::RenderWorld3D& world) noexcept;
    void hideLights(graphics3d::RenderWorld3D& world) noexcept;
    void order(const EmitterSimulation3D& simulation);
    void writeCopies(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation);
    void writeGpuCopies(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, GpuEmitter3D& gpu);
    [[nodiscard]] static math::Mat4 placeQuad(const EmitterSimulation3D& simulation, std::size_t index);
    [[nodiscard]] static math::Mat4 placeMesh(const EmitterSimulation3D& simulation, std::size_t index);

    // A direction across another one of length 1.
    [[nodiscard]] static math::Vec3 getAcross(math::Vec3 direction) noexcept;
    [[nodiscard]] static bool dependsOnOrder(const graphics3d::Material3D::Options& options) noexcept;
    void writeTrails(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit);
    void writeLights(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation);
    void addLight(const lighting3d::Light3D& light);
    void addParticleLight(const EmitterConfig3D::ParticleLights& settings, math::Color color, math::Vec3 position, float scale);
    void prepareChildren(graphics3d::RenderWorld3D& world, const EmitterSimulation3D& simulation, ParticleKit3D& kit);

    Shown shown;
    bool started = false;

    // The viewer that the views of this frame told, and the one that the copies are sorted for.
    std::optional<math::Vec3> viewer;
    bool viewerOnScreen = false;
    std::optional<math::Vec3> sortedFor;
    bool sorts = false;

    graphics3d::MeshInstance3D particles{};
    graphics3d::MeshInstance3D trails{};
    std::shared_ptr<const graphics3d::Material3D> material;
    std::shared_ptr<const graphics3d::Material3D> trailMaterial;
    graphics3d::Copies3D copies;
    std::vector<std::pair<float, std::uint32_t>> places;
    RibbonMesh3D ribbons;
    std::vector<graphics3d::LightInstance3D> lights;
    std::vector<lighting3d::Light3D> wantedLights;
    std::vector<Child> children;
};

} // namespace haylen::particles3d
