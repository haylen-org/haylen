#include "3d/graphics/ViewImages3D.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <span>
#include <stdexcept>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/ScreenPass3D.hpp"
#include "3d/graphics/StereoViewBlock3D.hpp"
#include "3d/graphics/SurfaceSlots3D.hpp"
#include "3d/graphics/ViewBlock3D.hpp"
#include "3d/graphics/ViewOutput3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/SceneDepth3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/GpuObject.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureResource.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::graphics3d {

void ViewImages3D::forgetPairs() {
    eyePairs.clear();
}

void ViewImages3D::loadResolve() {
    if (shared.device.getGpu().getCapabilities().multisampledTextures) {
        resolveShader = shared.shaders.get("resolve3d");
        resolveShader->prepare(shared.device);
    }
}

// The first view on the screen that draws a world draws the depth that something asked the world for, or its first view without one there, such as the first eye of a headset, so the depth stays with one camera while the app keeps its views.
void ViewImages3D::chooseSceneDepths() {
    for (std::size_t buffer = 0; buffer < shared.buffers.size(); ++buffer) {
        if (!shared.buffers[buffer].drawn) {
            continue;
        }

        ViewState3D* chosen = nullptr;
        for (std::size_t index = 0; index < shared.viewCount; ++index) {
            ViewState3D& view = shared.views[index];
            const bool shows = view.buffer == buffer && !view.picks && !view.prepares && !view.probeFace && view.capture == 0;
            if (shows && (chosen == nullptr || (view.onScreen && !chosen->onScreen))) {
                chosen = &view;
            }
        }

        if (chosen == nullptr) {
            continue;
        }

        std::shared_ptr<SceneDepth3D> asked = shared.buffers[buffer].world.lock()->takeSceneDepthRequest();
        if (asked && !shared.deviceSupport.drawsSceneDepth()) {
            shared.degradations.add(Degradation3D::Kind::SceneDepth, 1, shared.deviceSupport.getReason(Degradation3D::Kind::SceneDepth));
            continue;
        }

        chosen->sceneDepth = std::move(asked);
    }
}

// A camera that names no color format takes the one of the device, and one that names a format the device does not draw into raises.
gpu::Device::PixelFormat ViewImages3D::chooseFormat(const Camera3D& camera) const {
    if (!camera.colorFormat) {
        return shared.deviceSupport.getColorFormat();
    }

    Camera3D::checkColorFormat(*camera.colorFormat);
    if (!shared.deviceSupport.drawsLight(*camera.colorFormat)) {
        throw std::invalid_argument(std::format("This device draws no 3D views into \"{}\". Leave the color format of the camera unset for the format the device draws, \"{}\".", core::EnumNames<gpu::Device::PixelFormat>::name(*camera.colorFormat), core::EnumNames<gpu::Device::PixelFormat>::name(shared.deviceSupport.getColorFormat())));
    }

    return *camera.colorFormat;
}

