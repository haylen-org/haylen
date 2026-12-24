#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

#include "3d/terrain/TerrainMorph3D.hpp"
#include "3d/terrain/TerrainSource3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/terrain/TerrainLod3D.hpp"
#include "haylen/3d/terrain/TerrainSurface3D.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::core {
class Frames;
class JobSystem;
} // namespace haylen::core

namespace haylen::graphics {
class Device;
}

namespace haylen::terrain3d {

// The chunks of a terrain component in the render world of its tree. It picks the chunks for every view that draws the world, builds the meshes that changed on the task pool, makes them on the GPU within the upload budget of the frame and shows the new chunks together once each one is ready, so the ground never opens a gap or a crack while its detail changes. A material of the terrain surface shader takes the images and the uniforms of each tile by itself, and its chunks move into the shape of the next level before it shows, as `TerrainMorph3D` describes, while the chunks of any other material meet through the stitches of their meshes.
class TerrainChunks3D final : public graphics3d::RenderWorld3D::Part {
  public:
    // How the chunks draw. A tile gets the look of the layers that the surface describes, and the default one for its layers past them.
    struct Look {
        float lodDistance = TerrainLod3D::Options{}.lodDistance;
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool visible = true;
        graphics3d::Material3D material{};
        TerrainSurface3D::Options surface{};
    };

    struct Services {
        graphics::Device& device;
        core::JobSystem& jobs;
        core::Frames& frames;
        const assets::Manager& assets;
    };

    explicit TerrainChunks3D(const Services& shared) noexcept : services(shared) {}

    // Draws another ground, whose chunks take the place of the ones that show once they are ready.
    void setSource(const TerrainSource3D& value);
    void setLook(Look value);
    void setVisible(bool value);

    // Whether chunks wait for their meshes in front of a view that drew them since `beginFrame`. Only a view moves them on, so chunks that nobody looks at ask for no frame.
    [[nodiscard]] bool isBuilding() const noexcept {
        return changing && watched;
    }
    void beginFrame() noexcept {
        watched = false;
    }

    void prepare(graphics3d::RenderWorld3D& world) override;
    void see(const graphics3d::RenderWorld3D::View& view) override;
    [[nodiscard]] bool isLoading() const noexcept override {
        return changing;
    }
    [[nodiscard]] bool owns(graphics3d::MeshInstance3D instance) const noexcept override;

    // Meets the finest samples of the ground, whatever detail shows there.
    [[nodiscard]] std::optional<graphics3d::RenderWorld3D::Hit> raycast(const graphics3d::RenderWorld3D& world, const math::Ray3D& ray, const graphics3d::RenderWorld3D::RaycastOptions& options) const override;
    void leave(graphics3d::RenderWorld3D& world) noexcept override;

  private:
    // What a task of the pool builds for a chunk.
    struct Building {
        std::optional<graphics3d::MeshData3D> data{};
    };

    // A chunk with its mesh, which shows through its instance, whether the mesh carries the shape of the next level, and the position of its terrain and the custom data that the instance holds.
    struct Piece {
        std::shared_ptr<Terrain3D> terrain{};
        TerrainLod3D::Chunk chunk{};
        std::shared_ptr<Building> building{};
        graphics3d::Mesh3D mesh{};
        bool morphs = false;
        graphics3d::MeshInstance3D instance{};
        math::Vec3 position{};
        math::Vec4 customData{};
    };

    // The material of the chunks of a terrain. One of the terrain surface shader is a copy of the material of the look that holds the weights of the terrain and the viewers of the frame, and it remembers what it took of each.
    struct Paint {
        std::shared_ptr<Terrain3D> terrain{};
        graphics3d::Material3D material{};
        std::optional<TerrainSurface3D> surface{};
        bool taken = false;
        std::uint32_t version = 0;
        std::uint32_t revision = 0;
        math::Vec3 position{};
        std::array<float, TerrainMorph3D::kViewers * 4> viewers{};
    };

    void pickAgain();
    void followMaterial();

    // Picks the chunks for the viewers of the frame and starts what they lack.
    void aim();
    void build(Piece& piece);
    void upload();
    void swap(graphics3d::RenderWorld3D& world);
    void show(graphics3d::RenderWorld3D& world, Piece& piece);
    [[nodiscard]] const Piece* findPiece(math::Vec3 point) const;
    [[nodiscard]] static math::Mat4 getTransform(const Piece& piece) noexcept;
    [[nodiscard]] TerrainSurface3D::Options getSurface(const Terrain3D& terrain) const;
    [[nodiscard]] Paint& getPaint(const std::shared_ptr<Terrain3D>& terrain);
    void refresh(Paint& paint);

    // Whether a piece shows the ground of a chunk with a mesh that fits it, and whether its edges also meet the same levels.
    [[nodiscard]] bool fits(const Piece& piece, const TerrainLod3D::Chunk& chunk) const noexcept;
    [[nodiscard]] bool shows(const Piece& piece, const TerrainLod3D::Chunk& chunk) const noexcept;

    Services services;
    TerrainSource3D source;
    Look look;
    TerrainLod3D lod;
    std::vector<math::Vec3> viewers;
    std::vector<math::Vec3> aimed;
    std::uint64_t signature = 0;
    std::vector<Piece> shown;
    std::vector<Piece> next;
    std::vector<Paint> paints;
    std::array<float, TerrainMorph3D::kViewers * 4> seen{};
    bool morphs = false;
    bool stale = true;
    bool changing = false;
    bool watched = false;
    bool repaints = false;
    core::LifetimeSource lifetime;
};

} // namespace haylen::terrain3d
