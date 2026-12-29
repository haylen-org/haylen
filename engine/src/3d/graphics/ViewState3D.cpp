#include "3d/graphics/ViewState3D.hpp"

#include <algorithm>
#include <cmath>

#include "3d/graphics/SurfaceBits3D.hpp"
#include "haylen/3d/graphics/ImageLayout3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/math/ColorSpace.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The most pixels of the view that a meter of an instance covers, where its bounds come nearest to the camera.
float ViewState3D::getPixelsPerMeter(const ViewState3D& view, const math::Sphere3D& bounds) noexcept {
    const Camera3D& sight = getSightCamera(view);
    const float pixels = std::max(view.projection.get(0, 0) * static_cast<float>(view.width), view.projection.get(1, 1) * static_cast<float>(view.height)) * 0.5F;
    const bool perspective = view.projection.get(3, 3) == 0.0F;
    return perspective ? pixels / std::max(math::Vec3::distance(bounds.center, sight.position) - bounds.radius, sight.nearPlane) : pixels;
}

// The largest scale that an instance gives its mesh. The joints of a skin may scale it too, so a skinned instance measures its posed bounds.
float ViewState3D::getLargestScale(const RenderWorld3D::Instances& instances, std::uint32_t place) noexcept {
    const Mesh3D& mesh = instances.meshes[place];
    if (mesh.isSkinned() && mesh.getSphere().radius > 0.0F) {
        return instances.bounds[place].radius / mesh.getSphere().radius;
    }

    const math::Vec3& scale = instances.scales[place];
    const RenderWorld3D::Batch& batch = instances.batches[place];
    return std::max({std::abs(scale.x), std::abs(scale.y), std::abs(scale.z)}) * (batch.batched ? batch.scale : 1.0F);
}

// Mixes a value into a digest with the finalizer of SplitMix64, so a change of any value changes the digest but for odds of 1 in 2 to the 64.
std::uint64_t ViewState3D::fold(std::uint64_t digest, std::uint64_t value) noexcept {
    std::uint64_t mixed = digest + value + 0x9E3779B97F4A7C15ULL;
    mixed = (mixed ^ (mixed >> 30U)) * 0xBF58476D1CE4E5B9ULL;
    mixed = (mixed ^ (mixed >> 27U)) * 0x94D049BB133111EBULL;
    return mixed ^ (mixed >> 31U);
}

math::Rect2D ViewState3D::placePart(const math::Rect2D& part, const math::Rect2D& destination) noexcept {
    return {destination.x + part.x * destination.width, destination.y + part.y * destination.height, part.width * destination.width, part.height * destination.height};
}

bool ViewState3D::readsVoxels(const ViewState3D& view) noexcept {
    return !view.effects.empty() && view.needs.voxelSize > 0.0F;
}

// Whether the image of the paths shows the surface of the draw, so the view draws only its depth.
bool ViewState3D::showsPaths(const ViewState3D& view, const DrawItem3D& draw, const Material3D& material) noexcept {
    return view.traced != nullptr && draw.part == DrawItem3D::Part::Surface && view.traced->replaces(draw.place, material);
}

// Each pixel of jitter moves the view by two pixels of the range from -1 to 1, scaled by w so it holds at every depth, as the jitter of a camera does: the rows of clip space along x and y take the jitter times the row of w.
math::Mat4 ViewState3D::applyJitter(const math::Mat4& projection, math::Vec2 jitter, int width, int height) noexcept {
    const float shiftX = 2.0F * jitter.x / static_cast<float>(width);
    const float shiftY = -2.0F * jitter.y / static_cast<float>(height);
    math::Mat4 jittered = projection;
    for (std::size_t column = 0; column < 4; ++column) {
        jittered.values[column * 4] += shiftX * projection.values[column * 4 + 3];
        jittered.values[column * 4 + 1] += shiftY * projection.values[column * 4 + 3];
    }

    return jittered;
}

