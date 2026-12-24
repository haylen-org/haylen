#include "3d/graphics/ScreenShadowDrawer3D.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <span>

#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/DrawItem3D.hpp"
#include "3d/graphics/LightRecord3D.hpp"
#include "3d/graphics/ScreenShadows3D.hpp"
#include "3d/graphics/ViewLights3D.hpp"
#include "haylen/3d/graphics/ClipPlanes3D.hpp"
#include "haylen/3d/graphics/Degradation3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/ViewEffect3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Sphere3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The first three directional, spot and point lights that the view takes in its order and that ask for contact shadows take the green, blue and alpha channels of the occlusion image in turn, where the effects of the view write them, and the fourth extra of each holds its channel.
void ScreenShadowDrawer3D::assignContactShadows(ViewState3D& view, std::size_t taken) const {
    view.contactCount = 0;
    view.screenShadowsCut = 0;
    const bool written = (static_cast<std::uint8_t>(view.outputs.occlusion) & static_cast<std::uint8_t>(gpu::Device::ColorMask::Green)) != 0;
    if (!written) {
        return;
    }

    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!light.contactShadows || !light.canCastShadows()) {
            continue;
        }

        if (view.contactCount == view.contactLights.size()) {
            ++view.screenShadowsCut;
            continue;
        }

        const int channel = static_cast<int>(view.contactCount) + 1;
        view.lightRecords[index].extra[3] += static_cast<float>(channel);
        view.contactLights[view.contactCount] = {
            .direction = ViewLights3D::turnIntoView(view.viewMatrix, light.direction, 0.0F),
            .position = ViewLights3D::turnIntoView(view.viewMatrix, light.position, 1.0F),
            .positional = light.type != lighting3d::Light3D::Type::Directional,
            .range = light.range,
            .channel = channel,
        };
        ++view.contactCount;
    }
}

// The directional, spot and point lights that cast their shadows as volumes or onto a plane take the channels of the occlusion image that contact shadows leave, in the order of the view, or share the channel of their own contact shadows, so the first three lights of the view that take a channel cast them. The fourth extra of each holds its channel.
void ScreenShadowDrawer3D::assignScreenShadows(ViewState3D& view, std::size_t taken) const {
    view.screenShadowCount = 0;
    view.screenShadowsRefused = 0;
    if (view.comingLights != 0 && !view.lightTraits.screen) {
        return;
    }

    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    std::size_t channels = view.contactCount;
    for (std::size_t index = 0; index < taken; ++index) {
        const lighting3d::Light3D& light = lights[view.lightCandidates[index].place];
        if (!light.castsShadows || !light.canCastShadows() || light.shadowMethod == lighting3d::Light3D::ShadowMethod::Map) {
            continue;
        }

        if (!shared.deviceSupport.getScreenStencilFormat()) {
            ++view.screenShadowsRefused;
            continue;
        }

        LightRecord3D& record = view.lightRecords[index];
        if (ViewLights3D::getChannel(record) == 0) {
            if (channels == view.screenShadows.size()) {
                ++view.screenShadowsCut;
                continue;
            }

            ++channels;
            record.extra[3] += static_cast<float>(channels);
        }

        view.screenShadows[view.screenShadowCount] = {.place = view.lightCandidates[index].place, .channel = ViewLights3D::getChannel(record)};
        ++view.screenShadowCount;
    }
}

// A view keeps the stencil image of the volumes and planar shadows of its lights while it has such lights, and a device without the image draws those lights without shadows.
void ScreenShadowDrawer3D::prepareScreenShadows(ViewState3D& view) {
    shared.degradations.add(Degradation3D::Kind::ScreenShadows, view.screenShadowsRefused, shared.deviceSupport.getReason(Degradation3D::Kind::ScreenShadows));
    shared.degradations.add(Degradation3D::Kind::ScreenShadowsCut, view.screenShadowsCut, "The contact shadows, the shadow volumes and the planar shadows of the lights of a 3D view share three channels of one image, so the lights past them cast none of these.");
    if (view.screenShadowCount == 0) {
        view.screenStencil.release();
        return;
    }

    view.screenStencil.prepare(shared.device, view.width, view.height, *shared.deviceSupport.getScreenStencilFormat(), ViewState3D::getViews(view));
}

