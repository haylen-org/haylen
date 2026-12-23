#pragma once

#include <array>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/Fur3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Wind3D.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Reference.hpp"

struct lua_State;

namespace haylen::lua::graphics3d {

// Installs `haylen.graphics3d` with its cameras, meshes, materials, render worlds, the effects of the screen, ambient occlusions, contact shadows, reflections and global illumination of the screen, the methods of antialiasing, temporal and fast approximate, and the effects of the lens, such as bloom, tells the tier of the renderer with `tier`, gives the surface shaders of the engine with `surfaceShader`, their waves of water with `setWaves` and the boxes that keep their water out with `setWaterExclusions`, their wind with `setWind` and the quad of impostors with `newImpostorMesh`, draws worlds through cameras with `render` and through the subcameras of a group camera with `renderGroup`, compiles their pipelines ahead with `prepare`, captures them into images with `capture`, into panoramas with `capturePanorama` and into the skies of environments with `captureSky`, makes the cameras of mirrors, refractors and portals with `reflect`, `refract` and `throughPortal`, offers effects, methods of antialiasing, effects of the lens and tone mappings to the views of cameras with `addEffect`, `addAntialiasing`, `addPostEffect` and `addToneMapping`, and adds the passes that every view draws with `addPass`.
class Graphics3DBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 1> kViewFields{"order"};
    static constexpr std::array<std::string_view, 5> kSessionFields{"order", "mirror", "cameraImage", "lightEstimate", "depthOcclusion"};
    static constexpr std::array<std::string_view, 1> kConnectionFields{"owner"};
    static constexpr std::array<std::string_view, 3> kCaptureFields{"width", "height", "tileSize"};
    static constexpr std::array<std::string_view, 4> kPickFields{"destination", "layers", "minAlpha", "throughUi"};
    static constexpr std::array<std::string_view, 8> kWindFields{"direction", "strength", "frequency", "gustLength", "flutter", "bendHeight", "benders", "phase"};
    static constexpr std::array<std::string_view, 1> kWaveFields{"origin"};
    static constexpr std::array<std::string_view, 2> kBenderFields{"center", "radius"};
    static constexpr std::array<std::string_view, 3> kPusherFields{"center", "radius", "depth"};
    static constexpr std::array<std::string_view, 2> kPanoramaFields{"layout", "size"};
    static constexpr std::array<std::string_view, 1> kSkyFields{"resolution"};

    using Stats = haylen::graphics3d::Renderer3D::Stats;

    // The counters of `stats()` by the names of their fields.
    static constexpr auto kStatsFields = std::to_array<std::pair<const char*, std::size_t Stats::*>>({
        {"views", &Stats::views}, {"stillViews", &Stats::stillViews}, {"settledViews", &Stats::settledViews}, {"stereoViews", &Stats::stereoViews}, {"passes", &Stats::passes}, {"drawCalls", &Stats::drawCalls}, {"triangles", &Stats::triangles}, {"effects", &Stats::effects}, {"instances", &Stats::instances}, {"culled", &Stats::culled}, {"distanceCulled", &Stats::distanceCulled}, {"occlusionCulled", &Stats::occlusionCulled}, {"testedCopies", &Stats::testedCopies}, {"lodDraws", &Stats::lodDraws}, {"lights", &Stats::lights}, {"lightsCut", &Stats::lightsCut}, {"decals", &Stats::decals}, {"decalsCut", &Stats::decalsCut}, {"reflectionProbes", &Stats::reflectionProbes}, {"reflectionProbesCut", &Stats::reflectionProbesCut}, {"reflectionProbeFaces", &Stats::reflectionProbeFaces}, {"shadowCasters", &Stats::shadowCasters}, {"shadowTiles", &Stats::shadowTiles}, {"shadowTilesCached", &Stats::shadowTilesCached}, {"pipelineChanges", &Stats::pipelineChanges}, {"waitingDraws", &Stats::waitingDraws}, {"uploadedBytes", &Stats::uploadedBytes},
    });

    static int open(lua_State* L);

    // Draws a world through a camera into a view of the frame with `render(world, camera, {order})`.
    static int render(lua_State* L);