// A view draws a G-buffer when its effects or the volumes and planar shadows of its lights read it, its soft or transmissive surfaces read its depth, its antialiasing follows the motion of its surfaces, an effect of its lens reads their depth, it measures the anchors of its camera, it draws the depth that the GPU simulates with, it shades its tiles at rates of their own or it shows a debug view.
bool ViewState3D::drawsGBuffer(const ViewState3D& view) noexcept {
    return view.like.surfaces || view.debugView != DebugView3D::None || view.softDraws > 0 || view.transmits || !view.effects.empty() || view.screenShadowCount > 0 || view.antialiasingNeeds.motion || view.antialiasingNeeds.reactive || view.postNeeds.depth || view.postNeeds.normals || view.postNeeds.motion || view.anchorCamera != nullptr || view.sceneDepth || !view.outlineDraws.empty() || view.debugTests || view.coarse || view.marchesClouds;
}

// The images that the effects of a stage write into.
const ViewState3D::StepImages& ViewState3D::getStageImages(const ViewState3D& view, PostEffect3D::Stage stage) noexcept {
    if (stage == PostEffect3D::Stage::Display || stage == PostEffect3D::Stage::Output) {
        return view.display;
    }

    return stage == PostEffect3D::Stage::Lens && view.upscales ? view.lens : view.post;
}

// The nine harmonics of the ambient light of the environment along the up axis, as `haylen_environment_irradiance` of the shader library adds them.
math::Vec3 ViewState3D::getSkyIlluminance(const ViewState3D& view) noexcept {
    math::Vec3 light{};
    for (const auto& [harmonic, share] : {std::pair{0U, 0.282095F}, std::pair{1U, 0.488603F}, std::pair{6U, -0.315392F}, std::pair{8U, -0.546274F}}) {
        const std::array<float, 4>& color = view.lights.irradiance[harmonic];
        light += math::Vec3{color[0], color[1], color[2]} * share;
    }

    return {std::max(light.x, 0.0F), std::max(light.y, 0.0F), std::max(light.z, 0.0F)};
}

// A view lists each environment that its draws reflect once a frame, and folds its number and version into its digest, so a change of the environment keeps the view from holding still.
void ViewState3D::takeReflectionEnvironment(ViewState3D& view, const lighting3d::Environment3D& environment) {
    auto found = std::ranges::find(view.reflectionEnvironments, environment, &ReflectionEnvironment::environment);
    if (found == view.reflectionEnvironments.end()) {
        view.reflectionEnvironments.push_back({.environment = environment});
        found = std::prev(view.reflectionEnvironments.end());
    }

    if (found->listed) {
        return;
    }

    found->listed = true;
    view.digest = fold(fold(view.digest, environment.getId()), environment.getVersion());
}

// The environment that a material reflects in place of the environment of the view, once its bake of the frame is there.
const ViewState3D::ReflectionEnvironment* ViewState3D::findReflectionEnvironment(const ViewState3D& view, const Material3D& material) noexcept {
    const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment;
    if (!environment) {
        return nullptr;
    }

    const auto found = std::ranges::find(view.reflectionEnvironments, *environment, &ReflectionEnvironment::environment);
    return found != view.reflectionEnvironments.end() && found->bake ? &*found : nullptr;
}

bool ViewState3D::awaitsReflectionEnvironment(const ViewState3D& view, const Material3D& material) noexcept {
    const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment;
    return environment && std::ranges::any_of(view.reflectionEnvironments, [&environment](const ReflectionEnvironment& reflection) { return reflection.awaited && reflection.environment == *environment; });
}

// The share of an instance is measured on the narrower side of the view, whose projection scale is the larger one, so a tall view and a wide view that see the same angle across their narrower side pick the same level. A view of a part of an image, whose projection enlarges the part, measures the share on the whole image, so the tiles of a capture and the pixel of a pick draw the levels of the whole view.
float ViewState3D::getProjectionScale(const ViewState3D& view) noexcept {
    const math::Mat4& projection = view.grouped ? view.groupProjection : view.projection;
    const float across = static_cast<float>(view.width) / static_cast<float>(view.tile.width);
    const float down = static_cast<float>(view.height) / static_cast<float>(view.tile.height);
    return std::max(projection.get(0, 0) * across, projection.get(1, 1) * down);
}