// The channels of the volumes and planar shadows start at full light, which the contact shadows of the view already wrote where they ran, and each light marks its shadows in the stencil and lowers its channel there. The volumes test against the depth of the G-buffer, which the stencil image takes once. The first eye of a pair that draws both eyes in one pass marks and lowers the shadows of both eyes in passes of two views, each eye with its own matrices and plane.
void ScreenShadowDrawer3D::drawScreenShadows(ViewState3D& view) {
    if (view.screenShadowCount == 0) {
        return;
    }

    if (!screenShadowsShader) {
        screenShadowsShader = shared.shaders.get("screenshadows3d");
        screenShadowsShader->prepare(shared.device);
    }

    std::array<ViewEffect3D::Eye, gpu::Device::kMultiviewViews> eyes{};
    const ScreenShadows3D::Target target{
        .width = view.width,
        .height = view.height,
        .depth = view.surfaceDepths[view.depthIndex].get(),
        .farDepth = shared.depth.reversedDepth ? 0.0F : 1.0F,
        .eyes = shared.makeEyes(view, false, eyes),
        .occlusion = view.occlusion.get(),
    };
    const std::span<const ViewState3D::ScreenShadow> casting(view.screenShadows.data(), view.screenShadowCount);
    const bool contacts = (static_cast<std::uint8_t>(view.outputs.occlusion) & static_cast<std::uint8_t>(gpu::Device::ColorMask::Green)) != 0;
    if (!contacts) {
        std::uint8_t channels = 0;
        for (const ViewState3D::ScreenShadow& shadow : casting) {
            channels |= static_cast<std::uint8_t>(1U << static_cast<unsigned>(shadow.channel));
        }

        view.screenStencil.fill(shared.device, shared.composer, *screenShadowsShader, target, static_cast<gpu::Device::ColorMask>(channels));
        ++shared.stats.passes;
        ++shared.stats.drawCalls;
    }

    const std::span<const lighting3d::Light3D> lights = ViewState3D::getLights(view);
    const bool volumes = std::ranges::any_of(casting, [&](const ViewState3D::ScreenShadow& shadow) { return lights[shadow.place].shadowMethod == lighting3d::Light3D::ShadowMethod::Volume; });
    if (volumes) {
        view.screenStencil.copyDepth(shared.device, shared.composer, *screenShadowsShader, target);
        ++shared.stats.passes;
        ++shared.stats.drawCalls;
    }

    gpu::Device& gpu = shared.device.getGpu();
    const math::Rect2D pixels{0.0F, 0.0F, static_cast<float>(view.width), static_cast<float>(view.height)};
    for (const ViewState3D::ScreenShadow& shadow : casting) {
        const lighting3d::Light3D& light = lights[shadow.place];
        shared.composer.beginPass({.depthStencil = view.screenStencil.getMarkAttachment(), .label = "haylen-screenshadows3d-mark-pass", .views = ViewState3D::getViews(view)});
        ++shared.stats.passes;
        gpu.applyViewport(pixels);
        gpu.applyScissor(pixels);
        std::array<std::array<float, 4>, gpu::Device::kMultiviewViews> planes{};
        std::size_t planeCount = 0;
        if (light.shadowMethod == lighting3d::Light3D::ShadowMethod::Volume) {
            drawShadowVolumes(view, light);
        } else {
            drawPlanarCasters(view, light);
            for (const ViewEffect3D::Eye& eye : target.eyes) {
                const math::Vec3 normal = ViewLights3D::turnIntoView(eye.viewMatrix, light.shadowPlane.normal, 0.0F);
                const math::Vec3 point = ViewLights3D::turnIntoView(eye.viewMatrix, light.shadowPlane.normal * light.shadowPlane.distance, 1.0F);
                planes[planeCount] = {normal.x, normal.y, normal.z, -math::Vec3::dot(normal, point)};
                ++planeCount;
            }
        }

        shared.composer.endPass();
        const auto channel = static_cast<gpu::Device::ColorMask>(1U << static_cast<unsigned>(shadow.channel));
        view.screenStencil.apply(shared.device, shared.composer, *screenShadowsShader, target, channel, std::span(planes.data(), planeCount));
        ++shared.stats.passes;
        ++shared.stats.drawCalls;
    }
}

// Whether a surface of the instance casts its depth into the maps of the lights, unlike the blended ones, which let light through, and those that never cast.
bool ScreenShadowDrawer3D::castsDepth(const RenderWorld3D::Instances& instances, std::size_t place) const {
    // clang-format off
    return std::ranges::any_of(instances.meshes[place].getSubmeshes(0), [&](const MeshData3D::Submesh& submesh) {
        return planner.getCast(DrawItem3D::getMaterial(instances.materials[place], submesh.material)) == ShadowPlanner3D::Cast::Depth;
    });
    // clang-format on
}

