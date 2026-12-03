#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Sphere.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

// What the 3D renderer draws: mesh instances placed in the world in meters and the lights that light them, kept in contiguous arrays, which an app fills directly or a tree of nodes keeps through its components, and which views draw through their cameras. The renderer keeps the data of each instance on the GPU and sends only what changed since the frame before. Every method runs on the frame thread.
class RenderWorld3D final {
  public:
    // A directional light shines from far away along its direction, as the sun does. A point light shines from its position into every direction, and a spot light into a cone around its direction. An ambient light lights every surface alike from every side, and a hemisphere light lights the surfaces that face against its direction with its color and those that face along it with its ground color, as the sky and the ground do.
    enum class LightType : std::uint8_t {
        Directional,
        Point,
        Spot,
        Ambient,
        Hemisphere,
        Rectangle,
    };

    // The most cascades of the shadows of a directional light.
    static constexpr int kMaxShadowCascades = 4;

    // A light in physical units, whatever the exposure of the cameras, which casts shadows when it asks: the intensity of a directional, ambient or hemisphere light is the illuminance it gives a surface that faces it, in lux, that of a point or spot light its luminous intensity, in candela, which fades with the square of the distance and reaches 0 at its range, in meters, and that of a rectangle light the luminance of every point of its lit side, in nits, a rectangle of its size in meters around its position that faces its direction, with its width along its width axis, whose light reaches 0 at its range from its position. A rectangle light casts no shadows. The direction is where the light travels, and the cone of a spot light runs from its inner angle, where it starts to fade, to its outer angle, where it ends, both measured from its direction in radians. The colors are sRGB, and the ground color lights only the side of a hemisphere light that faces away from the sky. A directional, spot or point light casts the shadows of the instances that cast shadows: a directional light through cascades of shadow maps that cover the view up to the shadow distance in meters, a spot light through one shadow map of its cone, which then stays below a right angle, and a point light through six shadow maps, the faces of a cube around it. The biases move each point toward the light, in texels of the shadow map, and along the normal of its surface, as a share of the reach of the filter of the shadows that grows as the surface turns away from the light, so a surface never shadows itself. A directional, spot or point light that asks for contact shadows takes the short shadows that the effect `contactShadows` of a view finds where surfaces meet, for the first three such lights of the view. A directional, spot or point light that asks for a lens flare shows the flare that the effect `lensFlares` of a view draws, and one that asks for light shafts casts the shafts that the effect `lightShafts` of a view draws.
    struct LightOptions {
        LightType type = LightType::Directional;
        math::Color color = math::Color::white();
        math::Color groundColor = math::Color::black();
        float intensity = 1.0F;
        math::Vec3 position{};
        math::Vec3 direction{0.0F, -1.0F, 0.0F};
        float range = 10.0F;
        float innerConeAngle = 0.0F;
        float outerConeAngle = math::Math::kPi / 4.0F;
        bool castsShadows = false;
        int shadowCascades = 4;
        float shadowDistance = 50.0F;
        float shadowBias = 1.0F;
        float shadowNormalBias = 1.0F;
        bool contactShadows = false;
        bool lensFlare = false;
        bool lightShafts = false;
        math::Vec2 size{1.0F, 1.0F};
        math::Vec3 widthAxis{1.0F, 0.0F, 0.0F};
        bool visible = true;
    };

    // A mesh placed by a world matrix, drawn with the material of each submesh slot, the last material for the slots past the list, tinted by a color, seen by the cameras whose layers share a bit with its own, and casting the shadows of the lights that cast them when it asks, which every instance does unless it asks otherwise.
    struct InstanceOptions {
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
        math::Mat4 transform = math::Mat4::identity();
        math::Color tint = math::Color::white();
        std::uint32_t layers = 0xFFFFFFFFU;
        bool castsShadows = true;
        bool visible = true;
    };

    // The arrays of the instances, one entry for each instance at the same place in every array, which the renderer reads, with the slot of the handle of each instance and the generation of each slot, which together tell the instance that a place holds, and 1 at each place whose instance teleported since the renderer last took the changes. A removal moves the last instance into the place it leaves.
    struct Instances {
        std::span<const Mesh3D> meshes;
        std::span<const std::vector<Material3D>> materials;
        std::span<const math::Mat4> transforms;
        std::span<const math::Sphere> bounds;
        std::span<const math::Color> tints;
        std::span<const std::uint32_t> layers;
        std::span<const std::uint8_t> castsShadows;
        std::span<const std::uint8_t> visible;
        std::span<const std::uint32_t> slots;
        std::span<const std::uint32_t> generations;
        std::span<const std::uint8_t> teleported;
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

    // Moves the instance to the transform without motion, as a jump to another place, so the views that follow the motion of their surfaces, such as temporal antialiasing and the effects of the screen, take it as new where it lands instead of smearing it from where it was.
    void teleport(MeshInstance3D instance, const math::Mat4& value);
    void setMesh(MeshInstance3D instance, const Mesh3D& value);
    void setMaterials(MeshInstance3D instance, std::vector<Material3D> value);
    void setTint(MeshInstance3D instance, math::Color value);
    void setLayers(MeshInstance3D instance, std::uint32_t value);
    void setCastsShadows(MeshInstance3D instance, bool value);
    void setVisible(MeshInstance3D instance, bool value);

