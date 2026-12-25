#include "support/FeatureViews3D.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <string_view>

#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/PathTracing3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/SplatData3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/3d/lighting/ReflectionProbe3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::test {

FeatureViews3D::FeatureViews3D(EngineFixture& engine, Tracing paths) : fixture(engine), tracing(paths), capabilities(engine.engine().getService<graphics3d::Renderer3D>().getCapabilities()) {
    target = fixture.engine().getGraphics().createRenderTarget(kSize, kSize);
    addSurfaces();
    addLights();
    addCameras();
    addSplats();
}

std::vector<std::string> FeatureViews3D::findDisagreements() {
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<DrawingScene>([this](core::Engine& engine) { render(engine); }));

    // A feature that a frame draws in full may wait for the frame before, such as the bake of an environment, so the views draw a few frames.
    Reduced features;
    Reduced named;
    const graphics3d::Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    for (int frame = 0; frame < kFrames; ++frame) {
        fixture.frames(1);
        for (const graphics3d::Degradation3D& degradation : renderer.getDegradations()) {
            const bool unnamed = degradation.name.empty();
            Reduced& reduced = unnamed ? features : named;
            reduced.emplace(unnamed ? std::string(core::EnumNames<graphics3d::Degradation3D::Kind>::name(degradation.kind)) : degradation.name, degradation.reason);
        }
    }

    std::vector<std::string> disagreements;
    if (renderer.getStats().views < cameras.size()) {
        disagreements.emplace_back("The renderer drew fewer views than the scene has cameras.");
    }

    for (const graphics3d::Capabilities3D::Feature& feature : capabilities.features) {
        compare(std::string(core::EnumNames<graphics3d::Degradation3D::Kind>::name(feature.kind)), feature.support, features, disagreements);
    }

    for (const auto* entries : {&capabilities.effects, &capabilities.postEffects, &capabilities.antialiasings}) {
        for (const graphics3d::Capabilities3D::Entry& entry : *entries) {
            compare(entry.name, entry.support, named, disagreements);
        }
    }

    return disagreements;
}

bool FeatureViews3D::rest() {
    return fixture.frameUntil([this] { return isResting(); }, EngineFixture::kCompileTimeout);
}

// The rays of the live probes leave until their light settled, and a frame is complete once the probes, the environments and the pipelines that its views wait for are there.
bool FeatureViews3D::isResting() const {
    using State = graphics3d::PathTracing3D::State;
    const graphics3d::Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    // clang-format off
    const bool traces = std::ranges::any_of(cameras, [this, &renderer](const graphics3d::Camera3D& camera) {
        const std::optional<graphics3d::PathTracing3D::Progress> progress = renderer.findPathTracing(world, camera);
        return progress && progress->state != State::Done && progress->state != State::Unsupported;
    });
    // clang-format on
    return !traces && renderer.getStats().lightProbeRays == 0 && fixture.engine().isFrameComplete();
}

void FeatureViews3D::compare(const std::string& name, const Support& support, const Reduced& reduced, std::vector<std::string>& disagreements) {
    if (support.state == Support::State::Supported) {
        const auto found = std::ranges::find(reduced, name, &Reduced::value_type::first);
        if (found != reduced.end()) {
            disagreements.push_back(std::format("The capabilities support \"{}\", and a view drew it with less: {}", name, found->second));
        }

        return;
    }

    if (std::ranges::find(reduced, support.reason, &Reduced::value_type::second) == reduced.end()) {
        disagreements.push_back(std::format("The capabilities give \"{}\" as \"{}\", and no view drew anything with less for its reason: {}", name, core::EnumNames<Support::State>::name(support.state), support.reason));
    }
}

// A floor in a volumetric fog under a surface of each kind that some device draws with less: a blended one, a transmissive one that focuses caustics, one with a stencil and one with an outline.
void FeatureViews3D::addSurfaces() {
    using graphics3d::Material3D;
    graphics::Device& device = fixture.engine().getGraphics();
    const graphics3d::Mesh3D box = graphics3d::Mesh3D::create(device, graphics3d::Primitives3D::box({}), {.shadowVolume = true});
    // clang-format off
    const auto add = [this, &box](math::Vec3 position, math::Vec3 scale, const Material3D::Options& options) {
        return world->add({.mesh = box, .materials = {Material3D::create(options)}, .transform = math::Mat4::compose(position, math::Quat::identity(), scale)});
    };
    // clang-format on
    static_cast<void>(add({0.0F, -1.5F, 0.0F}, {6.0F, 0.2F, 6.0F}, {}));
    static_cast<void>(add({-1.0F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}, {.baseColor = {1.0F, 0.0F, 0.0F, 0.5F}, .alphaMode = Material3D::AlphaMode::Blend}));
    static_cast<void>(add({0.0F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}, {.transmission = 1.0F, .refraction = Material3D::Refraction::Sphere, .thickness = 0.5F, .caustics = true}));
    static_cast<void>(add({1.0F, 0.0F, 0.0F}, {0.5F, 0.5F, 0.5F}, {.stencil = Material3D::Stencil{.front = {.pass = gpu::Device::StencilOperation::Replace}, .reference = 1}}));
    static_cast<void>(world->add({.mesh = box, .materials = {Material3D::create()}, .transform = math::Mat4::compose({0.0F, 1.0F, 0.0F}, math::Quat::identity(), {0.5F, 0.5F, 0.5F}), .outline = graphics3d::RenderWorld3D::Outline{}}));
    world->setFog(lighting3d::Fog3D::create({.scattering = 1.0F, .volumetric = true}));
    static_cast<void>(world->addFogVolume({.position = {0.0F, 0.0F, -1.0F}, .scattering = 1.0F}));
    world->setEnvironment(lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Color, .resolution = 16}));
    static_cast<void>(world->addReflectionProbe({.resolution = 16}));
    static_cast<void>(world->addLightProbeGrid({.counts = {2, 2, 2}, .resolution = 8, .probesPerFrame = 8, .bounces = 1}));
    static_cast<void>(world->addLightProbeGrid({.counts = {2, 2, 2}, .resolution = 8, .update = lighting3d::LightProbeGrid3D::Update::Live, .probesPerFrame = 8, .bounces = 1}));
}

