#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/lua/HandleList.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/RayHit3D.hpp"
#include "haylen/math/Vec3.hpp"

struct lua_State;

namespace haylen::nodes {
class World;
} // namespace haylen::nodes

namespace haylen::lua {

template <> struct Type<haylen::graphics3d::RenderWorld3D> {
    static constexpr const char* kName = "haylen.RenderWorld3D";
    using Storage = std::shared_ptr<haylen::graphics3d::RenderWorld3D>;
};

template <> struct Type<haylen::graphics3d::MeshInstance3D> {
    static constexpr const char* kName = "haylen.MeshInstance3D";
    using Storage = haylen::graphics3d::MeshInstance3D;
};

template <> struct Type<haylen::graphics3d::LightInstance3D> {
    static constexpr const char* kName = "haylen.LightInstance3D";
    using Storage = haylen::graphics3d::LightInstance3D;
};

template <> struct Type<haylen::graphics3d::OccluderInstance3D> {
    static constexpr const char* kName = "haylen.OccluderInstance3D";
    using Storage = haylen::graphics3d::OccluderInstance3D;
};

} // namespace haylen::lua

namespace haylen::lua::graphics3d {

// Installs the `RenderWorld3D`, `MeshInstance3D`, `LightInstance3D` and `OccluderInstance3D` classes of `haylen.graphics3d`. An instance, a light or an occluder keeps its world alive, its properties read and write the world, and a world takes only its own instances, lights and occluders.
class RenderWorld3DBinding final {
  public:
    static void install(lua_State* L);

    // Returns the render world of a world with `renderWorld(world)`, which the world makes the first time it is asked for, whose 3D tree shows its meshes in it and which ends with the world.
    static int renderWorld(lua_State* L);

    // Pushes the render world of a world, the same value for every call.
    static void pushRenderWorld(lua_State* L, haylen::nodes::World& world);

    // The render world at the index, or an error for any other value.
    [[nodiscard]] static haylen::graphics3d::RenderWorld3D& checkWorld(lua_State* L, int index);

    // The world of the instance at the index, which stays on the stack while the reference is in use.
    [[nodiscard]] static haylen::graphics3d::RenderWorld3D& pushWorldOf(lua_State* L, int index);

    // Returns the mesh instance at `value`, and raises an error unless the world at `world` holds it.
    [[nodiscard]] static haylen::graphics3d::MeshInstance3D checkInstance(lua_State* L, int world, int value);

    // Pushes the table of a hit of a raycast, `{instance, copy, submesh, triangle, point, normal, smoothNormal, uv, front, cap, distance, part}`, whose `triangle` a cap leaves out, with the submesh and the triangle counted from 1, whose instance names the world at `world`, and with the sprite, text, panel, captions, lines or points that hold the instance as the part.
    static void pushHit(lua_State* L, const haylen::graphics3d::RenderWorld3D::Hit& hit, int world);

    // Sets the fields of a hit that name no instance, from `copy` to `distance`, into the table on the top of the stack.
    static void setHit(lua_State* L, const haylen::graphics3d::RenderWorld3D::Hit& hit);

    // Pushes the table of a surface that a pick of the GPU found, `{instance, copy, submesh, point, distance, part}`, whose fields say the same as those of a hit.
    static void pushPick(lua_State* L, const haylen::graphics3d::Renderer3D::Pick& pick, int world);

    // Reads the options of a ray at the index, or their defaults without a table.
    [[nodiscard]] static haylen::graphics3d::RenderWorld3D::RaycastOptions readRaycastOptions(lua_State* L, int index);

    // Reads the list of materials of the option or the property named `field` at the index.
    [[nodiscard]] static std::vector<haylen::graphics3d::Material3D> readMaterials(lua_State* L, int index, const char* field);

    // Reads the table of the lists of a batch at the index, or no lists without one, as `Copies3D::Floats` over the float buffers that the table holds.
    [[nodiscard]] static haylen::graphics3d::Copies3D::Floats readCopyFloats(lua_State* L, int index);

    // Reads the outline on top of the stack: `true` for the outline of the defaults, a table of its color, width and hidden opacity, or `false` or nil for none.
    [[nodiscard]] static std::optional<haylen::graphics3d::RenderWorld3D::Outline> readOutline(lua_State* L);

    // Pushes an outline as the table that `readOutline` reads, or nil for none.
    static void pushOutline(lua_State* L, const std::optional<haylen::graphics3d::RenderWorld3D::Outline>& outline);