// Every instance that casts shadows with a mesh that keeps a shadow volume draws its volume while a surface of it holds back the whole light, as an opaque or a masked one does, each copy of a batch with its own matrix, away from a directional light by its shadow distance and from a spot or point light by its range, which a spot or point light skips for an instance that lies past it. The first eye of a pair that draws both eyes in one pass draws each volume for both eyes through the matrix and the row of each eye.
void ScreenShadowDrawer3D::drawShadowVolumes(const ViewState3D& view, const lighting3d::Light3D& light) {
    gpu::Device& gpu = shared.device.getGpu();
    const bool positional = light.type != lighting3d::Light3D::Type::Directional;
    const math::Vec3 source = positional ? light.position : light.direction;
    const bool floats = shared.deviceSupport.getScreenStencilFormat() == gpu::Device::PixelFormat::Depth32FloatStencil8 && shared.deviceSupport.getDepthFormat() == gpu::Device::PixelFormat::Depth32Float;
    const std::array<float, 2> inset = ScreenShadows3D::getInset({
        .projection = view.projection,
        .height = view.height,
        .nearPlane = view.camera.nearPlane,
        .farPlane = view.camera.farPlane,
        .fine = view.logarithmicDepth || (shared.depth.reversedDepth && floats),
    });
    ScreenShadows3D::VolumeBlock block{
        .viewProjection = view.block.viewProjection,
        .light = {source.x, source.y, source.z, positional ? 1.0F : 0.0F},
        .depthRow = view.block.depthRow,
        .clipDepth = {view.block.clipDepth[0], view.block.clipDepth[1], inset[0], inset[1]},
        .settings = {positional ? light.range : view.shadows.quality.resolve(light).distance, shared.depth.reversedDepth ? 1.0F : 0.0F, view.camera.farPlane, 0.0F},
    };
    ScreenShadows3D::StereoVolumeBlock eyes{.light = block.light, .depthRow = view.stereoBlock.depthRow, .clipDepth = block.clipDepth, .settings = block.settings};
    eyes.viewProjection = view.stereoBlock.viewProjection;
    const bool stereo = view.eyeLayer == 0;
    gpu::Device::Pipeline applied{};
    const RenderWorld3D::Instances instances = view.world->getInstances();
    for (std::size_t place = 0; place < instances.meshes.size(); ++place) {
        const std::optional<Mesh3D::ShadowVolume>& volume = instances.meshes[place].getShadowVolume();
        if (!volume || !ShadowPlanner3D::isCasting(instances, place) || !castsDepth(instances, place)) {
            continue;
        }

        const math::Sphere3D& bounds = instances.bounds[place];
        if (positional && math::Vec3::distance(bounds.center, light.position) > light.range + bounds.radius) {
            continue;
        }

        gpu::Device::Bindings bindings;
        bindings.vertexBuffers[0] = volume->vertices.getGpuBuffer();
        bindings.indexBuffer = volume->indices.getGpuBuffer();
        bool bound = false;
        const RenderWorld3D::Batch& batch = instances.batches[place];
        const std::size_t copies = batch.batched ? batch.copies.transforms.size() : 1;
        for (std::size_t copy = 0; copy < copies; ++copy) {
            if (batch.batched && !batch.copies.isVisible(copy)) {
                continue;
            }

            const math::Mat4 model = batch.batched ? instances.transforms[place] * batch.copies.transforms[copy] : instances.transforms[place];

            // A mirrored volume turns its faces the other way around, and the pipeline of the other side takes the blocks and the bindings again.
            const gpu::Device::Pipeline pipeline = view.screenStencil.getVolumePipeline(shared.device, shared.pipelineWaits, *screenShadowsShader, view.logarithmicDepth, shared.depth.reversedDepth, model.getLinear().getDeterminant() < 0.0F);
            if (pipeline != applied) {
                if (shared.waitsForPipeline(pipeline)) {
                    continue;
                }

                gpu.applyPipeline(pipeline);
                applied = pipeline;
                bound = false;
                if (view.logarithmicDepth) {
                    gpu.applyUniforms(ScreenShadows3D::kVolumeDepthBlock, std::as_bytes(std::span(&view.logDepth, 1)));
                }
            }

            if (!bound) {
                gpu.applyBindings(bindings);
                bound = true;
            }

            block.model = model.values;
            eyes.model = model.values;
            if (stereo) {
                gpu.applyUniforms(ScreenShadows3D::kVolumeBlock, std::as_bytes(std::span(&eyes, 1)));
            } else {
                gpu.applyUniforms(ScreenShadows3D::kVolumeBlock, std::as_bytes(std::span(&block, 1)));
            }

            gpu.draw(0, static_cast<int>(volume->indexCount), 1);
            ++shared.stats.drawCalls;
        }
    }
}

