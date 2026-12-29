#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/ClipGroups3D.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/CopyBlocks3D.hpp"
#include "haylen/3d/graphics/DecalInstance3D.hpp"
#include "haylen/3d/graphics/FogVolumeInstance3D.hpp"
#include "haylen/3d/graphics/LightInstance3D.hpp"
#include "haylen/3d/graphics/LightProbeGridInstance3D.hpp"
#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/OccluderInstance3D.hpp"
#include "haylen/3d/graphics/OccluderMesh3D.hpp"
#include "haylen/3d/graphics/ReflectionProbeInstance3D.hpp"
#include "haylen/3d/graphics/SceneDepth3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/graphics/WrittenCopies3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/FogVolume3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/LightProbeGrid3D.hpp"
#include "haylen/3d/lighting/LightProfile3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FrameThread.hpp"
#include "haylen/core/FunctionRef.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/nodes/PointerWorld.hpp"
#include "haylen/ui/input/PointerEvent.hpp"

namespace haylen::core {
template <typename T> class TypeBuilder;
}

namespace haylen::animation3d {
class Pose3D;
class Skin3D;
} // namespace haylen::animation3d

namespace haylen::graphics3d {

class Camera3D;
class ClipOwners3D;
class PostEffect3D;
class Renderer3D;

// What the 3D renderer draws: mesh instances placed in the world in meters and the lights that light them, kept in contiguous arrays, which an app fills directly or a tree of nodes keeps through its components, and which views draw through their cameras. The renderer keeps the data of each instance on the GPU and sends only what changed since the frame before. An instance with a batch draws its mesh once for each copy of the batch in one draw call, as grass, trees and crowds do. The world keeps its own time, which the surface shaders read and which moves by the time of each frame that draws it times its time scale. Every method runs on the frame thread, and a change from another one throws `std::logic_error` before it touches anything.
class RenderWorld3D final : public nodes::PointerWorld, public std::enable_shared_from_this<RenderWorld3D> {
  public:
    // The radius of bounds in meters from which on they do not tell where an instance is, such as the bounds of particles that nothing holds. Every view draws such an instance, and the cascades of a sun take their size and their depth from the other instances.
    static constexpr float kBoundless = 1.0e6F;

    // The most profiles that the lights of one world shine by, which the lights of a view read from the data of its lights.
    static constexpr std::size_t kMaxLightProfiles = 8;

    // A line of constant width around the silhouette of an instance as a view sees it, such as the mark of a selected object: its color in sRGB, its width in points of the screen, at most `kMaxOutlineWidth`, the share of its alpha where the instance lies behind other surfaces, so 0 hides that part and 1 draws it like the part in sight, the color of that part, or none for the color of the part in sight, how far a glow of its color fades out past the line in points, at most `kMaxOutlineGlow`, and how many times in a second its light goes down and up again. While the person asked the system for less motion, the pulse holds still.
    struct Outline {
        math::Color color = math::Color::white();
        float width = 2.0F;
        float hiddenOpacity = 0.35F;
        std::optional<math::Color> hiddenColor{};
        float glow = 0.0F;
        float pulse = 0.0F;

        friend bool operator==(const Outline&, const Outline&) = default;
    };

    // The widest outline and the farthest glow of an outline in points of the screen, and the fastest pulse of one in times a second, the 3 flashes that the guidelines for accessible content allow.
    static constexpr float kMaxOutlineWidth = 32.0F;
    static constexpr float kMaxOutlineGlow = 48.0F;
    static constexpr float kMaxOutlinePulse = 3.0F;

    // A mesh placed by a world matrix, drawn with the material of each submesh slot, the last material for the slots past the list, tinted by a color, seen by the cameras whose layers share a bit with its own between its least and most distance from the camera in meters, and casting the shadows of the lights that cast them when it asks, which every instance does unless it asks otherwise. An instance that is shadow only draws in no view and still casts the shadows it casts, as a stand-in of a character seen from its own eyes or a simple shape that casts the shadow of a detailed one does, and rays reach it only as they reach a hidden one. The bias of the levels of detail scales the share of the view that the instance takes when the renderer picks its level, so a bias above 1 keeps the finer levels longer.
    struct InstanceOptions {
        Mesh3D mesh{};
        std::vector<Material3D> materials{};
        math::Mat4 transform = math::Mat4::identity();
        math::Color tint = math::Color::white();

        // Four numbers of the app that the surface shaders and raw shaders of the instance read in their vertex stage, such as a random seed, the health of a unit or the damage of a part, which the copies of its batch share unless they hold their own.
        math::Vec4 customData{};

        // Up to `Copies3D::kMaxAttributes` more vectors that a surface shader reads with `haylen_instance_attribute` of `haylen/3d/attributes3d.glsl`, for the instance or for every copy of a batch whose copies hold none.
        std::vector<math::Vec4> attributes{};

        // The place of the instance in the light map of its materials, as `Copies3D::kWholeLightMap` describes, for the instance or for every copy of a batch whose copies hold none, so many instances share one light map and each keeps the light of its own place.
        math::Vec4 lightMapPlace = Copies3D::kWholeLightMap;
        std::uint32_t layers = 0xFFFFFFFFU;

        // The value from 0 to 255 that the masks of the post chain of a camera compare, such as 1 for the parts of a level that an effect of the lens leaves out.
        std::uint8_t stencil = 0;
        bool castsShadows = true;

        // Whether the shadows of the lights fall on the instance. One that takes none reads no shadow map, which suits a glowing sign or a far backdrop.
        bool receivesShadows = true;
        bool shadowOnly = false;
        bool visible = true;
        float minDistance = 0.0F;
        float maxDistance = std::numeric_limits<float>::infinity();
        float lodBias = 1.0F;

        // The place, in the space of the instance, whose distance from the camera orders its blended surfaces among those of other instances, and the center of its bounds without one. Instances that share a place always draw in the order they joined the world, such as a trail over the particles that leave it.
        std::optional<math::Vec3> sortPoint{};

        // The group of levels of detail that the instance is a member of, and the level at which the group shows it.
        LodGroup3D lodGroup{};
        std::uint32_t lodGroupLevel = 0;

        // The group whose clip planes cut the instance, beside those of its materials and of the camera that sees it.
        ClipGroup3D clipGroup{};

        // Whether the cameras skip the instance once its sphere lies out of their sight or behind an occluder. An instance whose shader draws it away from its sphere, such as a sign that keeps its size on the screen at any distance, turns it off.
        bool culled = true;
        std::optional<Outline> outline{};

        // Whether the skin of the mesh bends the instance by dual quaternions instead of matrices, which keeps the volume of twisted joints, such as a wrist or a shoulder, and holds no scale of the joints.
        bool dualQuaternions = false;
    };

    // A shape that hides what lies behind it from the cameras whose layers share a bit with its own, such as a wall, a floor or a large rock, which the app draws through instances of its own: the mesh, or without one the rectangle of `size` meters centered on the origin of the plane of `x` and `y`, placed by a transform that may scale, turn and move it. A camera skips every instance whose sphere lies wholly behind the occluders as seen from it. A rectangle and an open mesh hide from both of their sides. A shape covers no more than what it hides, so a rectangle for a wall with a door is two or three occluders around the door.
    struct OccluderOptions {
        math::Mat4 transform = math::Mat4::identity();
        math::Vec2 size{1.0F, 1.0F};
        std::shared_ptr<const OccluderMesh3D> mesh{};
        std::uint32_t layers = 0xFFFFFFFFU;
    };

    // An occluder in the world, which the renderer reads: its shape, which is the square of one meter for a rectangle, the matrix that takes the shape to the world and the sphere around it there.
    struct Occluder {
        math::Mat4 transform{};
        std::shared_ptr<const OccluderMesh3D> mesh{};
        math::Sphere3D bounds{};
        std::uint32_t layers = 0xFFFFFFFFU;
    };

    // The most decals that one view draws, the ones that cover the most of it.
    static constexpr std::size_t kMaxViewDecals = 256;

    // The most reflection probes that light one view, the ones that cover the most of it.
    static constexpr std::size_t kMaxViewReflectionProbes = 32;

    // The most grids of light probes that light one view, the ones that cover the most of it.
    static constexpr std::size_t kMaxViewLightProbeGrids = 16;

    // The most volumes of fog that one view of each tier shows, the ones that cover the most of it.
    static constexpr std::size_t kMaxViewFogVolumes = 32;
    static constexpr std::size_t kMaxPortableViewFogVolumes = 8;

    // A picture that the world projects onto the lit surfaces inside a box, such as a bullet hole, a stain, a poster or a road marking, without a mesh of its own: the box of `size` meters around its position, whose width runs along the `x` axis of its rotation, its height along its `y` axis and its depth along its `z` axis, and which projects along negative `z`, as a camera looks. The surfaces take it before their lights, so it lies on them exactly and takes their light and shadows. The width and the height of the box show the whole of its textures, or the part of them that `region` names in shares of their size, as a sheet of several decals gives.
    struct DecalOptions {
        math::Vec3 position{};
        math::Quat rotation = math::Quat::identity();
        math::Vec3 size{1.0F, 1.0F, 1.0F};

        // The color in sRGB, which multiplies the base color texture, and whose alpha times that of the texture is the share by which the decal covers the surface. A decal that covers no color leaves the base color of the surface and changes only what its other options name, as a puddle or a dent does.
        math::Color color = math::Color::white();
        graphics::Texture baseColorTexture{};
        bool coversColor = true;

        // The normals of the decal in its own space, as a normal texture of glTF holds them, which take the place of the normals of the surface.
        graphics::Texture normalTexture{};
        float normalScale = 1.0F;

        // The occlusion in the red channel, the roughness in the green one and the metallic share in the blue one, times `roughness` and `metallic`. Without the texture, a surface keeps each of the two that is unset.
        graphics::Texture ormTexture{};
        std::optional<float> metallic{};
        std::optional<float> roughness{};

        // The light that the decal gives off, its color in sRGB times its strength and the color of its texture, as the emission of a material.
        math::Color emissiveColor = math::Color::black();
        float emissiveStrength = 1.0F;
        graphics::Texture emissiveTexture{};