float ViewState3D::getShare(const ViewState3D& view, const math::Sphere3D& bounds, float scale) noexcept {
    const Camera3D& sight = getSightCamera(view);
    const math::Mat4& projection = view.grouped ? view.groupProjection : view.projection;
    const bool perspective = projection.get(3, 3) == 0.0F;
    return bounds.radius * scale / (perspective ? std::max(math::Vec3::distance(bounds.center, sight.position), sight.nearPlane) : 1.0F);
}

const Camera3D& ViewState3D::getSightCamera(const ViewState3D& view) noexcept {
    return view.grouped ? view.group : view.camera;
}

// The rectangle in pixels from the top-left corner of the view that holds the box around the sphere, or the whole view when a corner of the box lies behind the camera.
math::Rect2D ViewState3D::getPixelBounds(const math::Mat4& viewProjection, const math::Sphere3D& sphere, int width, int height) noexcept {
    const math::Rect2D whole{0.0F, 0.0F, static_cast<float>(width), static_cast<float>(height)};
    math::Vec2 low{std::numeric_limits<float>::max(), std::numeric_limits<float>::max()};
    math::Vec2 high{std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest()};
    for (int corner = 0; corner < 8; ++corner) {
        const math::Vec3 offset{(corner & 1) != 0 ? sphere.radius : -sphere.radius, (corner & 2) != 0 ? sphere.radius : -sphere.radius, (corner & 4) != 0 ? sphere.radius : -sphere.radius};
        const math::Vec3 point = sphere.center + offset;
        const math::Vec4 clip = viewProjection * math::Vec4::fromVec3(point, 1.0F);
        if (clip.w <= 0.0F) {
            return whole;
        }

        const math::Vec2 device{clip.x / clip.w, clip.y / clip.w};
        low = {std::min(low.x, device.x), std::min(low.y, device.y)};
        high = {std::max(high.x, device.x), std::max(high.y, device.y)};
    }

    const math::Vec2 topLeft{(low.x * 0.5F + 0.5F) * whole.width, (0.5F - high.y * 0.5F) * whole.height};
    const math::Vec2 bottomRight{(high.x * 0.5F + 0.5F) * whole.width, (0.5F - low.y * 0.5F) * whole.height};
    return math::Rect2D::fromMinMax(topLeft, bottomRight).intersection(whole);
}

// The opaque lit surfaces of a view shade once for several pixels of its tiles, while a surface that leaves points out, and one that writes its own depth, would leave out or move whole blocks of pixels.
bool ViewState3D::shadesCoarsely(const ViewState3D& view, const MeshState3D& meshState, std::uint64_t bits) noexcept {
    return view.coarse && meshState.alpha == MeshState3D::AlphaDraw::Solid && (bits & SurfaceBits3D::kLitBit) != 0 && (bits & (SurfaceBits3D::kMaskBit | SurfaceBits3D::kLogDepthBit)) == 0;
}

// A view draws one view in each pass, and the first eye of a pair that draws both eyes in one pass draws two.
int ViewState3D::getViews(const ViewState3D& view) noexcept {
    return view.eyeLayer == 0 ? gpu::Device::kMultiviewViews : 1;
}

// The clear color of a view in linear light, premultiplied, which a view of 8 bits keeps compressed as its surfaces keep their light.
math::Color ViewState3D::getClearLight(const ViewState3D& view) noexcept {
    math::Color light = view.camera.clearColor.getLinear();
    if (view.compresses) {
        light = {light.r / (1.0F + light.r), light.g / (1.0F + light.g), light.b / (1.0F + light.b), light.a};
    }

    return light.getPremultiplied();
}