// Three lights from above, whose shadows a map, the moments of a variance filter and stencil volumes keep.
void FeatureViews3D::addLights() {
    using lighting3d::Light3D;
    static_cast<void>(world->addLight({.type = Light3D::Type::Directional, .castsShadows = true}));
    static_cast<void>(world->addLight({.type = Light3D::Type::Spot, .position = {0.0F, 4.0F, 0.0F}, .castsShadows = true, .shadowFilter = Light3D::ShadowFilter::Vsm}));
    static_cast<void>(world->addLight({.type = Light3D::Type::Spot, .position = {1.0F, 4.0F, 0.0F}, .castsShadows = true, .shadowMethod = Light3D::ShadowMethod::Volume}));
}

// A camera for the features, one that traces its paths, one under clouds with a body, one for the effects of the screen and the lens, and one for each antialiasing.
void FeatureViews3D::addCameras() {
    graphics3d::Camera3D camera;
    camera.position = {0.0F, 0.0F, 6.0F};
    graphics3d::Camera3D features = camera;
    features.transparency = graphics3d::Camera3D::Transparency::Weighted;
    features.autoExposure = graphics3d::Camera3D::AutoExposure{};
    features.variableRateShading = true;
    cameras.push_back(features);

    if (hasTracedCamera()) {
        graphics3d::Camera3D traced = camera;
        traced.pathTracing = graphics3d::PathTracing3D{.samples = kPathSamples};
        cameras.push_back(traced);
    }

    graphics3d::Camera3D clouded = camera;
    clouded.clear = graphics3d::Camera3D::Clear::Environment;
    clouded.environment = lighting3d::Environment3D::create({.sky = lighting3d::Environment3D::Sky::Atmosphere, .clouds = {lighting3d::Environment3D::CloudLayer{.thickness = 500.0F}}, .resolution = 16});
    cameras.push_back(clouded);

    graphics3d::Camera3D effects = camera;
    for (const graphics3d::Capabilities3D::Entry& entry : capabilities.effects) {
        effects.effects.push_back(entry.name);
    }

    for (const graphics3d::Capabilities3D::Entry& entry : capabilities.postEffects) {
        effects.post.effects.push_back({.name = entry.name});
    }

    cameras.push_back(effects);
    for (const graphics3d::Capabilities3D::Entry& entry : capabilities.antialiasings) {
        graphics3d::Camera3D smoothed = camera;
        smoothed.antialiasing = entry.name;
        cameras.push_back(smoothed);
    }

    anchor = std::make_shared<graphics3d::Anchor3D>(cameras.front(), math::Vec3{0.0F, 0.0F, 0.0F}, graphics3d::Anchor3D::Options{.occlusion = graphics3d::Anchor3D::Occlusion::Fade});
    fixture.engine().getService<graphics3d::Renderer3D>().addAnchor(anchor);
}

bool FeatureViews3D::hasTracedCamera() const {
    if (tracing == Tracing::Everywhere) {
        return true;
    }

    const auto paths = std::ranges::find(capabilities.features, graphics3d::Degradation3D::Kind::PathTracing, &graphics3d::Capabilities3D::Feature::kind);
    return paths != capabilities.features.end() && paths->support.state != Support::State::Supported;
}

void FeatureViews3D::addSplats() {
    graphics3d::SplatData3D data;
    data.positions = {{0.0F, 0.0F, 1.0F}};
    data.rotations = {math::Quat::identity()};
    data.scales = {{0.1F, 0.1F, 0.1F}};
    data.opacities = {1.0F};
    data.harmonics = {{1.0F, 1.0F, 1.0F}};
    const graphics3d::Splats3D cloud = graphics3d::Splats3D::create(fixture.engine().getGraphics(), data);
    world->setSplats(world->add({.mesh = cloud.getMesh(), .materials = {cloud.getMaterial()}}), cloud);
}

void FeatureViews3D::render(core::Engine& engine) const {
    static_cast<void>(world->requestSceneDepth());
    engine.getFrameComposer().beginCapture(target);
    for (const graphics3d::Camera3D& camera : cameras) {
        engine.getService<graphics3d::Renderer3D>().render(world, camera);
    }

    engine.getFrameComposer().endCapture();
}

} // namespace haylen::test