  private:
    // The morph weights of calls from Lua, which every call reuses.
    inline static std::vector<float> weights;

    static constexpr std::array<std::string_view, 23> kInstanceFields{"mesh", "materials", "transform", "tint", "customData", "attributes", "lightMapPlace", "layers", "stencil", "castsShadows", "receivesShadows", "shadowOnly", "visible", "minDistance", "maxDistance", "lodBias", "sortPoint", "lodGroup", "lodGroupLevel", "clipGroup", "culled", "dualQuaternions", "outline"};
    static constexpr std::array<std::string_view, 5> kCopyFields{"tints", "customData", "attributes", "lightMapPlaces", "visible"};
    static constexpr std::array<std::string_view, 2> kWrittenFields{"count", "bounds"};
    static constexpr std::array<std::string_view, 6> kOutlineFields{"color", "width", "hiddenOpacity", "hiddenColor", "glow", "pulse"};
    static constexpr std::array<std::string_view, 4> kRaycastFields{"layers", "hidden", "camera", "viewSize"};
    static constexpr std::array<std::string_view, 2> kThresholdFields{"threshold", "screenThreshold"};
    static constexpr std::array<std::string_view, 2> kFrustumFields{"whole", "inverted"};
    static constexpr std::array<std::string_view, 1> kTransformFields{"scale"};
    static constexpr std::array<std::string_view, 4> kOccluderFields{"transform", "size", "mesh", "layers"};
    static constexpr std::array<std::string_view, 43> kLightFields{"type", "color", "groundColor", "temperature", "intensity", "intensityUnit", "specular", "fogIntensity", "layers", "position", "direction", "range", "maxDistance", "fadeDistance", "innerConeAngle", "outerConeAngle", "castsShadows", "shadowMethod", "shadowPlane", "shadowMapSize", "shadowCascades", "shadowDistance", "shadowCascadeSplit", "shadowCascadeBlend", "shadowDistanceFade", "shadowBias", "shadowNormalBias", "shadowFilter", "sourceRadius", "sourceAngle", "skyBody", "shadowBlur", "shadowLeakReduction", "shadowIntensity", "shadowMask", "contactShadows", "lensFlare", "lightShafts", "size", "widthAxis", "profile", "cookie", "visible"};

    // Casts the segments that a function of another module follows through a render world, such as those of the arc of a teleport.
    class Segments final {
      public:
        static constexpr std::array<std::string_view, 2> kFilterFields{"layers", "hidden"};

        Segments(lua_State* L, const haylen::graphics3d::RenderWorld3D& value, int options);

        [[nodiscard]] std::optional<haylen::math::RayHit3D> operator()(const haylen::math::Ray3D& segment) const;

      private:
        const haylen::graphics3d::RenderWorld3D& world;
        haylen::graphics3d::RenderWorld3D::RaycastOptions filter;
    };

    // The handle of the instance, the light or the occluder at `index`, which raises an error when it belongs to another world than the one at `world`.
    template <typename Handle> [[nodiscard]] static Handle checkOwn(lua_State* L, int world, int index);

    static int add(lua_State* L);
    static int remove(lua_State* L);

    // Moves an instance of the world to a transform without motion with `world:teleport(instance, transform)`.
    static int teleport(lua_State* L);
    static int raycast(lua_State* L);
    static int raycastAll(lua_State* L);
    static int point(lua_State* L);
    static int queryFrustum(lua_State* L);
    static void readRaycastFields(lua_State* L, const lua::Options& fields, haylen::graphics3d::RenderWorld3D::RaycastOptions& options);

    // Set the fields that the tables of hits, picks and queries share into the table on the top of the stack: the instance with the part that holds it, and the place on its surface.
    static void setInstance(lua_State* L, haylen::graphics3d::MeshInstance3D instance, int world);
    static void setPlace(lua_State* L, std::uint32_t copy, std::uint32_t submesh, haylen::math::Vec3 point, float distance);

    // Pushes the userdata of a part of a kind that Lua has, which names the world at `world`, and returns whether it did.
    static bool pushPart(lua_State* L, const std::shared_ptr<haylen::graphics3d::RenderWorld3D::Part>& part, int world);
    static int getMinDistance(lua_State* L);
    static int setMinDistance(lua_State* L);
    static int getMaxDistance(lua_State* L);
    static int setMaxDistance(lua_State* L);
    template <typename Handle, auto Contains> static int contains(lua_State* L);
    static int containsThing(lua_State* L);
    [[nodiscard]] static std::span<const haylen::graphics3d::MeshInstance3D> readInstances(lua_State* L, int index);
    static int newInstanceList(lua_State* L);
    [[nodiscard]] static std::span<const float> readPlaces(lua_State* L, int index, std::size_t instances, std::size_t floats);
    static int setTransforms(lua_State* L);
    static int writeTransforms(lua_State* L);