// The image of a view keeps its size, its format and its samples while the view does, so a frame that draws what the frame before drew makes nothing. A view that weighs its samples keeps them for the pass that resolves them, with a depth of its own that lives only inside the pass of a view that clears, and the samples of a view that the hardware resolves live only inside its pass when it clears, which a tile GPU keeps in the memory of its tiles. A view that keeps what it drew before keeps its samples and its depth too, in images that it then holds on to, so surfaces that take a pass of their own come and go without an image made again. A view that keeps the light that its blended surfaces add holds it in a second color, which they draw in a pass of their own.
void ViewImages3D::prepareTarget(ViewState3D& view) {
    const bool cleared = view.camera.clear != Camera3D::Clear::None && !view.split && view.untonedDraws == 0;
    const bool weighted = view.samples > 1 && shared.deviceSupport.weighsSamples(view.samples, view.format);
    shared.degradations.add(Degradation3D::Kind::SampleResolve, view.samples > 1 && !weighted ? 1 : 0, shared.deviceSupport.getReason(Degradation3D::Kind::SampleResolve), core::Log::Level::Info);
    const bool memoryless = view.samples > 1 && !weighted && cleared;
    const bool transientDepth = weighted && cleared;
    const std::size_t colors = 1 + (view.blendsAdded ? 1U : 0U);
    view.keepsSamples = !cleared;
    prepareUntoned(view, weighted);
    const bool kept = view.target.isValid() && view.target.getWidth() == view.width && view.target.getHeight() == view.height && view.target.getOptions().sampleCount == view.samples && view.targetFormat == view.format && view.targetDepthFormat == view.depthFormat && (memoryless || !view.target.getOptions().memoryless) && view.weighted == weighted && (transientDepth || !view.transientDepth) && view.target.getColorCount() == colors;
    if (kept) {
        return;
    }

    view.weighted = weighted;
    view.transientDepth = transientDepth;
    view.targetFormat = view.format;
    view.targetDepthFormat = view.depthFormat;
    std::vector<gpu::Device::PixelFormat> formats(colors, view.format);
    if (!weighted) {
        view.sampleDepth = {};
        view.target = shared.device.createRenderTarget(view.width, view.height, {.filter = graphics::Texture::Filter::Nearest}, {.colorFormats = std::move(formats), .depthFormat = view.depthFormat, .sampleCount = view.samples, .memoryless = memoryless, .announcesLoss = false});
        return;
    }

    view.target = shared.device.createRenderTarget(view.width, view.height, {.filter = graphics::Texture::Filter::Nearest}, {.colorFormats = std::move(formats), .sampleCount = view.samples, .announcesLoss = false});
    view.sampleDepth = shared.device.makeImage({.width = view.width, .height = view.height, .sampleCount = view.samples, .format = view.depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .transient = transientDepth, .label = "haylen-view3d-depth"});
}

// The surfaces without tone mapping draw into an image of their own, which a view keeps for a while after the last of them left, so a label at the edge of the screen makes no image each time it comes back.
void ViewImages3D::prepareUntoned(ViewState3D& view, bool weighted) {
    if (view.untonedDraws == 0) {
        ++view.untonedUnused;
        if (view.untonedUnused == ViewState3D::kKeptSurfaceFrames) {
            view.untonedTarget = {};
        }

        return;
    }

    view.untonedUnused = 0;
    const bool memoryless = view.samples > 1 && !weighted;
    const graphics::RenderTarget& target = view.untonedTarget;
    const bool kept = target.isValid() && target.getWidth() == view.width && target.getHeight() == view.height && target.getOptions().sampleCount == view.samples && target.getOptions().memoryless == memoryless && view.untonedFormat == view.format;
    if (kept) {
        return;
    }

    view.untonedFormat = view.format;
    view.untonedTarget = shared.device.createRenderTarget(view.width, view.height, {.filter = graphics::Texture::Filter::Nearest}, {.colorFormats = {view.format}, .sampleCount = view.samples, .memoryless = memoryless, .announcesLoss = false});
}

