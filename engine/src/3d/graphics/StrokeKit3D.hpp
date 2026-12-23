#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "haylen/3d/graphics/DrawOptions3D.hpp"
#include "haylen/3d/graphics/Lines3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Points3D.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

class Shaders3D;

// What the lines and points of 3D of an engine draw with, shared between those that look alike and show the same data, so a crowd of one shape draws as instances of one mesh. A material lives as long as a part holds it, and a mesh as long as its data.
class StrokeKit3D final {
  public:
    // How lines draw besides their points: the options that reach the material, and the dashes as the distances where each one starts and ends in a pattern of the length `dashPeriod`, 0 for lines without dashes.
    struct LineLook {
        DrawOptions3D draw{};
        Lines3D::Join join = Lines3D::Join::Round;
        Lines3D::Cap cap = Lines3D::Cap::Butt;
        float width = 1.0F;
        float miterLimit = 4.0F;
        std::array<float, Lines3D::kMaxDashes / 2> dashStarts{};
        std::array<float, Lines3D::kMaxDashes / 2> dashEnds{};
        float dashPeriod = 0.0F;
        bool translucent = false;

        friend bool operator==(const LineLook&, const LineLook&) = default;
    };

    struct PointLook {
        DrawOptions3D draw{};
        Points3D::Shape shape = Points3D::Shape::Circle;
        float size = 1.0F;
        float rotation = 0.0F;
        bool translucent = false;

        friend bool operator==(const PointLook&, const PointLook&) = default;
    };

    StrokeKit3D(graphics::Device& graphicsDevice, const Shaders3D& shaderPackages) noexcept;

    // Lets go of the device and the shaders, before they end. Lines and points that a script still holds draw no more.
    void stop() noexcept;
    [[nodiscard]] bool isRunning() const noexcept {
        return device != nullptr;
    }

    [[nodiscard]] std::shared_ptr<const Material3D> getLineMaterial(const LineLook& look);
    [[nodiscard]] std::shared_ptr<const Material3D> getPointMaterial(const PointLook& look, const graphics::Texture& texture);

    // The mesh of the data, which the function builds for the first part that asks. The parts whose drawing reaches as far past the data share it, since the reach grows its bounds.
    [[nodiscard]] Mesh3D getMesh(const std::shared_ptr<const void>& data, float reach, core::FunctionRef<Mesh3D()> build);

    // Lets go of the meshes of data that its owner is about to write in place, since they show what the data held before.
    void forgetMeshes(const std::shared_ptr<const void>& data) noexcept;

    [[nodiscard]] Mesh3D createMesh(const MeshData3D& data, bool dynamic);
    void updateMesh(Mesh3D& mesh, const MeshData3D& data);

    // The vertices that a changing mesh takes, whose storage the next change reuses.
    [[nodiscard]] MeshData3D& getScratch() noexcept {
        return scratch;
    }

  private:
    struct LineEntry {
        LineLook look{};
        std::weak_ptr<const Material3D> material{};
    };

    // A material by what it draws, with its texture named by its number, so the entry holds no texture alive.
    struct PointEntry {
        PointLook look{};
        std::uint32_t texture = 0;
        std::weak_ptr<const Material3D> material{};
    };

    struct MeshEntry {
        std::weak_ptr<const void> data{};
        float reach = 0.0F;
        Mesh3D mesh{};

        [[nodiscard]] bool shows(const std::shared_ptr<const void>& other) const noexcept;
    };

    // Only the settings that reach a material tell two apart, so parts that differ in their layers share one.
    [[nodiscard]] static DrawOptions3D keepSurface(const DrawOptions3D& draw) noexcept;

    graphics::Device* device = nullptr;
    const Shaders3D* shaders = nullptr;
    std::vector<LineEntry> lines;
    std::vector<PointEntry> points;
    std::vector<MeshEntry> meshes;
    MeshData3D scratch;
};

} // namespace haylen::graphics3d