    static int getAttributes(lua_State* L);
    static int setAttributes(lua_State* L);

    // Gives an instance copies with `world:setBatch(instance, copies[, {tints, customData, attributes, lightMapPlaces, visible}])`, a float buffer of 16 floats for each copy and one for each list of `Copies3D::Floats`, or the copies that a compute program writes with `world:setBatch(instance, records, {count, bounds})`, and draws it at its own transform again with `world:clearBatch(instance)`.
    static int setBatch(lua_State* L);
    static int clearBatch(lua_State* L);
    static int getBatched(lua_State* L);
    static int getBatchSize(lua_State* L);
    static int getSize(lua_State* L);
    static int getTime(lua_State* L);
    static int setTime(lua_State* L);
    static int getTimeScale(lua_State* L);
    static int getEnvironment(lua_State* L);
    static int setEnvironment(lua_State* L);
    static int getFog(lua_State* L);
    static int setFog(lua_State* L);
    static int getEnvironmentRotation(lua_State* L);
    static int setEnvironmentRotation(lua_State* L);
    static int setTimeScale(lua_State* L);
    static int addLight(lua_State* L);
    static int removeLight(lua_State* L);
    static int getLightCount(lua_State* L);
    static int addOccluder(lua_State* L);
    static int removeOccluder(lua_State* L);
    static int getOccluderCount(lua_State* L);
    static int requestSceneDepth(lua_State* L);

    // The properties of an instance, which read and write its world through the getter and the setter of the world.
    template <auto Getter> static int getProperty(lua_State* L);
    template <auto Setter, typename Value> static int setProperty(lua_State* L);
    static int getMaterials(lua_State* L);
    static int setMaterials(lua_State* L);

    // The palette and the morph weights of an instance: the rows of its palette from and into a float buffer, the palette of a pose of a skin, and its weights as a list or from a float buffer.
    static int setPalette(lua_State* L);
    static int readPalette(lua_State* L);
    static int setPose(lua_State* L);
    static int getMorphWeights(lua_State* L);
    static int setMorphWeightList(lua_State* L);
    static int writeMorphWeights(lua_State* L);

    // The `count` floats of the float buffer at `index` from the position at `index + 1`, counted from 1, which the values that `what` names take. Throws `std::invalid_argument` for a buffer that holds fewer from that position.
    [[nodiscard]] static std::span<float> takeFloats(std::span<float> values, std::size_t count, std::string_view what);

    static int getOutline(lua_State* L);
    static int setOutline(lua_State* L);

    // The cloud of gaussian splats that an instance draws, or nil, which a cloud sets and a mesh ends.
    static int getSplats(lua_State* L);
    static int setSplats(lua_State* L);
    template <typename Handle, auto Contains> static int getValid(lua_State* L);
    template <typename Handle> static int equal(lua_State* L);

    // The properties of a light, which read and write one field of its options in its world.
    template <auto Field> static int getLightField(lua_State* L);
    template <auto Field> static int setLightField(lua_State* L);
    static int getStandardIntensity(lua_State* L);
    static int getCookie(lua_State* L);
    static int setCookie(lua_State* L);

    // The properties of an occluder, which read and write one field of its options in its world.
    template <auto Field> static int getOccluderField(lua_State* L);
    template <auto Field> static int setOccluderField(lua_State* L);

    // The mesh of an occluder, or `nil` for a rectangle.
    static int getOccluderMesh(lua_State* L);
    static int setOccluderMesh(lua_State* L);
    [[nodiscard]] static std::shared_ptr<const haylen::graphics3d::OccluderMesh3D> readOccluderMesh(lua_State* L, int index);
};

// The list of mesh instances that `world:newInstanceList` makes and that `world:setTransforms` and `world:writeTransforms` read in place.
using InstanceList3D = lua::HandleList<haylen::graphics3d::MeshInstance3D, &RenderWorld3DBinding::checkInstance>;

} // namespace haylen::lua::graphics3d

namespace haylen::lua {

template <> struct Type<graphics3d::InstanceList3D> {
    static constexpr const char* kName = "haylen.InstanceList3D";
    using Storage = graphics3d::InstanceList3D;
};

} // namespace haylen::lua