// A view keeps the light that its blended surfaces and effects add where its camera clears only its depth, and lets its transmissive surfaces read the light behind them on a device that samples the depth images it draws into. Either one draws the surfaces of the view in more than one pass, as weighted transparency and clouds of splats do, and the images of a pair of eyes follow them.
void ViewImages3D::measureSurfaces(ViewState3D& view) {
    // A debug view shows what one pass over its G-buffer finds, so it takes no steps for the light of its surfaces. Its depth holds a stencil only for caps.
    if (view.debugView != DebugView3D::None) {
        view.stencilDepth = !view.capDraws.empty();
        view.depthFormat = view.stencilDepth ? *shared.deviceSupport.getStencilDepthFormat() : shared.deviceSupport.getDepthFormat();
        view.weightedDraws = 0;
        view.softDraws = 0;
        view.untonedDraws = 0;
        view.blendsAdded = false;
        view.keepsAdded = false;
        view.transmits = false;
        view.split = false;
        return;
    }

    view.stencilDepth = shared.deviceSupport.getStencilDepthFormat().has_value() && (view.stencilDraws > 0 || (view.stencilDepth && view.history));
    view.depthFormat = view.stencilDepth ? *shared.deviceSupport.getStencilDepthFormat() : shared.deviceSupport.getDepthFormat();
    const bool sorted = view.camera.transparency == Camera3D::Transparency::Weighted && !view.weighs;
    shared.degradations.add(Degradation3D::Kind::Transparency, sorted ? view.blendedDraws : 0, shared.deviceSupport.getReason(Degradation3D::Kind::Transparency));
    shared.degradations.add(Degradation3D::Kind::Stencil, view.stencilDepth ? 0 : view.stencilDraws, shared.deviceSupport.getReason(Degradation3D::Kind::Stencil));

    const bool depthOnly = view.camera.clear == Camera3D::Clear::Depth;
    view.blendsAdded = depthOnly && view.blendedDraws > 0;
    view.keepsAdded = view.blendsAdded || (depthOnly && view.postNeeds.added);
    if (view.keepsAdded) {
        constexpr std::array<std::string_view, 1> kAdditive{"additive"};
        if (const std::optional<std::string_view> missing = shared.shaders.getFeatures().findMissing(kAdditive)) {
            throw std::invalid_argument(shared.shaders.getFeatures().describeMissing(*missing));
        }
    }

    const bool canTransmit = shared.deviceSupport.getShadowFormat().has_value() && shared.deviceSupport.samplesDepth();
    view.transmits = view.transmissiveDraws > 0 && canTransmit && !view.cells;
    view.split = view.weightedDraws > 0 || view.transmits || view.blendsAdded || view.splatDraws > 0;
    shared.degradations.add(Degradation3D::Kind::Transmission, canTransmit ? 0 : view.transmissiveDraws, shared.deviceSupport.getReason(Degradation3D::Kind::Transmission));
}

// A view whose camera asks for variable rate shading shades its tiles by the light that it drew in the frame before and the motion of its surfaces, so its G-buffer keeps both. The passes of the two eyes of a pair draw both at once, which takes no image of rates, the tiles and the panoramas of a capture and the faces of a probe draw few frames, and a debug view shows no light.
void ViewImages3D::prepareShadingRates(ViewState3D& view) {
    const bool asked = view.camera.variableRateShading && view.debugView == DebugView3D::None && view.eyeLayer == -1 && view.capture == 0 && !view.probeFace && !view.prepares;
    const ViewEffect3D::Support support = asked ? shared.deviceSupport.getSupport(Degradation3D::Kind::VariableRateShading) : ViewEffect3D::Support{};
    const bool runs = support.state == ViewEffect3D::Support::State::Supported;
    shared.degradations.add(Degradation3D::Kind::VariableRateShading, runs ? 0 : 1, support.reason, core::Log::Level::Info);
    if (!asked || !runs) {
        view.shadingRates = {};
        return;
    }

    if (!shadingRateProgram) {
        graphics::Shader shader = shared.shaders.get("shadingrate3d");
        shader.prepare(shared.device);
        shadingRateProgram.emplace(shared.device, std::move(shader), "shadingrate3d");
    }

    view.coarse = true;
    view.needs.motion = true;
    view.needs.previousLight = true;
    view.shadingRates.prepare(shared.device, view.width, view.height);
}

// Draws a filter of the scale of a view over the image of the size of its area, which it returns.
gpu::Device::Image ViewImages3D::drawScale(const ViewState3D& view, ScaleFilter filter, gpu::Device::Image source, gpu::Device::Image target, const ScaleBlock& block, std::string_view label) {
    gpu::Device::Bindings bindings;
    bindings.textures[0] = source;
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Linear, .mipmaps = false});
    const int passViews = ViewState3D::getViews(view);
    const auto index = static_cast<std::size_t>(filter);
    const gpu::Device::Pipeline pipeline = ScreenPass3D::getPipeline(shared.composer, *scaleShader, kScalePrograms[index], {}, view.format, gpu::Device::ColorMask::All, passViews);
    const gpu::Device::ColorAttachment color{.image = target, .load = gpu::Device::Load::DontCare};
    ScreenPass3D::draw(shared.device, shared.composer, color, view.areaWidth, view.areaHeight, pipeline, bindings, std::as_bytes(std::span(&block, 1)), label, passViews);
    return target;
}