        math::Rect2D region{0.0F, 0.0F, 1.0F, 1.0F};

        // The largest angle in radians between the normal of a surface and the direction that the decal comes from, and the angle before it over which the decal fades away, so it never smears along the sides of what it lands on.
        float maxAngle = 1.396263F;
        float fadeAngle = 0.349066F;

        // The largest distance in meters from the camera, and the distance before it over which the decal fades away.
        float maxDistance = std::numeric_limits<float>::infinity();
        float fadeDistance = 1.0F;

        // The instances that take the decal, those whose layers share a bit with its own.
        std::uint32_t layers = 0xFFFFFFFFU;

        // A decal of a higher order lies over those of a lower one, and among decals of one order the one added last.
        int order = 0;
        bool visible = true;

        friend bool operator==(const DecalOptions&, const DecalOptions&) = default;
    };

    // A decal of the world with the number of its turn, which grows with every decal that the world adds.
    struct Decal {
        DecalOptions options{};
        std::uint64_t turn = 0;
    };

    // A reflection probe of the world with the number of its turn, which grows with every probe that the world adds, and the count of the refreshes that the app asked it for.
    struct ReflectionProbe {
        lighting3d::ReflectionProbe3D probe{};
        std::uint64_t turn = 0;
        std::uint64_t refreshes = 0;
    };

    // A grid of light probes of the world, as a reflection probe is one.
    struct LightProbeGrid {
        lighting3d::LightProbeGrid3D grid{};
        std::uint64_t turn = 0;
        std::uint64_t refreshes = 0;
    };

    // A volume of fog of the world with the number of its turn.
    struct FogVolume {
        lighting3d::FogVolume3D volume{};
        std::uint64_t turn = 0;
    };

    // Which instances a ray reaches: those seen by the layers and, unless it asks for them, only the visible ones that are not shadow only. The camera that the person looks through and the size of its view in points of the screen tell how the sprites and texts that turn toward a camera or keep their size on the screen lie, so the ray meets them where the person sees them. Without a camera they turn toward the origin of the ray, and the ray passes those that keep their size on the screen. A ray meets the lines and the points of `Lines3D` and `Points3D` also where it passes them by up to `threshold` meters and `screenThreshold` points of the screen past their edge, as a finger that taps near a thin line does, and without a camera a width in points of the screen counts as 0.
    struct RaycastOptions {
        std::uint32_t layers = 0xFFFFFFFFU;
        bool hidden = false;
        const Camera3D* camera = nullptr;
        math::Vec2 viewSize{};
        float threshold = 0.0F;
        float screenThreshold = 0.0F;
    };

    // Which instances a frustum reaches, in the terms of a ray, where a sprite or a text that turns toward a camera or keeps its size on the screen needs the camera, whether it takes only what lies inside it as a whole, and whether it takes what a ray could meet and the frustum leaves out instead.
    struct FrustumOptions {
        RaycastOptions reach{};
        bool whole = false;
        bool inverted = false;
    };

    // An instance that a frustum reaches and the copy of its batch, 0 for an instance without a batch.
    struct Reached {
        MeshInstance3D instance{};
        std::uint32_t copy = 0;
    };

    // Where a ray meets an instance of a pickable mesh, or a pickable sprite or text, in the world, with what `Mesh3D::raycast` reports and the copy of its batch that it met, 0 for an instance without a batch. A sprite gives the place in its texture and a text the place in its block, from the top left at 0 to the bottom right at 1, besides a text along a path, whose letters give none. A line and a point give the nearest place on their middle, the place of the point, or of the point that the segment starts from, among their points as the triangle, and a line the share of the way along the segment as the first texture coordinate. The cap that closes the cut of a clip plane has no triangle: it gives the submesh whose material or group asks for it, the side of the plane that is cut away as the normal and the place in its pattern.
    struct Hit {
        MeshInstance3D instance{};
        std::uint32_t copy = 0;
        std::uint32_t submesh = 0;
        std::uint32_t triangle = 0;
        math::Vec3 point{};
        math::Vec3 normal{};
        math::Vec3 smoothNormal{};
        math::Vec2 uv{};
        bool front = true;
        bool cap = false;
        float distance = 0.0F;
    };

    // The batch of an instance: its copies, the sphere around the copies that draw in the space of the instance, the longest axis that a matrix of one of them scales, by which the sphere grows as the palette and the morph weights of the instance move its mesh, how many copies draw and how many of those a matrix mirrors, the revision of the copies, which grows with every change, whether the instance is batched, which draws nothing while no copy draws, the copies that a compute program writes, whose box in the world the sphere then holds, and the blocks of the copies, which `prepareCopyBlocks` brings up to date once a change left them behind.
    struct Batch {
        Copies3D copies{};
        std::optional<WrittenCopies3D> written{};
        math::Sphere3D bounds{};
        float scale = 0.0F;
        std::uint32_t shown = 0;
        std::uint32_t mirrored = 0;
        std::uint32_t revision = 0;
        bool batched = false;
        CopyBlocks3D blocks{};
        bool blocksBehind = false;
    };

    // How `writeTransforms` reads the transforms it takes: a uniform scale for transforms of a world built at another scale than meters, which multiplies their positions and the scale that each instance keeps.
    struct TransformOptions {
        float scale = 1.0F;
    };

    // The floats of one instance in `writeTransforms`: the position and the rotation as `x`, `y`, `z` and `w`, the layout in which 3D physics bodies and 3D nodes hand over their transforms.
    static constexpr std::size_t kTransformFloats = 7;

    // How far the contours of the materials of an instance reach past its surface: the widest line in meters of the mesh, and the widest in points of the screen.
    struct ContourReach {
        float meters = 0.0F;
        float points = 0.0F;

        // The reach of these lines and of the contour of the material.
        [[nodiscard]] ContourReach join(const Material3D& material) const noexcept;
    };

    // The arrays of the instances, one entry for each instance at the same place in every array, which the renderer reads, with the slot of the handle of each instance and the generation of each slot, which together tell the instance that a place holds, and 1 at each place whose instance teleported since the renderer last took the changes. The palette of each instance holds the rows of its matrices, 12 floats for each joint of the skin of its mesh, its morph weights one for each target of its mesh, and its deformation version changes with each of them and with the way its skin bends, to a number that no other instance of the world took, and 1 marks each place whose skin bends by dual quaternions. The copies of a batch take the palette and the morph weights of their instance. The scale of each instance is negative on x for a matrix that mirrors its mesh. A removal moves the last instance into the place it leaves.
    struct Instances {
        std::span<const Mesh3D> meshes;
        std::span<const std::vector<Material3D>> materials;
        std::span<const math::Mat4> transforms;
        std::span<const math::Vec3> scales;
        std::span<const math::Sphere3D> bounds;
        std::span<const ContourReach> contours;
        std::span<const math::Color> tints;
        std::span<const math::Vec4> customData;
        std::span<const std::vector<math::Vec4>> attributes;
        std::span<const math::Vec4> lightMapPlaces;
        std::span<const std::uint32_t> layers;
        std::span<const std::uint8_t> stencils;
        std::span<const std::uint8_t> castsShadows;
        std::span<const std::uint8_t> receivesShadows;
        std::span<const std::uint8_t> shadowOnly;
        std::span<const std::uint8_t> visible;
        std::span<const std::uint32_t> slots;
        std::span<const std::uint32_t> generations;
        std::span<const std::uint8_t> teleported;
        std::span<const math::Vec2> drawDistances;

        // A number that grows with every instance the world takes, so the instances keep the order they joined in whatever slots and places they hold.
        std::span<const std::uint64_t> arrivals;
        std::span<const float> lodBiases;
        std::span<const std::optional<math::Vec3>> sortPoints;
        std::span<const std::uint8_t> culled;
        std::span<const Batch> batches;
        std::span<const std::vector<float>> palettes;
        std::span<const std::vector<float>> morphWeights;
        std::span<const std::uint32_t> deformVersions;
        std::span<const std::uint8_t> dualQuaternions;
        std::span<const std::optional<Outline>> outlines;
        std::span<const std::optional<Splats3D>> splats;

        // The place of each slot, and the instances that joined a group of levels of detail by their slots, which end after the last one that did.
        std::span<const std::uint32_t> placesOfSlots;
        std::span<const LodGroups3D::Member> members;

        // The clip group of each instance, which may name a group that the world removed since and that cuts nothing, and the groups of the world.
        std::span<const ClipGroup3D> clipGroups;
        const ClipGroups3D* clips = nullptr;

        // What the instance is in its group of levels of detail, or null without one.
        [[nodiscard]] const LodGroups3D::Member* getMember(std::size_t place) const noexcept {
            const std::uint32_t slot = slots[place];
            return slot < members.size() && members[slot].group != LodGroups3D::kNone ? &members[slot] : nullptr;
        }

        // Whether the matrix of the instance mirrors its mesh, which turns the corners of its triangles the other way around on the screen.
        [[nodiscard]] bool isMirrored(std::size_t place) const noexcept {
            return scales[place].x < 0.0F;
        }

        // How many copies of the instance draw mirrored, or as their mesh was made: the copies of its batch, or the instance itself.
        [[nodiscard]] std::uint32_t getCopyCount(std::size_t place, bool mirrored) const noexcept {
            const Batch& batch = batches[place];
            const std::uint32_t count = batch.batched ? batch.shown : 1U;
            const std::uint32_t turned = isMirrored(place) && !batch.written ? count - batch.mirrored : batch.mirrored;
            return mirrored ? turned : count - turned;
        }

        // Whether the renderer draws the copies of the instance by their blocks. The copies of a blended surface draw in the order of the app instead, all at one level of detail.
        [[nodiscard]] bool drawsBlocks(std::size_t place) const noexcept;

        // The place of the first record of a block, whose copies lie one after another among those of the batch that draw mirrored or not.
        [[nodiscard]] std::uint32_t getFirstRecord(std::size_t place, const CopyBlocks3D::Block& block) const noexcept;
    };