    [[nodiscard]] const Mesh3D& getMesh(MeshInstance3D instance) const;
    [[nodiscard]] const std::vector<Material3D>& getMaterials(MeshInstance3D instance) const;
    [[nodiscard]] const math::Mat4& getTransform(MeshInstance3D instance) const;
    [[nodiscard]] math::Color getTint(MeshInstance3D instance) const;
    [[nodiscard]] std::uint32_t getLayers(MeshInstance3D instance) const;
    [[nodiscard]] bool isCastingShadows(MeshInstance3D instance) const;
    [[nodiscard]] bool isVisible(MeshInstance3D instance) const;

    // The sphere around the instance in the world, which culling reads.
    [[nodiscard]] const math::Sphere& getBounds(MeshInstance3D instance) const;

    [[nodiscard]] Instances getInstances() const noexcept;

    // Adds a light, whose direction the world keeps at a length of 1. Throws `std::invalid_argument` for a color, an intensity, a position or a range that is not finite, an intensity below 0, a range of 0 or less, a direction of length 0, a cone whose inner angle is below 0 or not below its outer angle, or whose outer angle passes a right angle or reaches it in a spot light that casts shadows, a count of cascades outside 1 to 4, a shadow distance that is not a finite number above 0, or biases that are not finite numbers of 0 or more.
    LightInstance3D addLight(const LightOptions& options);

    // Removes a light, and does nothing for a handle that names none.
    void removeLight(LightInstance3D light);
    [[nodiscard]] bool containsLight(LightInstance3D light) const noexcept;
    [[nodiscard]] std::size_t getLightCount() const noexcept {
        return lights.size();
    }

    // Changes a light, checked as `addLight` checks it. Throws `std::invalid_argument` for a handle that names no light.
    void setLight(LightInstance3D light, const LightOptions& value);
    [[nodiscard]] const LightOptions& getLight(LightInstance3D light) const;

    // The lights of the world, which the renderer reads. A removal moves the last light into the place it leaves.
    [[nodiscard]] std::span<const LightOptions> getLights() const noexcept {
        return lights;
    }

    // The places of the instances whose transform, tint or count changed since the renderer last took them, each once, which the renderer sends to the GPU and then clears.
    [[nodiscard]] std::span<const std::uint32_t> getChanged() const noexcept {
        return changed;
    }
    void clearChanged() noexcept;

  private:
    // The handles of the entries of one kind, which name a slot and its generation while the entries themselves lie dense in their arrays: the slot of the entry at each place, the place of each slot, or `kFreeSlot`, the generation of each slot, and the slots that wait for a new entry.
    struct Slots {
        static constexpr std::uint32_t kFreeSlot = 0xFFFFFFFFU;

        // Gives the entry at the place a slot, and returns the slot and its generation.
        [[nodiscard]] std::pair<std::uint32_t, std::uint32_t> claim(std::uint32_t place);

        // Frees the slot of the last place, whose entry left, after `move` took the last entry into the place of the one that left.
        void release(std::uint32_t slot);
        void move(std::uint32_t from, std::uint32_t to) noexcept;

        [[nodiscard]] bool contains(std::uint32_t slot, std::uint32_t generation) const noexcept;
        [[nodiscard]] std::uint32_t getPlace(std::uint32_t slot) const noexcept {
            return placeOfSlot[slot];
        }

        std::vector<std::uint32_t> slotOfPlace;
        std::vector<std::uint32_t> placeOfSlot;
        std::vector<std::uint32_t> generationOfSlot;
        std::vector<std::uint32_t> freeSlots;
    };

    static constexpr std::uint32_t kUnchanged = 0xFFFFFFFFU;

    [[nodiscard]] std::uint32_t placeOf(MeshInstance3D instance) const;
    [[nodiscard]] std::uint32_t placeOf(LightInstance3D light) const;
    void placeTransform(std::uint32_t place, const math::Mat4& value);
    void markChanged(std::uint32_t place);
    void unmarkChanged(std::uint32_t place) noexcept;
    void moveInstance(std::uint32_t from, std::uint32_t to) noexcept;
    [[nodiscard]] static math::Sphere placeBounds(const Mesh3D& mesh, const math::Mat4& transform) noexcept;
    static void checkTransform(const math::Mat4& value);
    static void checkMaterials(const std::vector<Material3D>& value);
    [[nodiscard]] static LightOptions checkLight(const LightOptions& value);

    std::vector<Mesh3D> meshes;
    std::vector<std::vector<Material3D>> materials;
    std::vector<math::Mat4> transforms;
    std::vector<math::Sphere> bounds;
    std::vector<math::Color> tints;
    std::vector<std::uint32_t> layers;
    std::vector<std::uint8_t> castsShadows;
    std::vector<std::uint8_t> visible;
    std::vector<std::uint8_t> teleported;

    Slots instanceSlots;
    std::vector<LightOptions> lights;
    Slots lightSlots;

    // The places that changed, and the entry of each place in that list, or `kUnchanged`.
    std::vector<std::uint32_t> changed;
    std::vector<std::uint32_t> changedEntryOfPlace;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::RenderWorld3D::LightType> {
    using Value = haylen::graphics3d::RenderWorld3D::LightType;

    static constexpr std::array<std::pair<std::string_view, Value>, 6> kNames{{{"directional", Value::Directional}, {"point", Value::Point}, {"spot", Value::Spot}, {"ambient", Value::Ambient}, {"hemisphere", Value::Hemisphere}, {"rectangle", Value::Rectangle}}};

    static std::optional<Value> fromName(std::string_view name) {
        const auto found = std::ranges::find(kNames, name, &std::pair<std::string_view, Value>::first);
        return found != kNames.end() ? std::optional(found->second) : std::nullopt;
    }
    static std::string_view name(Value value) {
        return std::ranges::find(kNames, value, &std::pair<std::string_view, Value>::second)->first;
    }
};

} // namespace haylen::core
