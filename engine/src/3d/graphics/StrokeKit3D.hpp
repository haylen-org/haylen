#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_map>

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
    using MaterialEntry = std::weak_ptr<const Material3D>;

    // What points draw with, whose texture its number names, so the key holds no texture alive.
    struct PointKey {
        PointLook look{};
        std::uint32_t texture = 0;

        friend bool operator==(const PointKey&, const PointKey&) = default;
    };

    struct LookHash {
        [[nodiscard]] std::size_t operator()(const LineLook& look) const noexcept;
        [[nodiscard]] std::size_t operator()(const PointKey& key) const noexcept;

      private:
        [[nodiscard]] static std::uint64_t read(float value) noexcept;
        [[nodiscard]] static std::uint64_t read(const DrawOptions3D& draw) noexcept;
        [[nodiscard]] static std::size_t fold(std::uint64_t value) noexcept;
    };

    struct MeshEntry {
        std::weak_ptr<const void> data{};
        float reach = 0.0F;
        Mesh3D mesh{};

        [[nodiscard]] bool shows(const std::shared_ptr<const void>& other) const noexcept;
    };

    // Only the settings that reach a material tell two apart, so parts that differ in their layers share one.
    [[nodiscard]] static DrawOptions3D keepSurface(const DrawOptions3D& draw) noexcept;

    // Counts a question down, and lets go of the entries whose material or data ended once as many questions passed as the last sweep left entries. A question so costs the same whatever the kit holds, and what ended never piles up.
    template <typename Entries, typename IsEnded> static void sweep(Entries& entries, std::size_t& questionsLeft, IsEnded isEnded);

    graphics::Device* device = nullptr;
    const Shaders3D* shaders = nullptr;
    std::unordered_map<LineLook, MaterialEntry, LookHash> lines;
    std::unordered_map<PointKey, MaterialEntry, LookHash> points;

    // The meshes by the address of their data, which other data may take once it ended.
    std::unordered_multimap<const void*, MeshEntry> meshes;
    std::size_t lineQuestionsLeft = 0;
    std::size_t pointQuestionsLeft = 0;
    std::size_t meshQuestionsLeft = 0;
    MeshData3D scratch;
};

} // namespace haylen::graphics3d