    // How a view that draws the world in the frame sees it: the world, its camera, the whole area of its destination, in whose units the camera places points and casts rays, such as the design units of the screen, the pixels of the view and the point that the viewer sees from, the middle of the eyes for a view of a headset. A view that shows one picture of the world on the screen has its order among the views and canvases there, and the view of an eye, of a capture or of a render target has none. Each view that the app draws with one eye has its number among those of the frame, from 1, which the surface shaders read in the third number of `haylen_screen_light`, and every other view has 0. Nobody sees a hidden view, which only draws an image that the world reads, such as a face of a sky or of a reflection probe, or compiles what the world needs.
    struct View {
        const std::shared_ptr<RenderWorld3D>& world;
        const Camera3D& camera;
        math::Rect2D destination{};
        math::Vec2 pixels{};
        math::Vec3 viewer{};
        std::optional<int> screenOrder{};
        std::uint32_t number = 0;
        bool hidden = false;
    };

    // A thing that keeps instances of its own in a world, such as a `Sprite3D`, a `Text3D` or an effect of a plugin, which one world holds at a time. The world asks it to bring its instances up to date before the views of a frame draw it, so its setters only note what changed and a part that holds still costs one call.
    class Part {
      public:
        virtual ~Part() = default;

        Part(const Part&) = delete;
        Part& operator=(const Part&) = delete;

        // Adds, changes or removes its instances in the world that holds it. It runs on the frame thread, once for each view that draws the world, and what it leaves as it is must cost nothing. The textures of the frame reach the device after it and before any pass, so what it draws goes into a step of the render graph.
        virtual void prepare(RenderWorld3D& world) = 0;

        // Draws what the surfaces of the part show in a view that the app draws of the world with one eye, before that view joins the frame, such as the world that water mirrors, with `Renderer3D::render` into a capture whose options set `feedsWorld`.
        virtual void precede(Renderer3D& renderer, const View& view);

        // An effect that a part gives a view, with the name that the log and a capture of the GPU show it by and a number that changes with everything that the part tells it, so a view that held still starts to gather its light again, or no effect.
        struct Effect {
            std::string_view name{};
            std::shared_ptr<PostEffect3D> value{};
            std::uint64_t revision = 0;
        };

        // The effect that a view of the world runs on its light before those that its camera names, such as the water around a camera that dives. The world asks for it as each view joins the frame, and the default gives none.
        [[nodiscard]] virtual Effect getEffect(const RenderWorld3D& world, const View& view);

        // Hears of each view that the app draws of the world in the frame, before `prepare`, such as to follow its camera or to take the detail that the view shows.
        virtual void see(const View& view);

        // Whether the part shows less than the views that it heard of ask for while it makes the rest, such as the chunks of a terrain close to a camera that just came there, which a capture waits for. The default answers false.
        [[nodiscard]] virtual bool isLoading() const noexcept;

        // Whether the instance is one of its own, by which `RenderWorld3D::findPart` finds the part of a hit.
        [[nodiscard]] virtual bool owns(MeshInstance3D instance) const noexcept;

        // The nearest place where the ray meets the part in the world that holds it, for what it draws without a pickable mesh, such as the quad of a sprite that turns toward the camera, or nothing. The hit names one of its instances, and a part leaves out what the options do not reach.
        [[nodiscard]] virtual std::optional<Hit> raycast(const RenderWorld3D& world, const math::Ray3D& ray, const RaycastOptions& options) const;

        // The instance of the part that a frustum takes by the options in the world that holds it, for what it draws without a pickable mesh, as `raycast` answers for a ray, or nothing, also with inverted options for what no ray could meet.
        [[nodiscard]] virtual std::optional<MeshInstance3D> findInside(const RenderWorld3D& world, const math::Frustum3D& frustum, const FrustumOptions& options) const;

        // Whether an instance keeps a pointer from what lies behind it, such as a pane of glass that a model marks as not selectable, which every press goes through, or an area that shows nothing and takes the press for the small button in it.
        enum class Cover : std::uint8_t {
            WhileShown,
            Never,
            Always,
        };

        // How the instance covers what lies behind it from a pointer that presses, or from one that hovers. The first part that answers something else than `WhileShown`, which is the default, decides.
        [[nodiscard]] virtual Cover getCover(MeshInstance3D instance, bool pressing) const;

        // Whether `getCover` may answer `Always` now, for which the world casts its pointers at its hidden instances too, whose triangles every cast then tests. The default answers false.
        [[nodiscard]] virtual bool coversHidden() const;

        // Whether the instance is one of its own that hears pointers, which `RenderWorld3D::point` then hands it.
        [[nodiscard]] virtual bool takesPointers(MeshInstance3D instance) const;

        // Hears a pointer whose ray meets an instance that takes pointers, or that the part holds since its press, and returns whether it takes it. The hit is where the ray meets the instance, or null once a pointer that the part holds left it or meets something else first. A pointer of the screen has its place in the framebuffer, and one that an aim casts has none.
        virtual bool handlePointer(const ui::PointerEvent& event, const math::Ray3D& ray, const Hit* hit);

        // Whether a pointer that the part took, or its wheel for an event of that kind, belongs to the part alone, so the controls of cameras and the gameplay leave it. The default keeps every pointer it took, and a part that only listens, such as nodes that hear clicks, answers false.
        [[nodiscard]] virtual bool isUsingPointer(const ui::PointerEvent& event) const;

        // Hears that the origin of the world moved by the offset, before anything draws there, and moves the positions that it keeps itself, such as with `math::DVec3::rebase`. The world moves the instances of every part. The default does nothing.
        virtual void shiftOrigin(const math::DVec3& offset);

        // Takes its instances out of the world, which lets go of it or ends.
        virtual void leave(RenderWorld3D& world) noexcept = 0;

        // The group whose clip planes cut every instance that `owns` names, from the next view that draws the world. A group of another world and one that its world removed cut nothing.
        void setClipGroup(ClipGroup3D value) noexcept {
            regrouped = regrouped || value != clipGroup;
            clipGroup = value;
        }
        [[nodiscard]] ClipGroup3D getClipGroup() const noexcept {
            return clipGroup;
        }

        [[nodiscard]] bool isInWorld() const noexcept {
            return holder != nullptr;
        }
        [[nodiscard]] bool isInWorld(const RenderWorld3D& world) const noexcept {
            return holder == &world;
        }

      protected:
        Part() = default;

      private:
        friend class RenderWorld3D;

        const RenderWorld3D* holder = nullptr;
        ClipGroup3D clipGroup{};

        // Whether the group changed since the instances took it, and the arrivals of the world by then, past which the instances have yet to take it.
        bool regrouped = false;
        std::uint64_t groupedArrivals = 0;
    };

    RenderWorld3D() = default;
    ~RenderWorld3D() override;
    RenderWorld3D(const RenderWorld3D&) = delete;
    RenderWorld3D& operator=(const RenderWorld3D&) = delete;

    static void describe(core::TypeBuilder<RenderWorld3D>& type);

    // The place in the world that the zero of its positions stands for, which the render world of a scene takes from the 3D node tree. Another origin moves everything that the world holds, its instances, lights, decals, reflection probes, occluders, levels of detail and parts, so each one stays where it is, and the views keep what they gathered over the last frames. Throws `std::invalid_argument` for an origin that is not finite.
    [[nodiscard]] const math::DVec3& getOrigin() const noexcept {
        return origin;
    }
    void setOrigin(const math::DVec3& value);

    // Adds an instance. Throws `std::invalid_argument` for an invalid mesh, no material, an invalid material, or a transform or a tint that is not finite.
    MeshInstance3D add(const InstanceOptions& options);

    // Throws `std::invalid_argument` for the options that `add` refuses whatever the world holds, before a caller changes an instance that has them.
    static void checkOptions(const InstanceOptions& options);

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

    // Places many instances at once from seven floats for each handle, in the order of `kTransformFloats`, so the transforms that `physics3d::PhysicsWorld3D::readTransforms` or `nodes3d::NodeTree3D::readTransforms` write place the instances as they are. Each instance takes the position times the scale of the options and the normalized rotation and keeps its scale, the one of the last matrix that `add`, `setTransform`, `setTransforms` or `teleport` gave it times the scale of the options, so an instance whose position and rotation hold still keeps its transform exactly, and an instance that takes the floats and the scale of its last placement again is left as it is without composing its matrix. Throws `std::invalid_argument` for a scale of the options that is not finite or not above 0, unless the values hold seven floats for each handle, for a handle that names no instance, for an instance whose last matrix held a shear, which a position and a rotation cannot keep, and for a position that is not finite or a rotation that is not finite or has a length of 0, before it moves any instance.
    void writeTransforms(std::span<const MeshInstance3D> instances, std::span<const float> values, const TransformOptions& options);

    // Moves the instance to the transform without motion, as a jump to another place, so the views that follow the motion of their surfaces, such as temporal antialiasing and the effects of the screen, take it as new where it lands instead of smearing it from where it was. A teleport to the transform that the instance holds changes nothing, so a view that stands still keeps its history.
    void teleport(MeshInstance3D instance, const math::Mat4& value);
    void setMesh(MeshInstance3D instance, const Mesh3D& value);
    void setMaterials(MeshInstance3D instance, std::vector<Material3D> value);
    void setTint(MeshInstance3D instance, math::Color value);

    // Throws also for numbers that are not finite.
    void setCustomData(MeshInstance3D instance, math::Vec4 value);

    // Throws also for more than `Copies3D::kMaxAttributes` attributes and for numbers that are not finite.
    void setAttributes(MeshInstance3D instance, std::span<const math::Vec4> values);

    // Throws also for numbers that are not finite and for a negative size.
    void setLightMapPlace(MeshInstance3D instance, math::Vec4 value);
    void setLayers(MeshInstance3D instance, std::uint32_t value);
    void setStencil(MeshInstance3D instance, std::uint8_t value);
    void setCastsShadows(MeshInstance3D instance, bool value);
    void setReceivesShadows(MeshInstance3D instance, bool value);
    void setShadowOnly(MeshInstance3D instance, bool value);
    void setVisible(MeshInstance3D instance, bool value);

    // Throws also for distances that are not numbers of 0 or more in order, of which the most may be infinite.
    void setDrawDistance(MeshInstance3D instance, float minDistance, float maxDistance);