// The reactive mask and the image of the colors of a view keep the size of the view and of its area while its antialiasing reads them, and leave with it.
void ViewImages3D::prepareFrameData(ViewState3D& view) {
    const bool reactive = view.antialiasing && view.antialiasingNeeds.reactive;
    if (!reactive) {
        view.reactive = {};
    } else if (!view.reactive.isValid() || view.reactiveWidth != view.width || view.reactiveHeight != view.height) {
        view.reactiveWidth = view.width;
        view.reactiveHeight = view.height;
        view.reactive = shared.makeStepImage(view, view.width, view.height, kRevealageFormat, "haylen-reactive3d");
    }

    const bool colors = view.antialiasing && view.antialiasingNeeds.color;
    if (!colors) {
        view.colors = {};
    } else if (!view.colors.isValid() || view.colorsWidth != view.areaWidth || view.colorsHeight != view.areaHeight) {
        view.colorsWidth = view.areaWidth;
        view.colorsHeight = view.areaHeight;
        view.colors = shared.makeStepImage(view, view.areaWidth, view.areaHeight, shared.deviceSupport.getColorFormat(), "haylen-colors3d");
    }
}

// The depth of a point along the camera is minus its z in the space of the view, the third row of the view matrix negated, and the motion of the G-buffer takes the matrix and the row of the frame before, that matrix with the jitter of this frame, so the motion holds no jitter. Logarithmic depth replaces the depth of clip space with one that is linear in that depth and meets the near and far values of the graphics API at the near and far planes, through the w of clip space that the projection gives each depth, so the view clips there for every projection.
void ViewImages3D::placeDepth(ViewState3D& view) const {
    const std::array<float, 16>& matrix = view.viewMatrix.values;
    const std::array<float, 16>& previous = view.previousViewMatrix.values;
    view.block.viewProjection = view.viewProjection.values;
    view.block.depthRow = {-matrix[2], -matrix[6], -matrix[10], -matrix[14]};
    view.block.previousViewProjection = (ViewState3D::applyJitter(view.previousSteadyProjection, view.jitter, view.width, view.height) * view.previousViewMatrix).values;
    view.block.previousDepthRow = {-previous[2], -previous[6], -previous[10], -previous[14]};
    const bool parallel = view.camera.projection == Camera3D::Projection::Orthographic;
    view.block.pixels = {static_cast<float>(view.width), static_cast<float>(view.height), shared.getViewPixelsPerPoint(view), parallel ? 1.0F : 0.0F};

    // The camera and its axes, which the rows of the view matrix hold, keep the times of the world that the upload of the frame gives them.
    const math::Vec3 eye = view.camera.position;
    view.block.eye = {eye.x, eye.y, eye.z};
    view.block.right = {matrix[0], matrix[4], matrix[8]};
    view.block.up = {matrix[1], matrix[5], matrix[9], 0.0F};
    view.block.clipDepth = {};

    // A depth of the image turns into the depth of clip space by the range of the graphics API, and then into the distance along the camera by the rows of the projection that give the z and the w of clip space.
    const std::array<float, 16>& projected = view.projection.values;
    const bool fromNegativeOne = shared.depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float spread = fromNegativeOne ? 2.0F : 1.0F;
    const float start = fromNegativeOne ? -1.0F : 0.0F;
    view.depthNumbers = {-projected[15] * spread, projected[14] - projected[15] * start, -projected[11] * spread, projected[10] - projected[11] * start};
    view.logDepth = {};
    view.fragmentDistance = {};
    if (!view.logarithmicDepth) {
        return;
    }

    const float nearPlane = view.camera.nearPlane;
    const float farPlane = view.camera.farPlane;
    const std::array<float, 16>& projection = view.projection.values;
    const float nearW = projection[15] - projection[11] * nearPlane;
    const float farW = projection[15] - projection[11] * farPlane;
    const bool negativeOne = shared.depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    const float nearValue = shared.depth.reversedDepth ? 1.0F : (negativeOne ? -1.0F : 0.0F);
    const float farValue = shared.depth.reversedDepth ? 0.0F : 1.0F;
    const float scale = (farValue * farW - nearValue * nearW) / (farPlane - nearPlane);
    view.block.clipDepth = {scale, nearValue * nearW - scale * nearPlane, 0.0F, 0.0F};
    view.logDepth = {1.0F / nearPlane, 1.0F / std::log2(farPlane / nearPlane), shared.depth.reversedDepth ? 1.0F : 0.0F, 1.0F / farPlane};

    // A fragment takes its distance from the w of clip space, which the reciprocal of the w of its position holds and which grows with the distance through every projection that takes logarithmic depth.
    view.fragmentDistance = {projection[15] / projection[11], -1.0F / projection[11], 0.0F, 0.0F};
}