    // Pushes the thing that a pick of an instance of the world selects: the node of 3D whose mesh it shows, or the instance, or nil once it is gone.
    static int pickInstance(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::Renderer3D::ViewOptions readViewOptions(lua_State* L, int index);

    // Draws a world through each subcamera of a list into a view of the frame, with one preparation of the world through the group camera, with `renderGroup(world, camera, subcameras, {order})`.
    static int renderGroup(lua_State* L);

    // Draws a world through every view of the frame of an XR session into the images that the runtime shows, placed in the world by a camera, with `renderSession(world, session, camera, {order, mirror})`.
    static int renderSession(lua_State* L);

    // Draws a world through a camera into an image of its own over the next frames with `captureAsync(world, camera, {width, height, tileSize, owner, cancel})`, which returns a promise of a table with the `image`, the count of its `tiles` and the sentences of its `changes`. The owner and the cancellation stop the capture when they end first and reject the promise with the code `cancelled`, and without an owner it takes the default owner.
    static int capture(lua_State* L);
    // Draws the world in every direction around a camera into a panorama over the next frames with `capturePanoramaAsync(world, camera, {layout, size, owner, cancel})`, which returns a promise of a table with the `image`, the count of its `tiles` and the sentences of its `changes`. The owner and the cancellation stop it as they stop a capture.
    static int capturePanorama(lua_State* L);

    // Draws the world in the six directions of its axes around a camera into the faces of the sky of an environment in the next frame with `captureSkyAsync(world, camera, environment, {resolution, owner, cancel})`, which returns a promise of the environment once it holds them. The owner and the cancellation stop it as they stop a capture.
    static int captureSky(lua_State* L);

    // Finds the surface that a camera shows at a point of the screen through the GPU with `pickAsync(world, camera, x, y, {destination, layers, minAlpha, throughUi, owner, cancel})`, which returns a promise of the table `{instance, copy, submesh, point, distance, part}`, or of nil where no surface shows and where the interface covers the point, unless `throughUi` looks through it. The owner and the cancellation stop it as they stop a capture.
    static int pick(lua_State* L);

    // Compiles the pipelines that the views of the world through a camera with these settings need, such as behind a loading screen, with `prepareAsync(world, camera, {owner, cancel})`, which returns a promise that resolves once they are ready. The owner and the cancellation stop it as they stop a capture.
    static int prepare(lua_State* L);
    static void settleCapture(const lua::Promise& promise, std::optional<haylen::graphics3d::Renderer3D::Capture> drawn, const std::string& error);
    static void settlePick(const lua::Promise& promise, const std::shared_ptr<lua::Reference>& world, const std::optional<haylen::graphics3d::Renderer3D::Pick>& found, const std::string& error);
    static void pushCapture(lua_State* L, const std::shared_ptr<haylen::graphics3d::Renderer3D::Capture>& capture);

    // Offers an effect of the screen, of any of its classes, to the cameras of 3D views under a name with `addEffect(name, effect, {owner})`, which returns the connection that removes it. The effect ends with its owner, and without one it takes the default owner.
    static int addEffect(lua_State* L);

    // Offers a method of antialiasing, of any of its classes, to the cameras of 3D views under a name with `addAntialiasing(name, antialiasing, {owner})`, which returns the connection that removes it. The method ends with its owner, and without one it takes the default owner.
    static int addAntialiasing(lua_State* L);

    // Offers an effect of the lens, of any of its classes, to the cameras of 3D views under a name with `addPostEffect(name, effect, {owner})`, which returns the connection that removes it. The effect ends with its owner, and without one it takes the default owner.
    static int addPostEffect(lua_State* L);

    // Offers a tone mapping to the cameras of 3D views under a name with `addToneMapping(name, shader, {owner})`, which returns the connection that removes it. The tone mapping ends with its owner, and without one it takes the default owner.
    static int addToneMapping(lua_State* L);

    // Adds a pass that every 3D view draws under a name with `addPass(name, {material, point, layers}, {owner})`, which draws the mesh instances whose layers share a bit with `layers` once more with `material`, at the `point` `'surfaces'` or `'overlay'`, and returns the connection that removes it. The pass ends with its owner, and without one it takes the default owner.
    static int addPass(lua_State* L);
    static constexpr std::array<std::string_view, 2> kDynamicResolutionFields{"budget", "minimum"};
    static constexpr std::array<std::string_view, 4> kPassFields{"material", "point", "layers", "tags"};

    // Returns the box in the world of the meshes at a node and below it with `bounds(node)`, such as a model that a camera frames, or nil without one.
    static int bounds(lua_State* L);

    // Adds a drawer to the debug drawing of a name for every 3D view with `addDebugDrawer(name, function(draw) ... end, {owner})`, which calls the function with the `DebugDraw3D` of each view while the drawing is on and returns the connection that removes it. The drawer ends with its owner, and without one it takes the default owner.
    static int addDebugDrawer(lua_State* L);
    [[nodiscard]] static int pushOwner(lua_State* L, int index);
    [[nodiscard]] static haylen::core::Lifetime getLifetime(lua_State* L, int owner);
    static void pushConnection(lua_State* L, int owner, haylen::core::Connection connection);

    // Returns the surface shader of the engine of the name with `surfaceShader(name)`, `'bend'`, `'effects'`, `'energy'`, `'foliage'`, `'fur'`, `'impostor'`, `'particle'`, `'retro'`, `'terrain'`, `'trail'`, `'vertexAnimation'` or `'water'`, which a material takes as its `shader`.
    static int surfaceShader(lua_State* L);

    // Writes Gerstner waves into a material of the water surface shader with `setWaves(material, waves, time[, {origin}])`, the waves of `math.newGerstnerWaves3D` or a list of their tables, at the time in seconds of the waves of the physics.
    static int setWaves(lua_State* L);

    // Writes the boxes where a material of the water surface shader never shows its water with `setWaterExclusions(material, boxes)`, a list of up to 8 `Obb3D`, such as those of `field:exclusionBoxes()`.
    static int setWaterExclusions(lua_State* L);

    // Writes what pushes the water of a material of the water surface shader with `setWaterPushers(material, pushers)`, a list of up to 8 tables `{center, radius, depth}`.
    static int setWaterPushers(lua_State* L);

    // Adds a hit to a material of the energy surface shader, such as a shield, with `addShieldHit(material, point, time)`, whose point lies in the space of the mesh and whose time is the time of the world in seconds.
    static int addShieldHit(lua_State* L);

    // Writes a wind into a material of the foliage surface shader with `setWind(material, {direction, strength, frequency, gustLength, flutter, bendHeight, benders, phase})`, whose benders are up to 4 tables `{center, radius}`.
    static int setWind(lua_State* L);

    // Moves the benders and the phase of the table of a wind with `shiftWind(wind, offset)` as the origin of its world moves.
    static int shiftWind(lua_State* L);
    [[nodiscard]] static haylen::graphics3d::Wind3D readWind(lua_State* L, int index);

    // Writes the wind of the scene, which surfaces such as fur share, into the renderer with `setSceneWind(wind)`, a table as `setWind` takes it.
    static int setSceneWind(lua_State* L);
    static void readBenders(lua_State* L, haylen::graphics3d::Wind3D& wind);

    // Bends the meshes of a material of the bend surface shader along a curve with `setBend(material, box, curve, {offset, stretch})`, whose box is the box of the mesh, and returns the box around the bent mesh.
    static int setBend(lua_State* L);

    // Writes a coat into a material of the fur surface shader with `setFur(material, {length, lengthVariation, density, thickness, droop, windInfluence, color, texture, rootShade, roughness, shadeVariation})`.
    static int setFur(lua_State* L);
    static constexpr std::array<std::string_view, 11> kFurFields{"length", "lengthVariation", "density", "thickness", "droop", "windInfluence", "color", "texture", "rootShade", "roughness", "shadeVariation"};

    // Makes the quad of the impostor surface shader with `newImpostorMesh()`.
    static int newImpostorMesh(lua_State* L);

    // Picks what every view shows in place of the light of its surfaces with `setDebugView(name)`, one of the names of `DebugView3D`, and returns the name with `debugView()`.
    static int setDebugView(lua_State* L);
    static int debugView(lua_State* L);

    // Lets the time of the GPU pick how many pixels the views draw with `setDynamicResolution(options)`, or ends it with nil, and returns its options, its scale and whether the device measures that time with `dynamicResolution()`, or nil while it is off.
    static int setDynamicResolution(lua_State* L);
    static int dynamicResolution(lua_State* L);

    // Returns the tier of the 3D renderer on this device with `tier()`, `'modern'` or `'portable'`, and with `capabilities()` the tier with how each feature, effect and antialiasing runs on the device.
    static int features(lua_State* L);
    static int tier(lua_State* L);
    static int capabilities(lua_State* L);
    static void pushEntries(lua_State* L, std::span<const haylen::graphics3d::Capabilities3D::Entry> entries, const char* field);
    static int maxViewLights(lua_State* L);
    static int stats(lua_State* L);
    static void pushDegradations(lua_State* L, std::span<const haylen::graphics3d::Degradation3D> degradations);

    // Returns the format that the views of cameras without a color format draw their light into on this device with `colorFormat()`, `rgba16Float`, or `rgba8Srgb` where the device draws, blends or filters no half floats.
    static int colorFormat(lua_State* L);

    // Returns the format of the depth images of the views on this device with `depthFormat()`, and their range and direction of depth with `depthConvention()` as `{depthRange, reversed}`.
    static int depthFormat(lua_State* L);
    static int depthConvention(lua_State* L);

    // Returns the samples of each pixel of the views of cameras that name none with `defaultSamples()`.
    static int defaultSamples(lua_State* L);

    // Returns with `capturing()` whether a capture of 3D waits or runs, and with `settling()` whether a view of the last frame still adapts its exposure or runs an effect whose images change while it holds still.
    static int capturing(lua_State* L);
    static int settling(lua_State* L);
};

} // namespace haylen::lua::graphics3d