    // Throws also for a bias that is not a finite number above 0.
    void setLodBias(MeshInstance3D instance, float value);

    // Throws also for a place that is not finite.
    void setSortPoint(MeshInstance3D instance, std::optional<math::Vec3> value);
    void setCulled(MeshInstance3D instance, bool value);

    // Bends an instance of a skinned mesh by a palette: one affine matrix for each joint of the skin of its mesh, from the space of the mesh before the skin bends it into the space of the mesh in the pose, as `animation3d::Skin3D::computePalette` writes them, or 12 floats for each joint that hold the first three rows of its matrix, as `animation3d::Skin3D::writeRows` writes them and a float buffer shared with Lua holds them. The mesh takes the first matrices, one for each of its joints, so a palette of a whole skin bends a mesh whose vertices name only its first joints. An instance takes the identity for each joint when it is added or takes another mesh, which shows the mesh as it was made. Allocates nothing. Throws also for a mesh without a skin, fewer matrices than the joints of its skin, and values that are not finite.
    void setPalette(MeshInstance3D instance, std::span<const math::Mat4> value);
    void setPalette(MeshInstance3D instance, std::span<const float> rows);

    // Bends an instance of a skinned mesh by the palette of a pose of a skin of at least as many joints as the skin of its mesh, as of the last `animation3d::Pose3D::computeModelMatrices` of the pose. Allocates nothing once the world posed a skin of as many joints. Throws as `setPalette` does, and as `animation3d::Skin3D::computePalette` does.
    void setPose(MeshInstance3D instance, const animation3d::Skin3D& skin, const animation3d::Pose3D& pose);

    // Bends the instance by dual quaternions while its mesh has a skin, which the GPU takes from the rotation and the translation of the matrix of each joint of its palette, or by the matrices themselves, as `InstanceOptions::dualQuaternions` describes. Allocates nothing. Throws `std::invalid_argument` for a palette that scales an axis of a joint to zero, which no dual quaternion bends, and so do `setPalette` and `setPose` while the instance bends by dual quaternions.
    void setDualQuaternions(MeshInstance3D instance, bool value);

    // Moves an instance of a mesh with morph targets by their weights, one for each target, which may be negative or above one as glTF allows. Every weight is 0 when an instance is added or takes another mesh. Allocates nothing. Throws also for a mesh without morph targets, another count of weights than its targets, and weights that are not finite.
    void setMorphWeights(MeshInstance3D instance, std::span<const float> value);

    // Draws the outline around the instance in every view that sees it, or none. Throws also for a color whose channels are not finite numbers from 0 to 1, a width that is not a finite number above 0 and at most `kMaxOutlineWidth`, a glow outside 0 to `kMaxOutlineGlow`, a pulse outside 0 to `kMaxOutlinePulse`, a share of the hidden part that is not a finite number from 0 to 1, or an instance that draws a cloud of splats.
    void setOutline(MeshInstance3D instance, const std::optional<Outline>& value);

    // Throws `std::invalid_argument` for the values that `setOutline` refuses for every instance.
    static void checkOutline(const std::optional<Outline>& value);

    // Throws `std::invalid_argument` for a bias of the levels of detail that `add` refuses.
    static void checkLodBias(float value);

    // Draws a cloud of gaussian splats with the instance, which takes the mesh and the material of the cloud, casts no shadow whatever `setCastsShadows` asks and keeps its other options, while the renderer orders the splats of the cloud for the views that draw it. A mesh that `setMesh` gives the instance later ends the cloud. Throws also for an invalid cloud and for an instance with a batch or an outline, which `setBatch` and `setOutline` refuse for an instance of a cloud too, while `setMaterials` refuses it since the cloud colors its splats itself.
    void setSplats(MeshInstance3D instance, const Splats3D& value);

    [[nodiscard]] const Mesh3D& getMesh(MeshInstance3D instance) const;
    [[nodiscard]] const std::optional<Splats3D>& getSplats(MeshInstance3D instance) const;
    [[nodiscard]] const std::vector<Material3D>& getMaterials(MeshInstance3D instance) const;
    [[nodiscard]] const math::Mat4& getTransform(MeshInstance3D instance) const;
    [[nodiscard]] math::Color getTint(MeshInstance3D instance) const;
    [[nodiscard]] math::Vec4 getCustomData(MeshInstance3D instance) const;
    [[nodiscard]] std::span<const math::Vec4> getAttributes(MeshInstance3D instance) const;
    [[nodiscard]] math::Vec4 getLightMapPlace(MeshInstance3D instance) const;
    [[nodiscard]] std::uint32_t getLayers(MeshInstance3D instance) const;
    [[nodiscard]] std::uint8_t getStencil(MeshInstance3D instance) const;
    [[nodiscard]] bool isCastingShadows(MeshInstance3D instance) const;
    [[nodiscard]] bool isReceivingShadows(MeshInstance3D instance) const;
    [[nodiscard]] bool isShadowOnly(MeshInstance3D instance) const;
    [[nodiscard]] bool isVisible(MeshInstance3D instance) const;
    [[nodiscard]] math::Vec2 getDrawDistance(MeshInstance3D instance) const;
    [[nodiscard]] float getLodBias(MeshInstance3D instance) const;
    [[nodiscard]] std::optional<math::Vec3> getSortPoint(MeshInstance3D instance) const;
    [[nodiscard]] bool isCulled(MeshInstance3D instance) const;
    [[nodiscard]] bool hasDualQuaternions(MeshInstance3D instance) const;
    [[nodiscard]] const std::optional<Outline>& getOutline(MeshInstance3D instance) const;

    // How many instances draw an outline, so a renderer whose worlds draw none pays nothing for outlines, and how many draw a cloud of splats.
    [[nodiscard]] std::size_t getOutlinedCount() const noexcept {
        return outlinedCount;
    }

    [[nodiscard]] std::size_t getSplatsCount() const noexcept {
        return splatsCount;
    }

    // The rows of the palette of an instance, 12 floats for each joint, and its morph weights, empty for a mesh without a skin or without morph targets.
    [[nodiscard]] std::span<const float> getPalette(MeshInstance3D instance) const;
    [[nodiscard]] std::span<const float> getMorphWeights(MeshInstance3D instance) const;

    // The level of detail that the renderer drew the instance with last, 0 for the first, which it keeps for each instance so a level changes only past a margin around its screen size.
    [[nodiscard]] std::uint32_t getLodLevel(MeshInstance3D instance) const;
    [[nodiscard]] std::span<std::uint8_t> getLodLevels() noexcept {
        return lodLevels;
    }
    [[nodiscard]] std::span<const std::uint8_t> getLodLevels() const noexcept {
        return lodLevels;
    }

    // Casts the ray against the instances of pickable meshes that the options reach, through the sphere around each and then the tree of its mesh, and against the pickable sprites and texts and what other parts answer, and returns the nearest hit. A batched instance meets the ray with every copy of its batch. The ray passes the places that the clip planes of the groups and the material of an instance cut away, and those of the camera of the options, and ends at a cap that closes such a cut where the body is solid behind it. A skinned or morphed mesh meets it bent by the palette and the weights of its instance, as the views draw it, while the motion that a vertex animation or a shader gives its vertices stays out, which only `Renderer3D::pick` sees. The ray passes an instance or a copy that its transform squashes flat, as a scale of 0 along one axis does. The instances of meshes that are not pickable stay out.
    [[nodiscard]] std::optional<Hit> raycast(const math::Ray3D& ray, const RaycastOptions& options) const;

    // Casts the ray as `raycast` does and fills `hits` with the nearest hit of every instance that it meets, and of every copy of a batch, from the start of the ray.
    void raycastAll(const math::Ray3D& ray, std::vector<Hit>& hits, const RaycastOptions& options) const;

    // Whether the instance and the copy that a ray met show in the views, and not only in the shadows, such as a hit of a ray that also reached the hidden instances.
    [[nodiscard]] bool isShown(const Hit& hit) const;

    // Fills `found` with every instance that a ray could meet and that the frustum reaches, and every copy of a batch, such as what a person selects with the frustum of `Camera3D::getFrustum`. It tells by the triangles of the first level of each mesh, in the pose of its instance, so a frustum that reaches only the empty corners of the bounds of an instance leaves it out. An instance that its clip planes cut away as a whole stays out too.
    void queryFrustum(const math::Frustum3D& frustum, std::vector<Reached>& found, const FrustumOptions& options) const;

    // Draws the mesh of the instance once for each copy that is visible, placed by its matrix in the space of the instance, so the transform of the instance moves the whole batch. The copies take the palette and the morph weights of the instance, so every copy of a skinned or morphed mesh shows the same pose, as a crowd that moves in step does, while the copies of a vertex animation each play their own custom data. The form without the other lists takes the matrices alone. Throws `std::invalid_argument` as `Copies3D::check` does, for a handle that names no instance and for an instance that draws a cloud of splats, and keeps the batch of the instance then.
    void setBatch(MeshInstance3D instance, const Copies3D& copies);
    void setBatch(MeshInstance3D instance, std::span<const math::Mat4> matrices);

    // Draws the copies that floats hold, as `Copies3D::read` reads them.
    void setBatch(MeshInstance3D instance, std::span<const float> matrices, const Copies3D::Floats& floats = {});

    // Draws the copies that a compute program writes, with the materials, the tier of effects and the shadows of any batch, while rays, frustums and picks pass through them, since the CPU never sees them. The world draws the records as they are when a view draws, and a call for each frame that writes them tells the shadows and the effects that they moved. Throws `std::invalid_argument` as `WrittenCopies3D::check` does, as the other forms do and for an instance whose place in its light map is not the whole image, which the records hold no place of.
    void setBatch(MeshInstance3D instance, const WrittenCopies3D& copies);

    // Draws the instance once again at its own transform.
    void clearBatch(MeshInstance3D instance);
    [[nodiscard]] bool isBatched(MeshInstance3D instance) const;
    [[nodiscard]] const Batch& getBatch(MeshInstance3D instance) const;

