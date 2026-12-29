#include "3d/graphics/ProbeFaces3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>

#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/LightsBlock3D.hpp"
#include "3d/graphics/SkySight3D.hpp"
#include "3d/graphics/ViewSight3D.hpp"
#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Fog3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// A view of a group camera reflects what the draws of its leader reflect. The environments that no draw of the frame lists leave the view, and the others take their bakes of the frame, which a device that bakes no environments leaves empty, so their draws reflect the environment of the view.
void ProbeFaces3D::prepareReflectionEnvironments(ViewState3D& view) {
    const ViewState3D& leader = shared.views[view.leader];
    if (&leader != &view) {
        for (ViewState3D::ReflectionEnvironment& reflection : view.reflectionEnvironments) {
            reflection.listed = false;
        }

        for (const ViewState3D::ReflectionEnvironment& reflection : leader.reflectionEnvironments) {
            if (reflection.listed) {
                ViewState3D::takeReflectionEnvironment(view, reflection.environment);
            }
        }
    }

    std::erase_if(view.reflectionEnvironments, [](const ViewState3D::ReflectionEnvironment& reflection) { return !reflection.listed; });
    for (ViewState3D::ReflectionEnvironment& reflection : view.reflectionEnvironments) {
        reflection.bake = environments.request(reflection.environment, SkySight3D::find(*view.world, reflection.environment.getOptions(), ViewState3D::getSkyEye(view)), shared.frame);
        reflection.awaited = !reflection.bake && environments.isCompiling(reflection.environment);
        view.digest = ViewState3D::fold(view.digest, reflection.bake ? reflection.bake->revision : 0U);
    }
}

// Each environment that a view reflects takes the lights block of the view with the reflection intensity, the mip levels and the turn of its own sky, which no reflection probe covers, while the ambient light stays that of the view, and the block goes with the upload when it changed. Returns whether every block stayed as it was.
bool ProbeFaces3D::writeReflectionEnvironments(ViewState3D& view) {
    bool kept = true;
    for (ViewState3D::ReflectionEnvironment& reflection : view.reflectionEnvironments) {
        if (!reflection.bake) {
            continue;
        }

        reflection.lights = view.lights;
        reflection.lights.environment[0] = reflection.bake->reflectionIntensity;
        reflection.lights.environment[1] = static_cast<float>(reflection.bake->levels - 1);
        reflection.lights.environment[3] = 0.0F;
        const lighting3d::Environment3D::Options& options = reflection.environment.getOptions();
        reflection.lights.environmentTurn = ViewState3D::getSkyTurn(options.sky == lighting3d::Environment3D::Sky::Atmosphere ? math::Quat::identity() : options.rotation);
        if (reflection.written == reflection.lights) {
            continue;
        }

        if (!reflection.buffer.isValid()) {
            reflection.buffer = shared.device.createBuffer(sizeof(LightsBlock3D), {.usage = {.uniform = true}, .update = gpu::Device::BufferUpdate::Dynamic, .label = "haylen-lights3d-reflection", .announcesLoss = false});
        }

        shared.device.writeBuffer(reflection.buffer, 0, std::as_bytes(std::span(&reflection.lights, 1)));
        reflection.written = reflection.lights;
        shared.stats.uploadedBytes += sizeof(LightsBlock3D);
        kept = false;
    }

    return kept;
}

// A probe or a grid that cannot draw ends with the sentence that says why, and the others go on.
void ProbeFaces3D::drawProbes(graphics::FrameSource& source, bool whole) {
    // clang-format off
    const auto drawFaces = [&](auto& owner, const auto&... options) {
        try {
            for (const ProbeFace3D& face : owner.takeFaces(whole, options...)) {
                drawProbeFace(face, source);
            }
        } catch (const std::invalid_argument& error) {
            owner.fail(error.what());
        }
    };
    // clang-format on
    drawFaces(reflectionProbes, std::min(shared.quality.reflectionProbes.facesPerFrame, shared.adaptation.facesPerFrame));
    drawFaces(lightProbeGrids);
}

// A face of a capture draws as the face of a sky does, from the place where the capture started, so a probe that moves meanwhile shows one place in all its faces.
void ProbeFaces3D::drawProbeFace(const ProbeFace3D& face, graphics::FrameSource& source) {
    Camera3D placed;
    placed.position = (face.place - face.world->getOrigin()).toVec3();
    placed.nearPlane = face.nearPlane;
    placed.farPlane = face.farPlane;
    placed.layers = face.layers;
    placed.clear = face.world->getEnvironment() ? Camera3D::Clear::Environment : Camera3D::Clear::Color;
    placed.clearColor = face.clearColor;

    const Camera3D camera = ViewState3D::makeSkyCamera(placed, face.slot.index % ProbeFace3D::kFaces);
    const math::Vec2 size = face.target.getSize();
    const auto [format, samples] = cameraChecks.checkCamera(camera);
    const ViewSight3D sight{.camera = &camera, .position = camera.position, .width = face.target.getWidth(), .height = face.target.getHeight(), .viewMatrix = camera.getViewMatrix(), .projection = camera.getProjectionMatrix(size, shared.depth.depthRange, shared.depth.reversedDepth), .area = {0.0F, 0.0F, size.x, size.y}, .feedsWorld = true, .probeFace = face.slot};
    shared.captureInto(face.target, math::Color::transparent(), [&] { shared.composer.addEntry(source, viewPlanner.addView(face.world, sight, sight.area, samples, format), 0); });
    ++(face.slot.owner == ProbeFace3D::Slot::Owner::ReflectionProbe ? shared.stats.reflectionProbeFaces : shared.stats.lightProbeFaces);
}

