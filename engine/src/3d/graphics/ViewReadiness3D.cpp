#include "3d/graphics/ViewReadiness3D.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <string>

#include "3d/graphics/CameraPrograms3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/WorldEffects3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/graphics/Shader.hpp"

namespace haylen::graphics3d {

void ViewReadiness3D::forgetReady() {
    readyPrograms.clear();
}

bool ViewReadiness3D::preparesWhole(const PreparationJob& job) noexcept {
    return job.arrival != 0 && !job.whole && job.traits != job.expected;
}

void ViewReadiness3D::keepReady(const PreparationJob& job, const ViewState3D& view) {
    WorldBuffer3D* const buffer = worldRecords.findBuffer(job.source);
    if (buffer != nullptr) {
        buffer->sights.insert(view.cameraKey);
        buffer->sights.insert(view.lightsKey);
    }

    const RenderWorld3D::Instances instances = job.world->getInstances();
    const std::uint64_t drawn = ViewState3D::fold(view.cameraKey, job.traits);
    std::optional<std::uint32_t> before;
    std::uint64_t signature = 0;
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        const std::uint64_t taken = followSignature(instances, place, before, signature);
        const bool repeats = before && taken == signature;
        before = place;
        signature = taken;
        if (repeats) {
            continue;
        }

        readyPrograms.insert(ViewState3D::fold(drawn, signature));
        if (buffer != nullptr) {
            buffer->programs.insert(ViewState3D::fold(view.cameraKey, signature));
        }
    }
}

// A view draws through the programs of its camera at once while it shows nothing yet, on a device that compiles every pipeline as it is made, and once those programs are ready. A camera whose effects left with their plugin holds nothing.
bool ViewReadiness3D::holdsCamera(ViewState3D& view, const std::shared_ptr<RenderWorld3D>& world, const Camera3D& camera, bool shows) {
    const std::uint64_t key = CameraPrograms3D::getKey(camera, shared.quality.samples.value_or(0));
    const bool changes = shows && shared.pipelineWaits.hasWaited() && view.shownWorld.lock() == world && key != view.cameraKey;
    const WorldBuffer3D* const buffer = changes ? worldRecords.findBuffer(world) : nullptr;
    if (buffer != nullptr && !buffer->sights.contains(key)) {
        view.heldCamera = camera;
        CameraPrograms3D::keep(view.heldCamera, view.camera);
        if (drawsCamera(view.heldCamera)) {
            view.comingCamera = key;
            return true;
        }
    }

    view.shownWorld = world;
    view.cameraKey = key;
    view.comingCamera = 0;
    return false;
}

bool ViewReadiness3D::drawsCamera(const Camera3D& camera) {
    try {
        static_cast<void>(cameraChecks.checkCamera(camera));
        return true;
    } catch (const std::invalid_argument&) {
        return false;
    }
}

// The first light of a view with a shadow, the first fog, decal or probe that it sees, or the last one that leaves, gives its surfaces other programs. The view draws without what comes and keeps the programs of what left until the others are ready.
void ViewReadiness3D::holdLights(ViewState3D& view, std::size_t taken) const {
    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    ViewState3D::LightTraits traits;
    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!ViewState3D::throwsShadows(view, light)) {
            continue;
        }

        const bool maps = light.shadowMethod == lighting3d::Light3D::ShadowMethod::Map;
        const bool draws = maps && shared.deviceSupport.getShadowFormat().has_value();
        traits.maps = traits.maps || draws;
        traits.lamps = traits.lamps || (draws && light.isPositional());
        traits.screen = traits.screen || (!maps && shared.deviceSupport.getScreenStencilFormat().has_value());
    }

    traits.effects = WorldEffects3D::reachView(view, taken);
    std::uint64_t key = view.cameraKey;
    for (const bool trait : {traits.maps, traits.lamps, traits.screen, traits.effects}) {
        key = ViewState3D::fold(key, trait ? 1U : 0U);
    }

    const bool waits = view.shows && shared.pipelineWaits.hasWaited() && key != view.lightsKey && !shared.buffers[view.buffer].sights.contains(key);
    view.comingLights = waits && view.comingCamera == 0 ? key : 0;
    if (!waits) {
        view.lightsKey = key;
        view.lightTraits = traits;
        view.keptTraits = {};
        view.leavesEffectsOut = false;
        return;
    }

    view.keptTraits = {.maps = view.lightTraits.maps && !traits.maps, .lamps = view.lightTraits.lamps && !traits.lamps, .screen = view.lightTraits.screen && !traits.screen, .effects = view.lightTraits.effects && !traits.effects};
    view.leavesEffectsOut = traits.effects && !view.lightTraits.effects;
    if (view.leavesEffectsOut) {
        WorldEffects3D::leaveOut(view);
    }
}