    // The sphere around the instance in the world, which culling reads. The sphere of an instance of a skinned mesh follows the spheres of its joints in its palette, and morph weights grow it by the farthest that their targets move a vertex.
    [[nodiscard]] const math::Sphere3D& getBounds(MeshInstance3D instance) const;

    // Throws `std::invalid_argument` for a transform that is not finite, as `add` does, for a part that checks one before it joins a world.
    static void checkTransform(const math::Mat4& value);

    // What the matrix of an instance scales each axis by, negative on x for a matrix that mirrors, and whether it shears, so no position, rotation and scale hold it.
    struct Scale {
        math::Vec3 axes{1.0F, 1.0F, 1.0F};
        bool sheared = false;
    };
    [[nodiscard]] static Scale measureScale(const math::Mat4& value) noexcept;

    // Throws `std::invalid_argument` for the `kTransformFloats` floats of a placement that `writeTransforms` refuses, a position that is not finite or a rotation of 0.
    static void checkPlacement(std::span<const float> values);

    // The matrix of the floats of a placement with the scale of each axis, all of it times the factor, as `writeTransforms` places an instance.
    [[nodiscard]] static math::Mat4 composeTransform(std::span<const float> values, math::Vec3 scale, float factor = 1.0F);

    [[nodiscard]] Instances getInstances() const noexcept;

    // A number that grows as an instance joins or leaves the world or takes other materials, so what looks for the instances of a material walks through them only then.
    [[nodiscard]] std::uint64_t getMaterialsVersion() const noexcept {
        return materialsVersion;
    }

    // Adds a part, whose instances show from the next view that draws the world. Throws `std::invalid_argument` for no part and for a part that a world already holds.
    void addPart(std::shared_ptr<Part> part);

    // Takes a part and its instances out of the world, and does nothing for a part that the world does not hold.
    void removePart(const Part& part) noexcept;
    [[nodiscard]] std::size_t getPartCount() const noexcept {
        return parts.size();
    }

    // The sphere around the mesh of the instance at a place in its pose, in the space of the mesh, and a sphere as a matrix places it in the world, by which the renderer and the rays leave out the copies of a batch that they never reach.
    [[nodiscard]] math::Sphere3D getMeshSphere(std::uint32_t place) const noexcept;
    [[nodiscard]] static math::Sphere3D placeBounds(const math::Sphere3D& local, const math::Mat4& transform) noexcept;

    // The part that holds the instance, such as the sprite or the text that a ray met, or null for an instance that the app added itself.
    [[nodiscard]] std::shared_ptr<Part> findPart(MeshInstance3D instance) const;

    // Tells every part of a view that draws the world in the frame, which the renderer does as the app draws it.
    void seeParts(const View& view);
    void precedeParts(Renderer3D& renderer, const View& view);

    // Whether any part still loads what the views of the last frame asked for.
    [[nodiscard]] bool isLoading() const noexcept;

    // Adds the effects that the parts give a view, which the renderer asks for as the view joins the frame.
    void gatherEffects(const View& view, std::vector<Part::Effect>& effects) const;

    // Brings the instances of every part up to date, which the renderer does before it draws the world.
    void prepareParts();

    // Brings the blocks of the batches that changed up to date, which the renderer does before it draws the world: those of the meshes with levels of detail, and of every other batch from a count of copies on. The meshes that a skin or morph targets bend and the copies that a compute program writes take none.
    void prepareCopyBlocks(std::size_t minCopies);

    // The places of the batches with blocks, and the level that a view shows each block of one at, which starts the choice of the next frame and gives the shadows the shape of the surface.
    [[nodiscard]] std::span<const std::uint32_t> getBlocked() const noexcept {
        return blocked.list;
    }
    void keepBlockLevels(std::uint32_t place, std::span<const std::uint8_t> levels) noexcept {
        batches[place].blocks.keepLevels(levels);
    }

    // Asks the renderer for the depth of what the next views of the world show and returns the one that the last views drew, which a compute program reads until a view draws another. A call asks for one frame, so what reads the depth in every frame calls it in every frame, and the image leaves once a frame draws the world and nothing asked. It holds nothing before the first view that draws it and on a device that samples no depth of the views.
    [[nodiscard]] std::shared_ptr<const SceneDepth3D> requestSceneDepth();

    // The depth that a view of the frame draws, or null when nothing asked for it since the last call, which the renderer makes once for each frame that draws the world.
    [[nodiscard]] std::shared_ptr<SceneDepth3D> takeSceneDepthRequest() noexcept;

    // Casts the ray of a pointer that presses, or of one that hovers, and returns the nearest hit that covers what lies behind it, as `Part::getCover` answers.
    [[nodiscard]] std::optional<Hit> castPointer(const math::Ray3D& ray, bool pressing, const RaycastOptions& options);

    // Hands a pointer that a device of the person casts into the world, such as the mouse through a camera or the aim of a controller, to the part whose instance its ray meets first, as `castPointer` finds it, such as a GUI on a panel, and returns whether the part took it. A part that took a press holds every later event of that pointer until it is released, wherever its ray goes, and a part that a hovering pointer leaves hears it leave. An event of the kind `Enter` is a move, and one of the kind `Leave` tells that the device went away. The options are those of `raycast`, whose layers are those of the camera.
    bool point(const ui::PointerEvent& event, const math::Ray3D& ray, const RaycastOptions& options);

    // Whether the part that holds the press of the pointer or that it hovers over keeps it to itself, as `Part::isUsingPointer` answers, and false for a pointer that no part took.
    [[nodiscard]] bool isUsingPointer(const ui::PointerEvent& event) const override;

    // Whether a part of the world holds the press of a pointer or hovers under one, so a caller that hands out pointers casts no ray for the others.
    [[nodiscard]] bool hasPointers() const noexcept override {
        return !pointers.empty();
    }

    // Ends what a pointer does in the world, by an event of the kind `Leave` or `Cancel`, wherever its ray went.
    void dropPointer(const ui::PointerEvent& event) override;

    // Adds a light as `lighting3d::Light3D::check` keeps it, with its direction, the normal of its shadow plane and its width axis at a length of 1. Throws `std::invalid_argument` for a light that the check refuses and for a profile past the `kMaxLightProfiles` different profiles that the lights of the world shine by.
    LightInstance3D addLight(const lighting3d::Light3D& options);

    // Removes a light, and does nothing for a handle that names none.
    void removeLight(LightInstance3D light);
    [[nodiscard]] bool containsLight(LightInstance3D light) const noexcept;
    [[nodiscard]] std::size_t getLightCount() const noexcept {
        return lights.size();
    }

    // Changes a light, checked as `addLight` checks it, and keeps the version of the lights for the options that the light already holds, so a view where the app sets a light in every frame, as a lamp that follows a still object, holds still. Throws `std::invalid_argument` for a handle that names no light.
    void setLight(LightInstance3D light, const lighting3d::Light3D& value);
    [[nodiscard]] const lighting3d::Light3D& getLight(LightInstance3D light) const;

    // The lights of the world, which the renderer reads. A removal moves the last light into the place it leaves.
    [[nodiscard]] std::span<const lighting3d::Light3D> getLights() const noexcept {
        return lights;
    }

    // The handle of the light at a place of `getLights`, which must be below its size.
    [[nodiscard]] LightInstance3D getLightAt(std::size_t place) const noexcept {
        const std::uint32_t slot = lightSlots.slotOfPlace[place];
        return {.slot = slot, .generation = lightSlots.generationOfSlot[slot]};
    }

    // The different profiles that the lights of the world shine by, in the order of their first light, and the place of a profile among them, or none for a profile that no light shines by.
    [[nodiscard]] std::span<const lighting3d::LightProfile3D> getLightProfiles() const noexcept {
        return lightProfiles;
    }

    [[nodiscard]] std::optional<std::size_t> findLightProfile(const lighting3d::LightProfile3D& profile) const noexcept;

    // Grows with every light that the world adds, removes or changes to other options.
    [[nodiscard]] std::uint64_t getLightsVersion() const noexcept {
        return lightsVersion;
    }

    // Adds a decal, whose rotation the world keeps at a length of 1. Throws `std::invalid_argument` for a position, a color, a normal scale or an emissive strength that is not finite, a color or an emissive strength below 0, an alpha above 1, a rotation of length 0, a size that is not finite and above 0 along each axis, a metallic share or a roughness outside 0 to 1, a region that is not finite or without a width and a height above 0, a largest angle that is not above 0 or above pi radians, a fade outside 0 to that angle, a largest distance that is not above 0, a fade of the distance that is not a finite number of 0 or more, and a texture that is not flat.
    DecalInstance3D addDecal(const DecalOptions& options);

    // Removes a decal, and does nothing for a handle that names none.
    void removeDecal(DecalInstance3D decal);
    [[nodiscard]] bool containsDecal(DecalInstance3D decal) const noexcept;
    [[nodiscard]] std::size_t getDecalCount() const noexcept {
        return decals.size();
    }

    // Changes a decal, checked as `addDecal` checks it, which keeps its turn. Throws `std::invalid_argument` for a handle that names no decal.
    void setDecal(DecalInstance3D decal, const DecalOptions& value);
    [[nodiscard]] const DecalOptions& getDecal(DecalInstance3D decal) const;

    // The options of a decal as `addDecal` keeps them, with the errors of `addDecal`, for a part that checks a decal before it joins a world.
    [[nodiscard]] static DecalOptions checkDecal(const DecalOptions& value);

    // The decals of the world, which the renderer reads. A removal moves the last decal into the place it leaves.
    [[nodiscard]] std::span<const Decal> getDecals() const noexcept {
        return decals;
    }

    // Adds a reflection probe, whose rotation the world keeps at a length of 1, with the errors of `lighting3d::ReflectionProbe3D::check`. The renderer captures it once a view sees its box, and until its first capture shows, the surfaces inside the box mirror the environment.
    ReflectionProbeInstance3D addReflectionProbe(const lighting3d::ReflectionProbe3D& probe);

    // Removes a reflection probe, and does nothing for a handle that names none.
    void removeReflectionProbe(ReflectionProbeInstance3D probe);
    [[nodiscard]] bool containsReflectionProbe(ReflectionProbeInstance3D probe) const noexcept;
    [[nodiscard]] std::size_t getReflectionProbeCount() const noexcept {
        return reflectionProbes.size();
    }