// An environment whose first bake still works out its light, or whose bake follows a sky that moves, moves by itself.
bool ProbeFaces3D::foldSurroundings(std::uint64_t& digest, const RenderWorld3D& world, math::Vec3 eye) {
    digest = ViewState3D::fold(digest, shared.qualityVersion);
    bool moves = false;
    if (const std::optional<lighting3d::Environment3D>& environment = world.getEnvironment()) {
        const std::optional<EnvironmentBaker3D::Bake> bake = environments.request(*environment, SkySight3D::find(world, environment->getOptions(), eye, world.getEnvironmentRotation()), shared.frame);
        digest = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(digest, environment->getId()), environment->getVersion()), bake ? bake->revision : 0U);
        digest = ViewState3D::fold(digest, bake && bake->ambient ? 1U : 0U);
        const bool settles = bake ? !bake->ambient || bake->follows || bake->pending : EnvironmentBaker3D::canBake(shared.device.getGpu().getCapabilities());
        moves = settles || (CloudLayers3D::isMoving(environment->getOptions()) && world.getTimeScale() > 0.0F);
        if (bake) {
            digest = ViewState3D::fold(digest, std::bit_cast<std::uint32_t>(bake->light));
            for (const std::array<float, 4>& harmonic : bake->irradiance) {
                for (const float value : harmonic) {
                    digest = ViewState3D::fold(digest, std::bit_cast<std::uint32_t>(value));
                }
            }
        }

        for (const float value : {world.getEnvironmentRotation().x, world.getEnvironmentRotation().y, world.getEnvironmentRotation().z, world.getEnvironmentRotation().w}) {
            digest = ViewState3D::fold(digest, std::bit_cast<std::uint32_t>(value));
        }
    }

    if (const std::optional<lighting3d::Fog3D>& fog = world.getFog()) {
        digest = ViewState3D::fold(ViewState3D::fold(digest, fog->getId()), fog->getVersion());
    }

    digest = ViewState3D::fold(digest, world.getFogVolumesVersion());
    moves = moves || std::ranges::any_of(world.getFogVolumes(), [](const RenderWorld3D::FogVolume& held) { return held.volume.visible && held.volume.isMoving(); });

    for (const auto& [name, entry] : extensions.getPasses()) {
        if (entry->isConnected() && !entry->isBlocked()) {
            digest = ViewState3D::fold(ViewState3D::fold(digest, entry->value.material.getId()), entry->value.material.getVersion());
        }
    }

    return moves;
}

// The sky counts as the captures of a grid see it, so a world whose grid rests keeps no bake for another height. What moves by itself takes another digest in every frame, so the captures go on while it does. The pictures of the lights and the decals may change without their world too.
void ProbeFaces3D::followCapturedWorlds() {
    for (const WorldBuffer3D& buffer : shared.buffers) {
        const std::shared_ptr<RenderWorld3D> world = buffer.drawn ? buffer.world.lock() : nullptr;
        const std::optional<math::Vec3> eye = world ? lightProbeGrids.findCapturedLive(*world) : std::nullopt;
        if (!eye) {
            continue;
        }

        std::uint64_t surroundings = 0;
        if (foldSurroundings(surroundings, *world, *eye)) {
            surroundings = ViewState3D::fold(surroundings, shared.frame);
        }

        stillness.foldCaustics(surroundings, *world);
        for (const lighting3d::Light3D& light : world->getLights()) {
            shared.foldTexture(surroundings, light.cookie);
        }

        for (const RenderWorld3D::Decal& decal : world->getDecals()) {
            for (const graphics::Texture* texture : {&decal.options.baseColorTexture, &decal.options.normalTexture, &decal.options.ormTexture, &decal.options.emissiveTexture}) {
                shared.foldTexture(surroundings, *texture);
            }
        }

        // clang-format off
        lightProbeGrids.followChanges(*world, surroundings, [this, &world](const Material3D& material) {
            std::uint64_t digest = 0;
            static_cast<void>(stillness.foldMaterial(digest, material));
            return DrawItem3D::readsTime(material) ? ViewState3D::fold(digest, std::bit_cast<std::uint64_t>(world->getTime())) : digest;
        });
        // clang-format on
    }
}

} // namespace haylen::graphics3d