bool ViewReadiness3D::isReady(const WorldBuffer3D& buffer, std::size_t index, std::uint64_t signature) const {
    // clang-format off
    return std::ranges::all_of(std::span(shared.views).first(shared.viewCount), [&](const ViewState3D& view) {
        const bool draws = view.buffer == index && view.shows;
        return !draws || buffer.programs.contains(ViewState3D::fold(view.cameraKey, signature)) || readyPrograms.contains(ViewState3D::fold(ViewState3D::fold(view.cameraKey, view.traitsDigest), signature));
    });
    // clang-format on
}

void ViewReadiness3D::showArrivals(RenderWorld3D& world, std::span<const WorldBuffer3D::Arrival> arrivals, std::span<const WorldBuffer3D::Arrival> waiting) {
    for (const WorldBuffer3D::Arrival& arrival : arrivals) {
        const bool redressed = std::ranges::find(world.getRedressed(), arrival.instance) != world.getRedressed().end();
        const bool waits = redressed || std::ranges::find(waiting, arrival.instance, &WorldBuffer3D::Arrival::instance) != waiting.end();
        if (world.contains(arrival.instance) && !waits) {
            world.setAwaitsPipelines(arrival.instance, false);
        }
    }
}

std::uint64_t ViewReadiness3D::getSignature(const RenderWorld3D::Instances& instances, std::uint32_t place) {
    std::uint64_t signature = DrawItem3D::getInstanceTraits(instances, place);
    for (const Material3D& material : instances.materials[place]) {
        signature = ViewState3D::fold(signature, getSignature(instances.meshes[place], material));
    }

    return signature;
}

std::uint64_t ViewReadiness3D::followSignature(const RenderWorld3D::Instances& instances, std::uint32_t place, std::optional<std::uint32_t> before, std::uint64_t signature) {
    const bool sameMesh = before && instances.meshes[*before] == instances.meshes[place];
    const bool same = sameMesh && instances.materials[*before] == instances.materials[place] && DrawItem3D::getInstanceTraits(instances, *before) == DrawItem3D::getInstanceTraits(instances, place);
    return same ? signature : getSignature(instances, place);
}

std::uint64_t ViewReadiness3D::getSignature(const Mesh3D& mesh, const Material3D& material) {
    const Material3D::Options& options = material.getOptions();
    core::Fnv1a<std::uint64_t> signature(getMaterialKey(material));
    signature.mix(SurfaceVariants3D::getPipelineBits(mesh, material, true, Material3D::isTransmissive(options)));
    signature.mix(std::uint64_t{ShadowPlanner3D::getCasterBits(mesh, material, true, false)});
    signature.mix(std::uint64_t{ShadowPlanner3D::getCasterBits(mesh, material, true, true)});
    signature.mix(material.hasContour() && mesh.getContourNormals().isValid() ? std::uint64_t{1} : std::uint64_t{0});

    const Material3D* const cap = material.findClipCap();
    if (cap != nullptr && cap != &material) {
        signature.mix(getSignature(mesh, *cap));
    }

    return signature.getValue();
}