    // Changes a reflection probe, checked as `addReflectionProbe` checks it, which keeps its light until its next capture shows. Throws `std::invalid_argument` for a handle that names no probe.
    void setReflectionProbe(ReflectionProbeInstance3D probe, const lighting3d::ReflectionProbe3D& value);
    [[nodiscard]] const lighting3d::ReflectionProbe3D& getReflectionProbe(ReflectionProbeInstance3D probe) const;

    // Captures the world again for a reflection probe, such as after a door opened or the light of a room changed, whatever its update mode is. Throws `std::invalid_argument` for a handle that names no probe.
    void refreshReflectionProbe(ReflectionProbeInstance3D probe);

    // The reflection probes of the world, which the renderer reads. A removal moves the last probe into the place it leaves.
    [[nodiscard]] std::span<const ReflectionProbe> getReflectionProbes() const noexcept {
        return reflectionProbes;
    }

    // Adds a grid of light probes, whose rotation the world keeps at a length of 1, with the errors of `lighting3d::LightProbeGrid3D::check`. The renderer captures its probes once a view sees its box, unless it holds baked ones, and until its first light shows, the surfaces inside the box take the ambient light of the world.
    LightProbeGridInstance3D addLightProbeGrid(const lighting3d::LightProbeGrid3D& grid);

    // Removes a grid of light probes, and does nothing for a handle that names none.
    void removeLightProbeGrid(LightProbeGridInstance3D grid);
    [[nodiscard]] bool containsLightProbeGrid(LightProbeGridInstance3D grid) const noexcept;
    [[nodiscard]] std::size_t getLightProbeGridCount() const noexcept {
        return lightProbeGrids.size();
    }

    // Changes a grid of light probes, checked as `addLightProbeGrid` checks it, which keeps its light until its next capture shows. Throws `std::invalid_argument` for a handle that names no grid.
    void setLightProbeGrid(LightProbeGridInstance3D grid, const lighting3d::LightProbeGrid3D& value);
    [[nodiscard]] const lighting3d::LightProbeGrid3D& getLightProbeGrid(LightProbeGridInstance3D grid) const;

    // Captures the world again for a grid of light probes, such as after a wall fell or the sun moved on, whatever its update mode is. Throws `std::invalid_argument` for a handle that names no grid.
    void refreshLightProbeGrid(LightProbeGridInstance3D grid);

    // The light that the grids of light probes give a point, along the axes of the world: the light of the baked ones, each times its share of what those before it left, and the sum of those shares, which leaves the rest to the other light around the point. A grid that the renderer captures or whose rays gather its light holds that light on the GPU, so it takes its share without its light and leaves `complete` false.
    struct LightProbeSample {
        lighting3d::LightHarmonics3D light{};
        float share = 0.0F;
        bool complete = true;
    };

    // Reads the grids at a point as a surface with the layers reads them, by their priority and among equals the smaller box first. Throws `std::invalid_argument` for a point that is not finite.
    [[nodiscard]] LightProbeSample sampleLightProbes(math::Vec3 point, std::uint32_t readerLayers = 0xFFFFFFFFU) const;

    // The grids of light probes of the world, which the renderer reads. A removal moves the last grid into the place it leaves.
    [[nodiscard]] std::span<const LightProbeGrid> getLightProbeGrids() const noexcept {
        return lightProbeGrids;
    }

    // Adds a volume of fog, whose rotation the world keeps at a length of 1, with the errors of `lighting3d::FogVolume3D::check`. The views of the world show it with or without a `Fog3D` of their own.
    FogVolumeInstance3D addFogVolume(const lighting3d::FogVolume3D& volume);

    // Removes a volume of fog, and does nothing for a handle that names none.
    void removeFogVolume(FogVolumeInstance3D volume);
    [[nodiscard]] bool containsFogVolume(FogVolumeInstance3D volume) const noexcept;
    [[nodiscard]] std::size_t getFogVolumeCount() const noexcept {
        return fogVolumes.size();
    }

    // Changes a volume of fog, checked as `addFogVolume` checks it. Throws `std::invalid_argument` for a handle that names no volume.
    void setFogVolume(FogVolumeInstance3D volume, const lighting3d::FogVolume3D& value);
    [[nodiscard]] const lighting3d::FogVolume3D& getFogVolume(FogVolumeInstance3D volume) const;

    // The volumes of fog of the world, which the renderer reads. A removal moves the last volume into the place it leaves.
    [[nodiscard]] std::span<const FogVolume> getFogVolumes() const noexcept {
        return fogVolumes;
    }

    // Grows with every volume of fog that the world adds, removes or changes to other options.
    [[nodiscard]] std::uint64_t getFogVolumesVersion() const noexcept {
        return fogVolumesVersion;
    }

    // Adds an occluder. Throws `std::invalid_argument` for a transform that is not finite or a size whose sides are not finite numbers above 0.
    OccluderInstance3D addOccluder(const OccluderOptions& options);

    // Removes an occluder, and does nothing for a handle that names none.
    void removeOccluder(OccluderInstance3D occluder);
    [[nodiscard]] bool containsOccluder(OccluderInstance3D occluder) const noexcept;
    [[nodiscard]] std::size_t getOccluderCount() const noexcept {
        return occluders.size();
    }

    // Changes an occluder, checked as `addOccluder` checks it. Throws `std::invalid_argument` for a handle that names no occluder.
    void setOccluder(OccluderInstance3D occluder, const OccluderOptions& value);
    [[nodiscard]] const OccluderOptions& getOccluder(OccluderInstance3D occluder) const;

    // The occluders of the world where they lie in it, which the renderer reads. A removal moves the last occluder into the place it leaves.
    [[nodiscard]] std::span<const Occluder> getOccluders() const noexcept {
        return placedOccluders;
    }

    // Adds a group of levels of detail, which shows the instances and the groups of one of its levels at a time, as `LodGroups3D` describes. Throws `std::invalid_argument` for options that `LodGroups3D::add` refuses.
    LodGroup3D addLodGroup(const LodGroups3D::Options& options);

    // Removes a group and keeps its members, which then show as if they had none, and does nothing for a handle that names none.
    void removeLodGroup(LodGroup3D group);
    [[nodiscard]] bool containsLodGroup(LodGroup3D group) const noexcept;
    [[nodiscard]] std::size_t getLodGroupCount() const noexcept {
        return lodGroups.size();
    }

    // Changes a group, checked as `addLodGroup` checks it. Throws `std::invalid_argument` for a handle that names no group, for screen sizes that leave out a level with members and for a group inside itself.
    void setLodGroup(LodGroup3D group, const LodGroups3D::Options& value);
    [[nodiscard]] const LodGroups3D::Options& getLodGroup(LodGroup3D group) const;

    // The sphere whose share of the view picks the level of a group, and the level that the views drew it at last.
    [[nodiscard]] math::Sphere3D getLodGroupBounds(LodGroup3D group);
    [[nodiscard]] std::uint32_t getLodGroupLevel(LodGroup3D group) const;

    // Makes an instance a member of a group at one of its levels, or of none with a handle that is not valid. A ray meets the members of the finest level that the group may show alone, whatever level it shows, as it meets the first level of a mesh.
    void joinLodGroup(MeshInstance3D instance, const LodGroups3D::Membership& value);
    [[nodiscard]] LodGroups3D::Membership getMembership(MeshInstance3D instance) const;

    // The groups of the world, which the renderer reads once `updateLodGroups` brought them up to date with their members, and the level that a view drew a group at, by its slot, which its members cast their shadows at.
    [[nodiscard]] const LodGroups3D& getLodGroups() const noexcept {
        return lodGroups;
    }
    void updateLodGroups();
    void keepLodGroupLevel(std::uint32_t group, std::uint32_t level) {
        lodGroups.keepLevel(group, level);
    }

    // Adds a clip group, whose planes cut the instances that join it, as `ClipGroups3D` describes. Throws `std::invalid_argument` for options that `ClipGroups3D::add` refuses.
    ClipGroup3D addClipGroup(const ClipGroups3D::Options& options);

    // Removes a clip group and keeps its instances, which then show as if they had none, and does nothing for a handle that names none.
    void removeClipGroup(ClipGroup3D group);
    [[nodiscard]] bool containsClipGroup(ClipGroup3D group) const noexcept;
    [[nodiscard]] std::size_t getClipGroupCount() const noexcept {
        return clips.size();
    }

    // Changes a clip group, such as to move its planes, checked as `addClipGroup` checks it. Throws `std::invalid_argument` for a handle that names no group and for a group inside itself.
    void setClipGroup(ClipGroup3D group, const ClipGroups3D::Options& value);
    [[nodiscard]] const ClipGroups3D::Options& getClipGroup(ClipGroup3D group) const;

    // Cuts an instance by the planes of a group, or of none with a handle that is not valid. The instances of a part take the group of the part instead. Throws `std::invalid_argument` for a group that the world does not hold.
    void joinClipGroup(MeshInstance3D instance, ClipGroup3D group);
    [[nodiscard]] ClipGroup3D getJoinedClipGroup(MeshInstance3D instance) const;

    // The planes that cut an instance where one of its submeshes draws: those of its clip groups, of the material of the submesh and of the camera that the person looks through, or null. A ray passes what they cut away, so a part leaves out the places that they do not keep. Throws `std::invalid_argument` for a handle that names no instance and for more planes than `ClipPlanes3D::kMaxPlanes`.
    [[nodiscard]] ClipPlanes3D getClipPlanes(MeshInstance3D instance, std::uint32_t submesh, const Camera3D* camera) const;

    // The places of the instances whose transform, tint or count changed since the renderer last took them, each once, which the renderer sends to the GPU and then clears.
    [[nodiscard]] std::span<const std::uint32_t> getChanged() const noexcept {
        return changed.list;
    }

    // The places of the instances whose mesh, materials, layers, shadows, visibility, distances or group of levels changed in that time, each once, which changes what shows of them and no record of the GPU.
    [[nodiscard]] std::span<const std::uint32_t> getReshown() const noexcept {
        return reshown.list;
    }
    void clearChanged() noexcept;

