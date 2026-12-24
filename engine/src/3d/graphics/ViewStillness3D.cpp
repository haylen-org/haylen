#include "3d/graphics/ViewStillness3D.hpp"

#include <algorithm>
#include <bit>
#include <memory>
#include <optional>
#include <utility>

#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/SkyShader3D.hpp"
#include "3d/graphics/Substitutes3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Plane3D.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

// A surface folds its mesh and its material into the digest of the view by their numbers and versions, with every texture that the material reads, and tells whether one of them streams.
bool ViewStillness3D::foldSurface(std::uint64_t& digest, const Mesh3D& mesh, const Material3D& material) const {
    digest = ViewState3D::fold(ViewState3D::fold(digest, mesh.getId()), mesh.getVersion());
    return foldMaterial(digest, material);
}

bool ViewStillness3D::foldMaterial(std::uint64_t& digest, const Material3D& material) const {
    digest = ViewState3D::fold(ViewState3D::fold(digest, material.getId()), material.getVersion());
    const Material3D::Options& options = material.getOptions();
    if (options.shader.isValid()) {
        digest = shared.parameters.digestScene(options.shader, ViewState3D::fold(digest, options.shader.getVersion()));
        bool streams = false;
        for (const graphics::Shader::TextureSlot& slot : options.shader.getTextures()) {
            streams = shared.foldTexture(digest, material.getTexture(slot.name)) || streams;
        }

        return streams;
    }

    bool streams = false;
    for (const graphics::Texture* texture : {&options.baseColorTexture, &options.metallicRoughnessTexture, &options.normalTexture, &options.occlusionTexture, &options.emissiveTexture, &options.matcapTexture, &options.mapTexture}) {
        streams = shared.foldTexture(digest, *texture) || streams;
    }

    return streams;
}

// The background image, the environment and the effects belong to the camera of each view, so the views of a group fold their own.
void ViewStillness3D::foldCamera(ViewState3D& view) const {
    shared.foldTexture(view.digest, view.camera.background.image);
    shared.foldTexture(view.digest, view.camera.background.depth);
    shared.device.requestLevels(view.camera.background.image);
    shared.device.requestLevels(view.camera.background.depth);
    view.digest = ViewState3D::fold(view.digest, view.environment ? view.environment->revision : 0U);
    if (view.camera.clear == Camera3D::Clear::Environment && view.environment) {
        view.digest = ViewState3D::fold(view.digest, ViewState3D::getEnvironment(view)->getVersion());
    }

    // Clouds in the wind move behind a camera that holds still, and so does their shadow, but not in a capture, whose sky stays at its moment.
    if (view.environment && !view.sight.captured && CloudLayers3D::isMoving(ViewState3D::getEnvironment(view)->getOptions())) {
        view.readsTime = true;
    }

    // A sky that a shader moves by the time moves behind a camera that holds still too, and so does its light where the environment asks for it.
    if (view.environment && ViewState3D::getEnvironment(view)->getOptions().sky == lighting3d::Environment3D::Sky::Shader) {
        const lighting3d::Environment3D::Options& options = ViewState3D::getEnvironment(view)->getOptions();
        const bool showsTime = ViewState3D::showsSkyShader(view) && !skyLights.holdsSkyTime(view);
        view.digest = ViewState3D::fold(ViewState3D::fold(view.digest, options.shader.getVersion()), view.sharpSky ? 1U : 0U);
        view.readsTime = view.readsTime || (SkyShader3D::readsTime(options.shader) && (showsTime || (options.lightInterval > 0.0F && !view.sight.captured)));
    }

    if (const std::optional<math::Quat> rotation = ViewState3D::getSkyRotation(view)) {
        for (const float value : {rotation->x, rotation->y, rotation->z, rotation->w}) {
            view.digest = ViewState3D::fold(view.digest, std::bit_cast<std::uint32_t>(value));
        }
    }

    const Camera3D& sight = ViewState3D::getSightCamera(view);
    view.digest = ViewState3D::fold(view.digest, static_cast<std::uint64_t>(sight.clipMode));
    for (const math::Plane3D& plane : sight.clipPlanes) {
        for (const float value : {plane.normal.x, plane.normal.y, plane.normal.z, plane.distance}) {
            view.digest = ViewState3D::fold(view.digest, std::bit_cast<std::uint32_t>(value));
        }
    }

    for (const std::shared_ptr<ViewEffect3D>& effect : view.effects) {
        view.digest = ViewState3D::fold(view.digest, std::hash<const ViewEffect3D*>{}(effect.get()));
    }

    for (const RenderWorld3D::Part::Effect& effect : view.partEffects) {
        view.digest = ViewState3D::fold(ViewState3D::fold(view.digest, std::hash<const PostEffect3D*>{}(effect.value.get())), effect.revision);
    }
}

void ViewStillness3D::foldCaustics(std::uint64_t& digest, const RenderWorld3D& world) const {
    const std::optional<RenderWorld3D::Caustics>& caustics = world.getCaustics();
    if (!caustics) {
        return;
    }

    shared.foldTexture(digest, caustics->picture);
    for (const float value : {caustics->scale, caustics->area, caustics->offset.x, caustics->offset.y, caustics->level, caustics->start, caustics->focus}) {
        digest = ViewState3D::fold(digest, std::bit_cast<std::uint32_t>(value));
    }
}

std::uint64_t ViewStillness3D::followMotion(const ViewState3D& view, const DrawItem3D& draw, const Mesh3D& mesh, const Material3D& material, std::uint64_t bits) {
    if (std::ranges::find(followedMeshes, mesh) == followedMeshes.end()) {
        followedMeshes.push_back(mesh);
    }

    if (!mesh.hasMotion() || view.world->getInstances().batches[draw.place].written) {
        return 0;
    }

    // The substitutes of a debug view draw only where the depth of the G-buffer is their own to the bit, so both take the same variant.
    if (Substitutes3D::draws(view.debugView)) {
        return 0;
    }

    const graphics::Shader& shader = variants.getSurfaceShader(material);
    const std::uint64_t moving = bits | SurfaceBits3D::kMorphBit;
    if (!variants.hasVariant(shader, moving & ~(SurfaceBits3D::kLayoutBits | SurfaceBits3D::kContourNormalsBit), SurfaceVariants3D::Pass::Surfaces)) {
        return 0;
    }

    const gpu::Device::Pipeline pipeline = pipelines.getSurfacePipeline(shader, moving, mesh, view, false, false, RenderState3D::of(material.getOptions()));
    return shared.device.getGpu().getPipelineState(pipeline) == gpu::Device::PipelineState::Compiling ? 0U : std::uint64_t{SurfaceBits3D::kMorphBit};
}

// The updates of the next frame note the motion of the meshes that a view followed in this one, and every other mesh stops.
void ViewStillness3D::endMotion() noexcept {
    for (const Mesh3D& mesh : followedBefore) {
        mesh.followMotion(false);
    }

    for (const Mesh3D& mesh : followedMeshes) {
        mesh.followMotion(true);
    }

    std::swap(followedBefore, followedMeshes);
    followedMeshes.clear();
}

} // namespace haylen::graphics3d