// Whether the camera of the view stands in front of the plane, 1, or behind it, -1. The parallel rays of an orthographic camera come from the side that it looks away from.
float ScreenShadowDrawer3D::getPlaneSide(const math::Plane3D& plane, const ViewBlock3D& block) noexcept {
    const std::array<float, 16>& matrix = block.viewProjection;
    const bool parallel = matrix[3] == 0.0F && matrix[7] == 0.0F && matrix[11] == 0.0F;
    const math::Vec3 along{block.depthRow[0], block.depthRow[1], block.depthRow[2]};
    const math::Vec3 eye{block.eye[0], block.eye[1], block.eye[2]};
    const float side = parallel ? -math::Vec3::dot(plane.normal, along) : plane.getSignedDistance(eye);
    return side < 0.0F ? -1.0F : 1.0F;
}

// The casters of a planar shadow draw as they cast into the atlas, with every point flattened onto the shadow plane along the line from the light before the camera sees it, and mark the stencil wherever they land, for both eyes at once through the variants of `stereo` in the first eye of a pair that draws both eyes in one pass.
void ScreenShadowDrawer3D::drawPlanarCasters(ViewState3D& view, const lighting3d::Light3D& light) {
    const bool positional = light.type != lighting3d::Light3D::Type::Directional;
    const math::Vec4 source = positional ? math::Vec4::fromVec3(light.position, 1.0F) : math::Vec4::fromVec3(-light.direction, 0.0F);
    const math::Mat4 flattening = ScreenShadows3D::getFlattening(light.shadowPlane, source);
    const math::Vec3 seen = positional ? light.position : light.direction.getNormalized();
    CasterDrawer3D::CasterPass pass{.format = *shared.deviceSupport.getScreenStencilFormat(), .samples = 1, .label = "haylen-screenshadows3d-planar", .view = &view, .stream = &shared.getStream(view), .viewBlock = view.block, .instances = view.world->getInstances(), .alphaNoise = std::max(view.alphaNoise, 0.0F), .shadows = true, .planar = true, .ray = std::array{seen.x, seen.y, seen.z, positional ? 1.0F : 0.0F}};
    pass.viewBlock.viewProjection = (math::Mat4{view.block.viewProjection} * flattening).values;
    pass.viewBlock.up[3] = getPlaneSide(light.shadowPlane, view.block);
    if (view.eyeLayer == 0) {
        pass.stereoBlock = view.stereoBlock;
        for (std::array<float, 16>& eye : pass.stereoBlock->viewProjection) {
            eye = (math::Mat4{eye} * flattening).values;
        }
    }
    for (std::uint32_t place = 0; place < pass.instances.meshes.size(); ++place) {
        if (!ShadowPlanner3D::isCasting(pass.instances, place) || !ScreenShadows3D::reachesOver(light.shadowPlane, pass.instances, place)) {
            continue;
        }

        const Mesh3D& mesh = pass.instances.meshes[place];
        const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes(0);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = DrawItem3D::getMaterial(pass.instances.materials[place], submeshes[submesh].material);
            if (planner.getCast(material) == ShadowPlanner3D::Cast::Depth) {
                const ClipPlanes3D::Side side = DrawItem3D::getCasterSide(pass.instances, place, material);
                for (const bool mirrored : {false, true}) {
                    if (side != ClipPlanes3D::Side::Cut && pass.instances.getCopyCount(place, mirrored) != 0) {
                        casterDrawer.drawCaster(pass, {.key = mirrored ? ShadowPlanner3D::kMirroredKey : 0U, .place = place, .submesh = submesh, .clips = side == ClipPlanes3D::Side::Crossed ? ClipOwners3D::ofShadow(pass.instances, place, material).getNumber() : 0U});
                    }
                }
            }
        }
    }
}

} // namespace haylen::graphics3d