    // The places of the visible instances that joined the world, or that became visible, since the renderer last cleared them, each once.
    [[nodiscard]] std::span<const std::uint32_t> getJoined() const noexcept {
        return joined.list;
    }
    void clearJoined() noexcept;

    // Whether a view on the screen shows the world. An instance that shows there goes on with its mesh and its materials while the pipelines of those that take their place compile, and every other one changes at once. Only the renderer sets it.
    void setShown(bool value);
    [[nodiscard]] bool isShown() const noexcept {
        return shown;
    }

    // The instances that show and took another mesh or other materials since the renderer last cleared them, each once, which draw as before until the renderer lets them change.
    [[nodiscard]] std::span<const MeshInstance3D> getRedressed() const noexcept {
        return redressed;
    }
    void clearRedressed() noexcept;

    // Whether an instance of the world draws with another mesh or other materials than those that the app gave it, and whether any does.
    [[nodiscard]] bool isRedressing(MeshInstance3D instance) const noexcept {
        return keptDresses.contains(instance.slot);
    }
    [[nodiscard]] bool hasRedressing() const noexcept {
        return !keptDresses.empty();
    }

    // Goes on with a material whose change picks other pipelines: the instances that show draw with a copy of the material as it was.
    void keepMaterial(const Material3D& material, const Material3D& before);

    // Lets the instances change at once whose mesh of before took other contents, since it no longer shows what it did.
    void releaseRefilled();

    // Gives the arrays of the instances what the instances go on with while the renderer draws them, and back what the app gave them, which everything else reads.
    void showKept(bool value);

    // Whether an instance waits for its pipelines while a view on the screen shows the rest of the world. One that joined stays out of every pass and every shadow, and one that took another mesh or other materials goes on with those that it showed. Only the renderer sets it. The visibility, the mesh, the materials and the bounds of the instance and the rays that the app casts into the world keep to what the app asked for, while a pick through the GPU finds what the view shows.
    void setAwaitsPipelines(MeshInstance3D instance, bool value);
    [[nodiscard]] bool isAwaitingPipelines(MeshInstance3D instance) const;
    [[nodiscard]] bool hasChanged() const noexcept {
        return !changed.list.empty() || !reshown.list.empty() || hasChangedClips();
    }
    [[nodiscard]] bool hasChangedClips() const noexcept {
        return clips.getVersion() != clearedClips;
    }

    // The light that water bends into a net of bright lines on what lies under it, which every directional light without a cookie of its own shines through below the start: a square picture that repeats over the area in meters and holds the share of the light divided by the scale, the height of the still water, whose plane the rays of the light cross at their place in the picture, how far the world lies inside a square along both axes, as a share of it, and the depth in meters under the start where the lines are sharpest.
    struct Caustics {
        graphics::Texture picture{};
        float scale = 1.0F;
        float area = 1.0F;
        math::Vec2 offset{};
        float level = 0.0F;
        float start = 0.0F;
        float focus = 1.0F;

        friend bool operator==(const Caustics&, const Caustics&) = default;
    };

    // Sets the caustics of a part of the world, or takes them away with nothing, and returns whether the world shows them, which holds those of one part at a time.
    bool setCaustics(const Part& part, std::optional<Caustics> value);
    [[nodiscard]] const std::optional<Caustics>& getCaustics() const noexcept {
        return caustics;
    }

    // The time of the world in seconds, which surface shaders read to move their surfaces, such as grass in the wind or waves, and the scale it moves by with the time of each frame that draws the world: 0 holds it still, as a paused game or a capture of many frames does, and 1 follows the real time. Throws `std::invalid_argument` for a time or a scale that is not finite, or a scale below 0.
    void setTime(double value);
    [[nodiscard]] double getTime() const noexcept {
        return time;
    }
    void setTimeScale(float value);
    [[nodiscard]] float getTimeScale() const noexcept {
        return timeScale;
    }

    // The environment of the world, whose sky lights and reflects in its lit surfaces and shows behind the views whose cameras clear to the environment, unless a camera names an environment of its own. A world without one takes the light of its ambient and hemisphere lights alone.
    void setEnvironment(std::optional<lighting3d::Environment3D> value) {
        checkThread();
        environment = std::move(value);
    }
    [[nodiscard]] const std::optional<lighting3d::Environment3D>& getEnvironment() const noexcept {
        return environment;
    }

    // A rotation that turns the environment of the world after its own rotation, such as the rotation of the node of an `environment3d` component, which sets it, so a world turns the sky that it shares with other worlds without a bake. Throws `std::invalid_argument` for a rotation that is no quaternion of length one.
    void setEnvironmentRotation(const math::Quat& value);
    [[nodiscard]] const math::Quat& getEnvironmentRotation() const noexcept {
        return environmentRotation;
    }

    // The fog of the world, which lies between the eye and the surfaces and the background of every view of it, unless a camera names a fog of its own. A world without one is clear.
    void setFog(std::optional<lighting3d::Fog3D> value) {
        checkThread();
        fog = std::move(value);
    }
    [[nodiscard]] const std::optional<lighting3d::Fog3D>& getFog() const noexcept {
        return fog;
    }

    // Moves the time of the world by the seconds times its time scale, which the renderer does once for each frame that draws the world.
    void advanceTime(double seconds) noexcept;

    // The places of the instances whose meshes have a skin or morph targets or keep the motion of their vertices, each once, which the renderer deforms.
    [[nodiscard]] std::span<const std::uint32_t> getDeformed() const noexcept {
        return deformed.list;
    }

    // The places of the instances that hold attributes or a place in a light map besides the whole map, or whose batch does, each once, and the version of those attributes, which grows with every change of one and with every place that moves.
    [[nodiscard]] std::span<const std::uint32_t> getAttributed() const noexcept {
        return attributed.list;
    }
    [[nodiscard]] std::uint64_t getAttributesVersion() const noexcept {
        return attributesVersion;
    }

  private:
    // The seven floats and the scale of the options of the last `writeTransforms` that placed an instance, so a later call that hands the same values over, such as for a body at rest, skips the instance without composing its matrix. A factor of 0 marks an instance that a matrix placed since.
    struct Placement {
        std::array<float, kTransformFloats> values{};
        float factor = 0.0F;
    };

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

    // What an instance on the screen goes on with while the pipelines of its next mesh and materials compile: the materials, and for another mesh the mesh with the version of its contents, its pose and its bounds. It shares the pose of the next mesh once the app posed that one and both take as many joints and morph targets.
    struct KeptDress {
        std::vector<Material3D> materials{};
        Mesh3D mesh{};
        std::uint32_t meshVersion = 0;
        std::vector<float> palette{};
        std::vector<float> morphWeights{};
        std::uint32_t deformVersion = 0;
        std::uint32_t resetVersion = 0;
        bool sharesPose = false;
        math::Sphere3D bounds{};
        math::Sphere3D batchBounds{};
        std::uint32_t batchRevision = 0;
        bool fresh = false;
    };

    // A list of places that holds each place once, with the entry of each place in the list, or `kAbsent`, so a place leaves it at once.
    struct Places {
        static constexpr std::uint32_t kAbsent = 0xFFFFFFFFU;

        void add(std::uint32_t place);
        void remove(std::uint32_t place) noexcept;
        [[nodiscard]] bool contains(std::uint32_t place) const noexcept {
            return entryOfPlace[place] != kAbsent;
        }

        std::vector<std::uint32_t> list;
        std::vector<std::uint32_t> entryOfPlace;
    };

    // A pointer that a part of the world holds, whose press the part took or that hovers over it, with the button of the press, which ends it as it goes up.
    struct PointerRecord {
        ui::PointerEvent::Device device{};
        std::uint64_t id = 0;
        std::weak_ptr<Part> part;
        bool pressed = false;
        input::MouseButton button = input::MouseButton::Left;
    };

    [[nodiscard]] std::shared_ptr<Part> findPointed(const Hit& hit) const;
    [[nodiscard]] Part::Cover getCover(MeshInstance3D instance, bool pressing) const;

    // The share of the product of the lengths of two axes of a matrix that their dot product may reach while they still meet at a right angle.
    static constexpr float kShearTolerance = 1e-4F;

    [[nodiscard]] std::uint32_t placeOf(MeshInstance3D instance) const;
    [[nodiscard]] std::uint32_t placeOf(LightInstance3D light) const;
    [[nodiscard]] std::uint32_t placeOf(DecalInstance3D decal) const;
    [[nodiscard]] std::uint32_t placeOf(ReflectionProbeInstance3D probe) const;
    [[nodiscard]] std::uint32_t placeOf(LightProbeGridInstance3D grid) const;
    [[nodiscard]] std::uint32_t placeOf(FogVolumeInstance3D volume) const;
    [[nodiscard]] std::uint32_t placeOf(OccluderInstance3D occluder) const;

    // A light that comes to shine by a profile takes it into the profiles of the world, past the profiles that it holds already, and a light that leaves one gives it back, so a profile that no light shines by leaves the list.
    void takeProfile(const std::optional<lighting3d::LightProfile3D>& profile);
    void leaveProfile(const std::optional<lighting3d::LightProfile3D>& profile) noexcept;
    [[nodiscard]] static Occluder placeOccluder(const OccluderOptions& value);
    void placeTransform(std::uint32_t place, const math::Mat4& value);
    void holdScale(std::uint32_t place, const math::Mat4& value) noexcept;
    [[nodiscard]] static bool isSquare(math::Vec3 first, math::Vec3 second, float lengths) noexcept;
    void moveInstance(std::uint32_t from, std::uint32_t to) noexcept;
    [[nodiscard]] bool isShown(std::uint32_t place) const noexcept;

    // Whether rays and frustums with the options reach the instance at a place.
    [[nodiscard]] bool isReached(std::uint32_t place, const RaycastOptions& options) const noexcept;

    // The order of the hits of a ray, from its start, where hits at one distance come by the slot of their instance and by their copy.
    [[nodiscard]] static std::tuple<float, std::uint32_t, std::uint32_t> getOrder(const Hit& hit) noexcept;