// How the fog of a view meets a surface, by the numbers of `haylen/3d/draw3d.glsl`: not at all for one that takes none or draws without tone mapping, over the light that the surface hides from what lies behind it, or, for a surface that changes the light behind it, which already holds its fog, only as less of that change.
float ViewState3D::getFogKind(const Material3D::Options& options) noexcept {
    if (!options.fog || !options.toneMapped) {
        return 0.0F;
    }

    if (options.alphaMode != Material3D::AlphaMode::Blend) {
        return 1.0F;
    }

    switch (options.blend) {
    case Material3D::Blend::Normal:
    case Material3D::Blend::Premultiplied:
    case Material3D::Blend::Custom:
        break;
    case Material3D::Blend::Additive:
    case Material3D::Blend::Subtractive:
        return 2.0F;
    case Material3D::Blend::Multiply:
        return 3.0F;
    }

    return 1.0F;
}

bool ViewState3D::isUntoned(const Material3D& material) noexcept {
    return !material.getOptions().toneMapped;
}

// The bits of the variants that every surface of a view takes: logarithmic depth, and the two eyes of a pass of two views.
std::uint64_t ViewState3D::getViewBits(const ViewState3D& view) noexcept {
    return (view.logarithmicDepth ? SurfaceBits3D::kLogDepthBit : 0U) | (view.eyeLayer == 0 ? SurfaceBits3D::kStereoBit : 0U);
}

// The view shows its background image in the queue of the sky, unless the depth of the background drew it already, and the background of its environment.
bool ViewState3D::showsBackground(const ViewState3D& view) noexcept {
    const bool showsImage = view.camera.clear == Camera3D::Clear::Image && !view.camera.background.depth.isValid();
    return showsImage || view.camera.clear == Camera3D::Clear::Environment;
}

// The fog of the view lies in front of the background that the view clears to, and never over what another view or the 2D renderer drew behind it.
bool ViewState3D::fogsBackground(const ViewState3D& view) noexcept {
    if (view.camera.clear == Camera3D::Clear::None || view.camera.clear == Camera3D::Clear::Depth) {
        return false;
    }

    if (!view.fog || !view.fogVolumes.empty()) {
        return !view.fogVolumes.empty();
    }

    const lighting3d::Fog3D::Options& options = view.fog->getOptions();
    return options.maxOpacity > 0.0F && options.backgroundOpacity > 0.0F;
}

// The inverse of the rotation of a sky as the parts x, y, z and w of a quaternion, which takes a direction of the world back into the cube that holds the sky without its rotation.
std::array<float, 4> ViewState3D::getSkyTurn(const math::Quat& rotation) noexcept {
    return {-rotation.x, -rotation.y, -rotation.z, rotation.w};
}

// The scale and offset that take a pixel of the view to its point in the clip space of the view. The projection of a tile of a capture is already that of its part of the whole image.
std::array<float, 4> ViewState3D::getSkyPlace(const ViewState3D& view) noexcept {
    return {2.0F / static_cast<float>(view.width), -2.0F / static_cast<float>(view.height), -1.0F, 1.0F};
}

// The place of the eye of a view from the middle of the ground of its background. The picture ends at the dome, so an eye that leaves it sees the picture from the edge.
math::Vec3 ViewState3D::getGroundEye(const ViewState3D& view, const lighting3d::Environment3D::Ground& ground) noexcept {
    const math::DVec3 origin = view.world->getOrigin();
    const math::DVec3 eye = math::DVec3::fromVec3(view.camera.position) + origin - ground.center;
    const double away = eye.getLength();
    const double farthest = static_cast<double>(ground.radius) * kGroundReach;
    return (away > farthest ? eye * (farthest / away) : eye).toVec3();
}

bool ViewState3D::showsSkyShader(const ViewState3D& view) noexcept {
    const std::optional<lighting3d::Environment3D>& environment = getEnvironment(view);
    if (!view.environment || view.camera.clear != Camera3D::Clear::Environment) {
        return false;
    }

    const lighting3d::Environment3D::Options& options = environment->getOptions();
    return options.sky == lighting3d::Environment3D::Sky::Shader && options.background.blur == 0.0F && !options.background.ground;
}

bool ViewState3D::keepsPicture(const ViewState3D& view) noexcept {
    return view.capture != 0 || view.prepares || view.skyFace || view.probeFace || view.cells;
}

bool ViewState3D::showsClouds(const ViewState3D& view) noexcept {
    return view.sky && CloudLayers3D::isVisible(getEnvironment(view)->getOptions());
}