void ViewImages3D::prepareScaleShader() {
    if (!scaleShader) {
        scaleShader = shared.shaders.get("scale3d");
        scaleShader->prepare(shared.device);
    }
}

// The tiles take their rates once the program compiled, in a view that holds the light of the frame before at its size, and every other frame shades every pixel.
void ViewImages3D::measureShadingRates(ViewState3D& view) {
    if (!view.coarse || !shadingRateProgram->isReady(shared.device) || !view.history) {
        return;
    }

    view.shadingRates.measure(shared.device, shared.composer, shadingRateProgram->getPipeline(shared.device), {.previousLight = view.previousLight.get(), .motion = view.motion.get()});
    view.measuredRates = true;
}

// The surfaces turn the normals of their back faces, so both eyes share a pass only on a device whose passes of two views tell the faces.
bool ViewImages3D::canMergeEyes(const ViewState3D& first, const ViewState3D& second) {
    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    const bool shown = first.debugView == DebugView3D::None && second.debugView == DebugView3D::None;
    if (!shown || !capabilities.multiview || !capabilities.multiviewFaces || !capabilities.depthLayers || !shared.shaders.getFeatures().has("stereoViews")) {
        return false;
    }

    const bool alike = first.width == second.width && first.height == second.height && first.format == second.format && first.samples == 1 && second.samples == 1 && first.untonedDraws == 0 && second.untonedDraws == 0;
    if (!alike) {
        return false;
    }

    const RenderWorld3D::Instances instances = first.world->getInstances();
    // clang-format off
    const auto draws = [this, &first, &instances](const DrawItem3D& draw) {
        return drawsStereo(variants.getSurfaceShader(DrawItem3D::getDrawMaterial(first, instances, draw)));
    };
    // clang-format on
    return std::ranges::all_of(first.capDraws, draws) && std::ranges::all_of(first.draws, draws);
}

// A shader draws the surfaces of a pass of two views when its variants take `stereo` and none of them writes the depth of the points that its hook moves, which follows the matrix of one eye. The answer stays with the contents of the shader, so a frame that draws what the frame before drew asks no shader again.
bool ViewImages3D::drawsStereo(const graphics::Shader& shader) {
    const std::shared_ptr<graphics::ShaderResource>& resource = shader.getResource();
    const std::uint32_t version = shader.getVersion();
    const auto found = std::ranges::find_if(stereoShaders, [&resource](const StereoShader& entry) { return entry.resource.lock() == resource; });
    if (found != stereoShaders.end() && found->version == version) {
        return found->draws;
    }

    const std::vector<std::string_view> features = shader.getFeatures();
    const bool draws = std::ranges::find(features, "stereo") != features.end() && std::ranges::find(features, SurfaceVariants3D::kFragmentDepth) == features.end();
    if (found != stereoShaders.end()) {
        found->version = version;
        found->draws = draws;
        return draws;
    }

    std::erase_if(stereoShaders, [](const StereoShader& entry) { return entry.resource.expired(); });
    stereoShaders.push_back({.resource = resource, .version = version, .draws = draws});
    return draws;
}