    // Hands the nearest hit of every instance and copy that the options reach to `visit`, which returns how far the rest of the cast reaches.
    void visitHits(const math::Ray3D& ray, const RaycastOptions& options, core::FunctionRef<float(const Hit&)> visit) const;
    [[nodiscard]] static bool missesSphere(const math::Ray3D& ray, const math::Sphere3D& sphere, float reach) noexcept;

    // Whether a ray can enter the space of a mesh under the transform, which it cannot where the transform squashes the mesh flat.
    [[nodiscard]] static bool isRayReachable(const math::Mat4& transform) noexcept;
    [[nodiscard]] std::optional<Hit> hitMesh(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray, float reach, const Camera3D* camera) const;
    [[nodiscard]] std::optional<Hit> hitTriangles(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray, float reach, const Camera3D* camera) const;

    // The nearest cap of the instance that the ray meets from the cut side of its plane, and whether the ray starts inside the body, which the faces before it tell as the stencil of a view does.
    [[nodiscard]] std::optional<Hit> hitCap(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray, float reach, const Camera3D* camera) const;
    [[nodiscard]] std::optional<std::uint32_t> findCapped(std::uint32_t place, const Camera3D* camera) const;
    [[nodiscard]] bool startsInside(std::uint32_t place, const math::Mat4& transform, const math::Ray3D& ray) const;
    [[nodiscard]] Mesh3D::Pose getPose(std::uint32_t place) const noexcept;

    // The material of a submesh of the instance at a place, what cuts that submesh, the clip planes of all of it, and whether planes cut everything in a sphere around it away for every one of its materials.
    [[nodiscard]] const Material3D& getSurface(std::uint32_t place, std::uint32_t submesh) const noexcept;

    [[nodiscard]] bool isDrawn(std::uint32_t place) const noexcept;

    // Whether an instance shows something that it can go on with, keeps what it shows, and lets it change.
    [[nodiscard]] bool goesOn(std::uint32_t place) const noexcept;
    KeptDress& keepDress(std::uint32_t place);
    void keepMesh(std::uint32_t place);
    void releaseDress(std::uint32_t place);

    // Lets an instance change that took back what it draws with.
    void settleDress(std::uint32_t place);
    void swapDress(std::uint32_t place, KeptDress& dress, bool shows);
    void swapMesh(std::uint32_t place, KeptDress& dress, bool shows);
    void placeMesh(std::uint32_t place, const Mesh3D& value);
    void measureBatch(std::uint32_t place) noexcept;
    [[nodiscard]] ClipOwners3D getClipOwners(std::uint32_t place, std::uint32_t submesh, const Camera3D* camera) const;
    [[nodiscard]] ClipPlanes3D gatherClip(std::uint32_t place, std::uint32_t submesh, const Camera3D* camera) const;
    [[nodiscard]] bool isCutAway(std::uint32_t place, const math::Sphere3D& sphere, const Camera3D* camera) const;
    [[nodiscard]] math::Sphere3D getLocalBounds(std::uint32_t place) const noexcept;
    void placeInstance(std::uint32_t place) noexcept;

    // Sets the value of a place in a list of what an instance shows, and notes the place once the value is another one.
    template <typename T> void show(std::vector<T>& values, std::uint32_t place, T value);

    // Notes every instance of a group of levels, since a group that leaves or moves among the others changes which instances rays meet.
    void noteLodGroups();
    void placeBatch(std::uint32_t place);
    void followBounds();

    // Gives the instances of a part the clip group of the part.
    void spreadClipGroup(Part& part);
    void noteBounds(std::uint32_t place);
    [[nodiscard]] bool holdsAttributes(std::uint32_t place) const noexcept;
    void placeAttributes(std::uint32_t place);
    [[nodiscard]] static math::Sphere3D carrySphere(std::span<const float> rows, const Mesh3D::JointBounds& joint, float reach) noexcept;
    [[nodiscard]] static bool isDeformed(const Mesh3D& mesh) noexcept;
    void resetDeformation(std::uint32_t place);
    [[nodiscard]] std::uint32_t placeSkinned(MeshInstance3D instance, std::size_t joints) const;
    void takePalette(std::uint32_t place, std::span<const float> rows);
    void placeDeformation(std::uint32_t place);
    static void checkThread() {
        core::FrameThread::check("The render world of a scene changes");
    }

    static void checkCustomData(math::Vec4 value);
    [[nodiscard]] static bool isFinite(const math::Mat4& value) noexcept;

    // Throws `std::invalid_argument` for a joint whose matrix scales an axis to zero in a palette of an instance that bends by dual quaternions, which holds no rotation for it.
    static void checkAxes(math::Vec3 x, math::Vec3 y, math::Vec3 z);
    static void checkMatrices(std::span<const math::Mat4> matrices);
    static void checkRows(std::span<const float> rows);
    static void checkDrawDistance(float minDistance, float maxDistance);
    static void checkSortPoint(const std::optional<math::Vec3>& value);
    void checkBatchable(std::uint32_t place) const;
    static void checkWrittenPlace(math::Vec4 value);
    static void checkMaterials(const std::vector<Material3D>& value);
    [[nodiscard]] static ContourReach measureContours(std::span<const Material3D> value) noexcept;

    std::vector<Mesh3D> meshes;
    std::vector<std::vector<Material3D>> materials;
    std::uint64_t materialsVersion = 0;
    std::vector<math::Mat4> transforms;
    std::vector<math::Vec3> scales;
    std::vector<std::uint8_t> sheared;
    std::vector<Placement> placements;
    std::vector<math::Sphere3D> bounds;
    std::vector<ContourReach> contours;
    std::uint32_t contourChanges = 0;
    std::uint32_t jointBoundsChanges = 0;
    std::uint64_t boundsChanges = 0;
    std::uint64_t placedBoundsChanges = 0;
    std::vector<math::Color> tints;
    std::vector<math::Vec4> customData;
    std::vector<std::vector<math::Vec4>> attributes;
    std::vector<math::Vec4> lightMapPlaces;
    Places attributed;
    Places blocked;
    std::uint64_t attributesVersion = 0;
    std::vector<std::uint32_t> layers;
    std::vector<std::uint8_t> stencils;
    std::vector<std::uint8_t> castsShadows;
    std::vector<std::uint8_t> receivesShadows;
    std::vector<std::uint8_t> shadowOnly;
    std::vector<std::uint8_t> culled;
    std::vector<std::uint8_t> visible;

    // The instances that wait for their pipelines, and those that the renderer draws, the visible ones that wait for none.
    std::vector<std::uint8_t> awaitsPipelines;
    std::vector<std::uint8_t> drawn;

    bool shown = false;

    // What the instances go on with, by their slots, whether their arrays hold it now, and the instances that the renderer has to look at.
    std::unordered_map<std::uint32_t, KeptDress> keptDresses;
    bool showsKept = false;
    std::vector<MeshInstance3D> redressed;
    std::vector<std::uint8_t> teleported;
    std::vector<math::Vec2> drawDistances;
    std::vector<std::uint64_t> arrivals;
    std::uint64_t nextArrival = 0;
    std::vector<float> lodBiases;
    std::vector<std::optional<math::Vec3>> sortPoints;
    std::vector<std::uint8_t> lodLevels;
    std::vector<Batch> batches;
    std::vector<std::vector<float>> palettes;
    std::vector<std::vector<float>> morphWeights;
    std::vector<std::uint32_t> deformVersions;
    std::vector<std::uint8_t> dualQuaternions;
    std::uint32_t lastDeformVersion = 0;
    Places deformed;

    // The instances whose mesh took other bounds than those it was made with.
    Places rebounded;
    std::vector<std::optional<Outline>> outlines;
    std::size_t outlinedCount = 0;
    std::vector<std::optional<Splats3D>> splats;
    std::size_t splatsCount = 0;

    // The matrices of the last pose that `setPose` took, which the next pose of a skin of as many joints reuses.
    std::vector<math::Mat4> poseMatrices;
    std::vector<float> poseRows;

    Slots instanceSlots;
    std::vector<lighting3d::Light3D> lights;
    Slots lightSlots;

    // The profiles of the lights and how many lights shine by each one.
    std::vector<lighting3d::LightProfile3D> lightProfiles;
    std::vector<std::size_t> lightProfileUses;
    std::uint64_t lightsVersion = 0;

    // The caustics of the world and the part that gave them.
    std::optional<Caustics> caustics{};
    const Part* causticsHolder = nullptr;
    std::vector<Decal> decals;
    Slots decalSlots;
    std::uint64_t lastDecalTurn = 0;
    std::vector<ReflectionProbe> reflectionProbes;
    Slots reflectionProbeSlots;
    std::uint64_t lastReflectionProbeTurn = 0;
    std::vector<LightProbeGrid> lightProbeGrids;
    Slots lightProbeGridSlots;
    std::uint64_t lastLightProbeGridTurn = 0;
    std::vector<FogVolume> fogVolumes;
    Slots fogVolumeSlots;
    std::uint64_t lastFogVolumeTurn = 0;
    std::uint64_t fogVolumesVersion = 0;
    std::vector<OccluderOptions> occluders;
    std::vector<Occluder> placedOccluders;
    Slots occluderSlots;
    LodGroups3D lodGroups;
    std::vector<ClipGroup3D> clipGroups;
    ClipGroups3D clips;

    // The version of the clip groups at the last clearing of the changes.
    std::uint64_t clearedClips = 0;

    // The places that changed, those that only show otherwise and those that joined or became visible.
    Places changed;
    Places reshown;
    Places joined;

    std::vector<std::shared_ptr<Part>> parts;
    std::vector<PointerRecord> pointers;

    // The hits of the last pointer, whose storage the next one reuses.
    std::vector<Hit> pointed;

    std::shared_ptr<SceneDepth3D> sceneDepth;
    bool sceneDepthAsked = false;

    math::DVec3 origin{};
    double time = 0.0;
    float timeScale = 1.0F;
    std::optional<lighting3d::Environment3D> environment{};
    math::Quat environmentRotation = math::Quat::identity();
    std::optional<lighting3d::Fog3D> fog{};
};

} // namespace haylen::graphics3d