math::Vec3 ViewState3D::getSkyEye(const ViewState3D& view) noexcept {
    return view.cells ? math::Vec3{} : view.camera.position;
}

const std::optional<lighting3d::Environment3D>& ViewState3D::getEnvironment(const ViewState3D& view) noexcept {
    return view.heldEnvironment ? view.heldEnvironment : getOwnEnvironment(view);
}

math::Quat ViewState3D::getWorldTurn(const ViewState3D& view) noexcept {
    return view.camera.environment ? math::Quat::identity() : view.world->getEnvironmentRotation();
}

const std::optional<lighting3d::Environment3D>& ViewState3D::getOwnEnvironment(const ViewState3D& view) noexcept {
    return view.camera.environment ? view.camera.environment : view.world->getEnvironment();
}

// Nobody sees the shadows of a light without light, such as a sun at night, or shadows without strength. A preparation takes them all, since only what it compiles counts and the light may shine by the time that the world shows.
bool ViewState3D::throwsShadows(const ViewState3D& view, const lighting3d::Light3D& light) noexcept {
    const bool shows = light.getStandardIntensity() != 0.0F && light.color.getLuminance() != 0.0F && light.shadowIntensity > 0.0F;
    return light.castsShadows && light.canCastShadows() && (shows || view.prepares);
}

void ViewState3D::releaseSurfaces() {
    surfaceDepths = {};
    surfaceNormals = {};
    motion = {};
    previousLight = {};
    occlusion = {};
    reflections = {};
    indirect = {};
    surfaceWidth = 0;
    surfaceHeight = 0;
    depthIndex = 0;
}

std::span<const lighting3d::Light3D> ViewState3D::getLights(const ViewState3D& view) noexcept {
    return view.dimsLights ? std::span<const lighting3d::Light3D>(view.dimmedLights) : view.world->getLights();
}

// The scale and offset of the texture coordinates of the image across the view: the image fills the view when stretched, fills its longer side and loses the edges of the other when it covers, and fills its shorter side with bars along the other when the view contains it.
std::array<float, 4> ViewState3D::getBackgroundFit(const Camera3D::Background& background, float viewAspect) noexcept {
    if (background.fit == Camera3D::BackgroundFit::Stretch) {
        return {1.0F, 1.0F, 0.0F, 0.0F};
    }

    // The image of one eye of a stereo layout takes half of the image.
    const float across = background.layout == ImageLayout3D::SideBySide ? 0.5F : 1.0F;
    const float down = background.layout == ImageLayout3D::TopAndBottom ? 0.5F : 1.0F;
    const float imageAspect = static_cast<float>(background.image.getWidth()) * across / (static_cast<float>(background.image.getHeight()) * down);
    const bool wider = viewAspect > imageAspect;
    const bool fillsWidth = background.fit == Camera3D::BackgroundFit::Cover ? wider : !wider;
    if (fillsWidth) {
        const float scale = imageAspect / viewAspect;
        return {1.0F, scale, 0.0F, (1.0F - scale) * 0.5F};
    }

    const float scale = viewAspect / imageAspect;
    return {scale, 1.0F, (1.0F - scale) * 0.5F, 0.0F};
}

math::Mat4 ViewState3D::getTurn(const math::Mat4& viewMatrix) noexcept {
    math::Mat4 turn = viewMatrix;
    turn.values[12] = 0.0F;
    turn.values[13] = 0.0F;
    turn.values[14] = 0.0F;
    return turn;
}

// The sky of an atmosphere stands still in its world while its stars turn, and the stars are what shows where the sky moved to.
std::optional<math::Quat> ViewState3D::getSkyRotation(const ViewState3D& view) {
    const Camera3D::Background& background = view.camera.background;
    if (view.camera.clear == Camera3D::Clear::Image && background.projection != Camera3D::BackgroundProjection::Flat) {
        return math::Quat::fromAxisAngle(math::Vec3::up(), background.rotation);
    }

    if (view.camera.clear != Camera3D::Clear::Environment || !view.environment) {
        return std::nullopt;
    }

    const lighting3d::Environment3D::Options& options = getEnvironment(view)->getOptions();
    const bool holdsAir = options.sky == lighting3d::Environment3D::Sky::Atmosphere;
    return holdsAir ? getStarRotation(view) : (view.environmentRotation * options.background.rotation).getNormalized();
}

