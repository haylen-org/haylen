#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Sphere.hpp"

namespace haylen::graphics3d {

// What the 3D renderer draws: mesh instances placed in the world in meters, kept in contiguous arrays, which an app fills directly or a tree of nodes keeps through its components, and which views draw through their cameras. The renderer keeps the data of each instance on the GPU and sends only what changed since the frame before. Every method runs on the frame thread.
class RenderWorld3D final {
  public:
    // A mesh placed by a world matrix, drawn with the material of each submesh slot, the last material for the slots past the list, tinted by a color and seen by the cameras whose layers share a bit with its own.
    struct InstanceOptions {
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
        math::Mat4 transform = math::Mat4::identity();
        math::Color tint = math::Color::white();
        std::uint32_t layers = 0xFFFFFFFFU;
        bool visible = true;
    };

    // The arrays of the instances, one entry for each instance at the same place in every array, which the renderer reads. A removal moves the last instance into the place it leaves.
    struct Instances {
        std::span<const Mesh3D> meshes;
        std::span<const std::vector<Material3D>> materials;
        std::span<const math::Mat4> transforms;
        std::span<const math::Sphere> bounds;
        std::span<const math::Color> tints;
        std::span<const std::uint32_t> layers;
        std::span<const std::uint8_t> visible;
    };

    RenderWorld3D() = default;
    RenderWorld3D(const RenderWorld3D&) = delete;
    RenderWorld3D& operator=(const RenderWorld3D&) = delete;

    // Adds an instance. Throws `std::invalid_argument` for an invalid mesh, no material, an invalid material or a transform that is not finite.
    MeshInstance3D add(const InstanceOptions& options);

    // Removes an instance, and does nothing for a handle that names none.
    void remove(MeshInstance3D instance);
    [[nodiscard]] bool contains(MeshInstance3D instance) const noexcept;
    [[nodiscard]] std::size_t size() const noexcept {
        return meshes.size();
    }

    // The setters throw `std::invalid_argument` for a handle that names no instance, and for the values that `add` refuses.
    void setTransform(MeshInstance3D instance, const math::Mat4& value);

    // Places many instances at once, one matrix for each handle, or 16 floats for each handle that hold its matrix by columns, as a float buffer shared with Lua does. Nothing moves when one handle or matrix is refused.
    void setTransforms(std::span<const MeshInstance3D> instances, std::span<const math::Mat4> values);
    void setTransforms(std::span<const MeshInstance3D> instances, std::span<const float> values);
    void setMesh(MeshInstance3D instance, const Mesh3D& value);
    void setMaterials(MeshInstance3D instance, std::vector<Material3D> value);
    void setTint(MeshInstance3D instance, math::Color value);
    void setLayers(MeshInstance3D instance, std::uint32_t value);
    void setVisible(MeshInstance3D instance, bool value);

    [[nodiscard]] const Mesh3D& getMesh(MeshInstance3D instance) const;
    [[nodiscard]] const std::vector<Material3D>& getMaterials(MeshInstance3D instance) const;
    [[nodiscard]] const math::Mat4& getTransform(MeshInstance3D instance) const;
    [[nodiscard]] math::Color getTint(MeshInstance3D instance) const;
    [[nodiscard]] std::uint32_t getLayers(MeshInstance3D instance) const;
    [[nodiscard]] bool isVisible(MeshInstance3D instance) const;

    // The sphere around the instance in the world, which culling reads.
    [[nodiscard]] const math::Sphere& getBounds(MeshInstance3D instance) const;

    [[nodiscard]] Instances getInstances() const noexcept;

    // The places of the instances whose transform, tint or count changed since the renderer last took them, each once, which the renderer sends to the GPU and then clears.
    [[nodiscard]] std::span<const std::uint32_t> getChanged() const noexcept {
        return changed;
    }
    void clearChanged() noexcept;

  private:
    static constexpr std::uint32_t kUnchanged = 0xFFFFFFFFU;
    static constexpr std::uint32_t kFreeSlot = 0xFFFFFFFFU;

    [[nodiscard]] std::uint32_t placeOf(MeshInstance3D instance) const;
    void placeTransform(std::uint32_t place, const math::Mat4& value);
    void markChanged(std::uint32_t place);
    void unmarkChanged(std::uint32_t place) noexcept;
    void moveInstance(std::uint32_t from, std::uint32_t to) noexcept;
    [[nodiscard]] static math::Sphere placeBounds(const Mesh3D& mesh, const math::Mat4& transform) noexcept;
    static void checkTransform(const math::Mat4& value);
    static void checkMaterials(const std::vector<Material3D>& value);

    std::vector<Mesh3D> meshes;
    std::vector<std::vector<Material3D>> materials;
    std::vector<math::Mat4> transforms;
    std::vector<math::Sphere> bounds;
    std::vector<math::Color> tints;
    std::vector<std::uint32_t> layers;
    std::vector<std::uint8_t> visible;

    // The slot of the handle of the instance at each place, and the place, or `kFreeSlot`, and the generation of each slot, with the slots that wait for a new instance.
    std::vector<std::uint32_t> slotOfPlace;
    std::vector<std::uint32_t> placeOfSlot;
    std::vector<std::uint32_t> generationOfSlot;
    std::vector<std::uint32_t> freeSlots;

    // The places that changed, and the entry of each place in that list, or `kUnchanged`.
    std::vector<std::uint32_t> changed;
    std::vector<std::uint32_t> changedEntryOfPlace;
};

} // namespace haylen::graphics3d