// The first eye of a pair that draws both eyes in one pass draws into a color and a depth of two layers, and into a second color of two layers for the light that its blended surfaces add where it keeps it, which it keeps while its size and format stay, and which go once the eyes draw apart.
void ViewImages3D::prepareStereoImages(ViewState3D& view) {
    if (view.eyeLayer != 0) {
        view.stereoColor = {};
        view.stereoDepth = {};
        view.stereoAdded = {};
        return;
    }

    constexpr auto kArray = gpu::Device::TextureType::Array;
    const bool kept = view.stereoColor.isValid() && view.stereoWidth == view.width && view.stereoHeight == view.height && view.stereoFormat == view.format && view.stereoDepthFormat == view.depthFormat;
    if (!kept) {
        view.stereoColor = shared.device.makeImage({.type = kArray, .width = view.width, .height = view.height, .layers = gpu::Device::kMultiviewViews, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-view3d-stereo"});
        view.stereoDepth = shared.device.makeImage({.type = kArray, .width = view.width, .height = view.height, .layers = gpu::Device::kMultiviewViews, .format = view.depthFormat, .kind = gpu::Device::ImageKind::DepthStencil, .label = "haylen-view3d-stereo-depth"});
        view.stereoAdded = {};
        view.stereoWidth = view.width;
        view.stereoHeight = view.height;
        view.stereoFormat = view.format;
        view.stereoDepthFormat = view.depthFormat;
    }

    if (!view.blendsAdded) {
        view.stereoAdded = {};
    } else if (!view.stereoAdded.isValid()) {
        view.stereoAdded = shared.device.makeImage({.type = kArray, .width = view.width, .height = view.height, .layers = gpu::Device::kMultiviewViews, .format = view.format, .kind = gpu::Device::ImageKind::RenderTarget, .label = "haylen-added3d-stereo"});
    }
}

// The block of both eyes takes the matrices, rows and axes of each eye from the block of its view, and what the eyes share from the first, with the sight of the group camera that the clusters of the first eye follow.
void ViewImages3D::writeStereoBlock(ViewState3D& view, const ViewState3D& second) {
    StereoViewBlock3D& block = view.stereoBlock;
    const std::array<const ViewBlock3D*, 2> eyes{&view.block, &second.block};
    for (std::size_t eye = 0; eye < eyes.size(); ++eye) {
        const ViewBlock3D& source = *eyes[eye];
        block.viewProjection[eye] = source.viewProjection;
        block.previousViewProjection[eye] = source.previousViewProjection;
        block.depthRow[eye] = source.depthRow;
        block.previousDepthRow[eye] = source.previousDepthRow;
        block.eye[eye] = {source.eye[0], source.eye[1], source.eye[2], 0.0F};
        block.right[eye] = {source.right[0], source.right[1], source.right[2], 0.0F};
        block.up[eye] = source.up;
    }

    block.clipDepth = view.block.clipDepth;
    block.pixels = view.block.pixels;
    block.times = {view.block.time, view.block.previousTime, 0.0F, 0.0F};
    block.groupViewProjection = (view.groupProjection * view.group.getViewMatrix()).values;
}

// The first eye of a pair that draws both eyes in one pass draws its surfaces through the block of both eyes, and every other view through its own.
void ViewImages3D::applyViewBlock(const ViewState3D& view) {
    gpu::Device& gpu = shared.device.getGpu();
    if (view.eyeLayer == 0) {
        gpu.applyUniforms(SurfaceSlots3D::kViewBlock, std::as_bytes(std::span(&view.stereoBlock, 1)));
        return;
    }

    gpu.applyUniforms(SurfaceSlots3D::kViewBlock, std::as_bytes(std::span(&view.block, 1)));
}

ViewState3D::Identity ViewImages3D::identify(const std::shared_ptr<RenderWorld3D>& world, const ViewSight3D& sight) const {
    if (sight.picks) {
        return {.kind = ViewState3D::Kind::Pick};
    }

    if (sight.prepares) {
        return {.kind = ViewState3D::Kind::Preparation};
    }

    if (sight.impostor) {
        return {.kind = ViewState3D::Kind::Impostor};
    }

    if (sight.probeFace) {
        return {.kind = ViewState3D::Kind::ProbeFace, .world = world};
    }

    if (sight.skyFace) {
        return {.kind = ViewState3D::Kind::SkyFace, .world = world};
    }

    if (sight.capture != 0) {
        return {.kind = ViewState3D::Kind::Capture, .world = world, .eye = sight.eye};
    }

    const bool onScreen = shared.composer.reachesScreen();
    ViewState3D::Identity identity{.kind = sight.cells ? ViewState3D::Kind::Cells : ViewState3D::Kind::App, .world = world, .eye = sight.eye, .onScreen = onScreen};
    identity.kind = sight.feedsWorld ? ViewState3D::Kind::Feeding : identity.kind;
    if (!onScreen) {
        identity.target = shared.composer.getCaptureTarget(shared.composer.getCurrentDestination()).getResource();
    }

    return identity;
}

// The slots of the views that the frame already holds come first in the list in the order of those views, and the others keep the order that they had, so views that show the same stay apart by their order among each other.
ViewState3D& ViewImages3D::takeSlot(const std::shared_ptr<RenderWorld3D>& world, const ViewSight3D& sight) {
    const ViewState3D::Identity identity = identify(world, sight);
    const auto next = shared.views.begin() + static_cast<std::ptrdiff_t>(shared.viewCount);
    auto taken = std::find_if(next, shared.views.end(), [&identity](const ViewState3D& view) { return view.identity.matches(identity) && view.identity.sharesTarget(identity); });
    if (taken == shared.views.end()) {
        taken = std::find_if(next, shared.views.end(), [&identity](const ViewState3D& view) { return view.identity.matches(identity); });
    }

    // The slot of a view of the frame before stays, since that view may still come in this one.
    if (taken == shared.views.end()) {
        taken = std::find_if(next, shared.views.end(), [this](const ViewState3D& view) { return view.takenFrame + 1 < shared.frame; });
    }

    if (taken == shared.views.end()) {
        const std::size_t slot = findFreeSlot();
        shared.views.emplace_back().slot = slot;
        taken = std::prev(shared.views.end());
    }

    const auto place = shared.views.begin() + static_cast<std::ptrdiff_t>(shared.viewCount);
    if (taken != place) {
        std::rotate(place, taken, std::next(taken));
    }

    ViewState3D& view = shared.views[shared.viewCount];
    view.identity = identity;
    view.takenFrame = shared.frame;
    return view;
}

std::size_t ViewImages3D::findFreeSlot() const noexcept {
    std::size_t slot = 0;
    while (std::ranges::any_of(shared.views, [slot](const ViewState3D& view) { return view.slot == slot; })) {
        ++slot;
    }

    return slot;
}

// The size of a view against its area: the resolution scale of its camera, or the one that draws the height that the camera fixes.
float ViewImages3D::findScale(const Camera3D& camera, int height) noexcept {
    return camera.renderHeight ? static_cast<float>(*camera.renderHeight) / static_cast<float>(height) : camera.resolutionScale;
}

// A side of a view in pixels at a resolution scale, at least one pixel.
int ViewImages3D::scaleSide(int side, float scale) noexcept {
    return std::max(1, static_cast<int>(std::lround(static_cast<float>(side) * scale)));
}

// The samples of the view resolve into its image of one sample through a pass that weighs each sample by 1 / (1 + luma), which equals the average of the samples tone mapped by x / (1 + luma) and mapped back by x / (1 - luma), so a very bright sample on an edge does not wash the dark samples of its pixel out, while a pixel of one light keeps it.
void ViewImages3D::resolveView(const ViewState3D& view, const graphics::RenderTarget& target, std::size_t index) {
    gpu::Device& gpu = shared.device.getGpu();
    const gpu::Device::ColorAttachment color{.image = target.getTexture(index).getResource()->getImage(), .load = gpu::Device::Load::DontCare};
    shared.composer.beginPass({.colors = std::span(&color, 1), .label = "haylen-resolve3d-pass"});
    ++shared.stats.passes;

    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    gpu.applyViewport(pixels);
    gpu.applyScissor(pixels);
    const gpu::Device::Pipeline pipeline = getResolvePipeline(view.format);
    if (shared.leavesOut(pipeline)) {
        shared.composer.endPass();
        return;
    }

    gpu.applyPipeline(pipeline);

    gpu::Device::Bindings bindings;
    bindings.textures[0] = target.getColorAttachment(index);
    bindings.samplers[0] = shared.device.getSampler({.filter = graphics::Texture::Filter::Nearest});
    gpu.applyBindings(bindings);

    const ViewOutput3D::TurnBlock turn{.turn = {kIdentity[0], kIdentity[1], kIdentity[4], kIdentity[5]}};
    const ResolveBlock settings{.settings = {static_cast<float>(view.samples), 0.0F, 0.0F, 0.0F}};
    gpu.applyUniforms(ViewOutput3D::kTurnBlock, std::as_bytes(std::span(&turn, 1)));
    gpu.applyUniforms(ViewOutput3D::kOutputBlock, std::as_bytes(std::span(&settings, 1)));
    gpu.draw(0, 3, 1);
    ++shared.stats.drawCalls;
    shared.composer.endPass();
}

// The light that the blended surfaces of a view add lies in the second color of its image, or of the images of both eyes in a pass of two views, and a view whose effects alone add light starts it as an image that a pass clears.
gpu::Device::Image ViewImages3D::getAdded(const ViewState3D& view) {
    if (view.blendsAdded) {
        return view.eyeLayer == 0 ? view.stereoAdded.get() : view.target.getTexture(1).getResource()->getImage();
    }

    if (!view.keepsAdded) {
        return {};
    }

    const gpu::Device::ColorAttachment cleared{.image = view.cleared.light[0].get(), .load = gpu::Device::Load::Clear, .clear = math::Color::transparent()};
    shared.composer.beginPass({.colors = std::span(&cleared, 1), .label = "haylen-added3d-pass", .views = ViewState3D::getViews(view)});
    ++shared.stats.passes;
    shared.composer.endPass();
    return view.cleared.light[0].get();
}

gpu::Device::Pipeline ViewImages3D::getResolvePipeline(gpu::Device::PixelFormat format) {
    const auto key = static_cast<std::uint64_t>(format);
    if (const gpu::Device::Pipeline found = resolveShader->findPipeline(key); shared.pipelineWaits.serves(found)) {
        return found;
    }

    const gpu::Device::ColorTarget color{.format = format};
    const graphics::Shader::Program& program = resolveShader->getProgram(shared.device, "resolve3d");
    graphics::GpuObject<gpu::Device::Pipeline> made = shared.device.makePipeline({.program = program.program.get(), .colors = std::span(&color, 1), .compileQueue = shared.pipelineWaits.getQueue(), .label = "haylen-resolve3d"});
    return resolveShader->keepPipeline(key, std::move(made));
}

// The second eye follows what the first eye culled, the lights it chose and the shadows planned for it, as a view of its group, while its own camera lights its surfaces from its eye.
void ViewImages3D::pairEyes(std::size_t first, std::size_t second) {
    shared.views[first].partner = second;
    shared.views[second].partner = first;
    shared.views[second].leader = first;
    eyePairs.emplace_back(first, second);
}

} // namespace haylen::graphics3d