// The stars of an atmosphere turn with the rotation of its environment, and with that of the world where the world names it.
math::Quat ViewState3D::getStarRotation(const ViewState3D& view) {
    return (getWorldTurn(view) * getEnvironment(view)->getOptions().rotation).getNormalized();
}

// The ground that the picture behind a view lies on, or nothing for a sky that is far away on every side.
const lighting3d::Environment3D::Ground* ViewState3D::findSkyGround(const ViewState3D& view) {
    if (view.camera.clear != Camera3D::Clear::Environment || !view.environment) {
        return nullptr;
    }

    const std::optional<lighting3d::Environment3D::Ground>& ground = getEnvironment(view)->getOptions().background.ground;
    return ground ? &*ground : nullptr;
}

bool ViewState3D::Identity::matches(const Identity& other) const noexcept {
    const bool sameWorld = !world.owner_before(other.world) && !other.world.owner_before(world);
    return kind == other.kind && sameWorld && eye == other.eye && onScreen == other.onScreen;
}

bool ViewState3D::Identity::sharesTarget(const Identity& other) const noexcept {
    return !target.owner_before(other.target) && !other.target.owner_before(target);
}

std::uint32_t ViewState3D::getWithout(const Renderer3D::ViewOptions& options) noexcept {
    return options.without ? options.without->getId() : 0;
}

// An eye of a stereo camera sees through the camera moved to the eye, which ranks its lights and plans its shadows from there, with the projection of the eye for the whole area, so an eye that covers half the area squeezes the view into its half as a display of stereo halves takes it.
ViewSight3D ViewState3D::seeEye(const Camera3D& camera, Camera3D::Eye eye, const math::Rect2D& area, math::Vec2 size, const DepthConvention3D& depth) {
    return {.camera = &camera, .position = camera.getEyePosition(eye), .width = static_cast<int>(size.x), .height = static_cast<int>(size.y), .viewMatrix = camera.getEyeViewMatrix(eye), .projection = camera.getEyeProjectionMatrix(eye, size, depth.depthRange, depth.reversedDepth), .area = area, .eye = eye};
}

// The output of a view of sRGB or of linear light keeps the primaries of sRGB, and one of Display P3 moves to its primaries. The columns of each matrix are the primaries of one space seen in the other.
ViewState3D::OutputSpace ViewState3D::getOutputSpace(graphics::Texture::ColorSpace space) noexcept {
    if (space != graphics::Texture::ColorSpace::DisplayP3) {
        return {.toOutput = math::Mat3::identity(), .fromOutput = math::Mat3::identity(), .luminance = {0.2126F, 0.7152F, 0.0722F}};
    }

    using Kind = math::ColorSpace::Kind;
    const std::array<math::Color, 3> primaries{math::Color{1.0F, 0.0F, 0.0F, 1.0F}, math::Color{0.0F, 1.0F, 0.0F, 1.0F}, math::Color{0.0F, 0.0F, 1.0F, 1.0F}};
    std::array<math::Vec3, 3> to{};
    std::array<math::Vec3, 3> from{};
    for (std::size_t axis = 0; axis < 3; ++axis) {
        const math::Color moved = math::ColorSpace::convert(primaries[axis], Kind::Srgb, Kind::DisplayP3);
        const math::Color back = math::ColorSpace::convert(primaries[axis], Kind::DisplayP3, Kind::Srgb);
        to[axis] = {moved.r, moved.g, moved.b};
        from[axis] = {back.r, back.g, back.b};
    }

    const math::Vec3 luminance{math::ColorSpace::luminance(primaries[0], Kind::DisplayP3), math::ColorSpace::luminance(primaries[1], Kind::DisplayP3), math::ColorSpace::luminance(primaries[2], Kind::DisplayP3)};
    return {.toOutput = math::Mat3::fromColumns(to[0], to[1], to[2]), .fromOutput = math::Mat3::fromColumns(from[0], from[1], from[2]), .luminance = luminance};
}