std::uint64_t ViewReadiness3D::getMaterialKey(const Material3D& material) {
    const Material3D::Options& options = material.getOptions();
    const graphics::Shader& shader = variants.getSurfaceShader(material);
    core::Fnv1a<std::uint64_t> key(pipelines.getStateKey(0, RenderState3D::of(options)));
    key.mix(shader.getName());
    for (const std::uint64_t part : {static_cast<std::uint64_t>(shader.getVersion()), static_cast<std::uint64_t>(options.alphaMode), static_cast<std::uint64_t>(options.model), static_cast<std::uint64_t>(options.shadowFaces), static_cast<std::uint64_t>(options.projection), static_cast<std::uint64_t>(planner.getCast(material))}) {
        key.mix(part);
    }

    const Material3D* const cap = material.findClipCap();
    for (const bool trait : {options.doubleSided, options.singlePass, options.reactive, options.overlay, ViewState3D::isUntoned(material), DrawItem3D::isSoft(material), DrawItem3D::writesDepth(options), DrawItem3D::focusesCaustics(material), material.hasCaster(), material.hasContour(), material.hasWireframe(), material.drawsSurface(), material.hasExtensions(), material.hasExtendedAlpha(), material.getShells() > 0, !options.clipPlanes.empty(), options.clipShadows, cap != nullptr}) {
        key.mix(trait ? std::uint64_t{1} : std::uint64_t{0});
    }

    // The textures and the layers reach the programs only on a mesh that has the attributes for them.
    const bool stretched = options.anisotropy > 0.0F || options.model == Material3D::Model::Hair;
    for (const bool trait : {options.baseColorTexture.isValid(), options.normalTexture.isValid(), options.mapTexture.isValid(), material.hasSurfaceTextures(), material.isDisplaced(), options.flakes > 0.0F, stretched, Material3D::isTransmissive(options), Material3D::isDisplay(options)}) {
        key.mix(trait ? std::uint64_t{1} : std::uint64_t{0});
    }

    // The sky that a material reflects bakes through programs of its kind.
    key.mix(options.reflectionEnvironment ? static_cast<std::uint64_t>(options.reflectionEnvironment->getOptions().sky) + 1 : std::uint64_t{0});

    // The passes of the views pick the surfaces that they draw by these names.
    for (const std::string& tag : options.tags) {
        key.mix(tag);
    }

    if (cap != nullptr && cap != &material) {
        key.mix(getMaterialKey(*cap));
    }

    return key.getValue();
}

SurfaceTraits3D ViewReadiness3D::getSurfaceTraits(const ViewState3D& view) noexcept {
    return {
        .weighted = view.weightedDraws > 0,
        .blended = view.blendedDraws > 0,
        .untoned = view.untonedDraws > 0,
        .stencil = view.stencilDepth,
        .transmissive = view.transmissiveDraws > 0,
        .soft = view.softDraws > 0,
        .splats = view.splatDraws > 0,
        .surfaces = ViewState3D::drawsGBuffer(view),
        .effects = view.lightTraits.effects,
    };
}

// A view waits for its own draws and for the shadows that it reads, whichever view draws them, and never for the draws of another view.
bool ViewReadiness3D::isWaiting(const ViewState3D& view, std::size_t before) const noexcept {
    const bool shadowsWait = shadowMaps.getLocalShadowsWait() || (shadowMaps.getCascadesWait() && shadowMaps.getShadowsHeld() == view.leader + 1);
    return shadowsWait || shared.pipelineWaits.getCount() > before;
}

// The sky of a view is on its way while its shader compiles, and its ambient light until the GPU handed it back after the bake, also after a change of the sky, whose old light the views of the app show meanwhile.
bool ViewReadiness3D::awaitsLight(const ViewState3D& view) noexcept {
    return view.awaitsSky || (view.environment && (!view.environment->ambient || view.environment->changes));
}

} // namespace haylen::graphics3d