// A tile of a capture places itself in the whole image in the pixels that the view draws at its resolution scale, which a capture rounds so 64 pixels of the image draw a whole number of pixels.
ViewTile3D ViewState3D::scaleTile(const ViewTile3D& tile, float scale) noexcept {
    const auto scaled = [scale](int side) { return static_cast<int>(std::lround(static_cast<float>(side) * scale)); };
    return {.x = scaled(tile.x), .y = scaled(tile.y), .width = std::max(1, scaled(tile.width)), .height = std::max(1, scaled(tile.height)), .reach = scaled(tile.reach), .capture = tile.capture};
}

// The effects of a tile of a capture count the frames of the tile, so every tile draws the same noise and jitter in the same frame of its own, and the effects of a view of the screen count the frames of its slot, so a view draws the same sequence from its first frame whatever the engine drew before it.
std::uint64_t ViewState3D::getEffectFrame(const ViewState3D& view) noexcept {
    return view.capture != 0 ? view.tileFrame : view.slotFrame;
}

// The projection of a part of the whole image: the rows of clip space along x and y scale the part to the range from -1 to 1 and move its middle to the middle, times the row of w so the move holds at every depth, as the jitter of a camera does. The rows of an image run down from its top, and y runs up in clip space.
math::Mat4 ViewState3D::cropProjection(const math::Mat4& projection, const math::Rect2D& part, int width, int height) noexcept {
    const float scaleX = static_cast<float>(width) / part.width;
    const float scaleY = static_cast<float>(height) / part.height;
    const float middleX = 2.0F * (part.x + part.width * 0.5F) / static_cast<float>(width) - 1.0F;
    const float middleY = 1.0F - 2.0F * (part.y + part.height * 0.5F) / static_cast<float>(height);
    math::Mat4 cropped = projection;
    for (std::size_t column = 0; column < 4; ++column) {
        const float w = projection.values[column * 4 + 3];
        cropped.values[column * 4] = scaleX * (projection.values[column * 4] - middleX * w);
        cropped.values[column * 4 + 1] = scaleY * (projection.values[column * 4 + 1] - middleY * w);
    }

    return cropped;
}

// A face of a sky looks along an axis of the world from the position of the camera through a square of a right angle, and keeps the light of the world as it is, in an image of half floats without the curve of sRGB.
Camera3D ViewState3D::makeSkyCamera(const Camera3D& camera, std::size_t face) {
    const auto& [forward, up] = kSkyFaces[face];
    const math::Vec3 right = math::Vec3::cross(forward, up);
    Camera3D view = camera;
    view.rotation = math::Quat::fromMatrix(math::Mat3::fromColumns(right, up, -forward));
    view.projection = Camera3D::Projection::Perspective;
    view.fieldOfView = math::Math::kPi / 2.0F;
    view.fovAxis = Camera3D::FovAxis::Vertical;
    view.physical.reset();
    view.exposure = 1.0F;
    view.autoExposure.reset();
    view.stereo.reset();
    view.viewport = math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F};
    view.scissor.reset();
    view.jitter = {};
    view.effects.clear();
    view.antialiasing.clear();
    view.post = {};
    view.post.toneMapping = "none";
    view.samples.reset();
    view.resolutionScale = 1.0F;
    view.renderHeight.reset();
    view.colorFormat = gpu::Device::PixelFormat::Rgba16Float;
    view.outputColorSpace = graphics::Texture::ColorSpace::Linear;
    return view;
}

math::DVec3 ViewState3D::followCamera(const RenderWorld3D& world, math::DVec3& origin, Camera3D& camera) {
    const math::DVec3 offset = world.getOrigin() - origin;
    origin = world.getOrigin();
    if (offset != math::DVec3{}) {
        camera.shiftOrigin(offset);
    }

    return offset;
}

} // namespace haylen::graphics3d
