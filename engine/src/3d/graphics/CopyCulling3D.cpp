#include "3d/graphics/CopyCulling3D.hpp"

#include <algorithm>
#include <optional>
#include <utility>

#include "3d/graphics/WorldBuffer3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/math/Frustum3D.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

void CopyCulling3D::loadCulling() {
    if (shared.deviceSupport.cullsCopies()) {
        graphics::Shader shader = shared.shaders.get("culling3d");
        shader.prepare(shared.device);
        for (const std::string_view name : kCullingPrograms) {
            cullingPrograms.emplace_back(shared.device, shader, name);
        }
    }
}

// The surfaces of a view hide its copies on a device whose compute programs read the depth pyramid beside the other buffers. The views of a group camera share their draws and each sees past the occluders from its own eye, so they test the frustum of the group alone.
bool CopyCulling3D::hidesCopies(const ViewState3D& view) const noexcept {
    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    return view.camera.occlusionCulling && !view.grouped && capabilities.maxComputeStorageBuffers >= 5 && shared.deviceSupport.samplesDepth();
}

// The surfaces that hide the most of a view are its opaque ones that write their depth as they stand, whatever the stencil holds, and cover a large share of it, the largest first, each with the level of detail that the view draws, so the depth they leave is the depth of the frame itself. No app asks for a surface to hide copies, so one whose shader draws no depth alone, such as a sky, is never picked.
void CopyCulling3D::collectOccluders(ViewState3D& view, const RenderWorld3D::Instances& instances) const {
    std::vector<std::pair<float, std::uint32_t>>& shares = view.occluderShares;
    shares.clear();
    const float scale = ViewState3D::getProjectionScale(view);
    for (std::uint32_t index = 0; index < view.draws.size(); ++index) {
        const DrawItem3D& draw = view.draws[index];
        if (DrawItem3D::getDrawQueue(draw) != DrawItem3D::Queue::Opaque) {
            break;
        }

        const Material3D& material = DrawItem3D::getDrawMaterial(view, instances, draw);
        const Material3D::Options& options = material.getOptions();
        const bool plain = draw.pass == 0 && draw.part == DrawItem3D::Part::Surface && draw.shells == 0 && draw.fade == 0 && !instances.batches[draw.place].batched && !instances.splats[draw.place];
        if (!plain || draw.copies >= InstanceCulling3D::kMinCopies || ViewState3D::isUntoned(material) || !material.hasCaster() || !DrawItem3D::writesDepth(options) || options.depthTest != Material3D::DepthTest::Nearer || options.stencil) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[draw.place];
        const std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]);
        if (!range || range->count > kMaxOccluderIndices / draw.copies) {
            continue;
        }

        float share = 0.0F;
        for (std::uint32_t member = 0; member < draw.copies; ++member) {
            const std::uint32_t place = draw.copies > 1 ? view.stream.runPlaces[draw.first + member] : draw.place;
            share = std::max(share, ViewState3D::getShare(view, instances.bounds[place], scale));
        }

        if (share >= kOccluderShare) {
            shares.emplace_back(share, index);
        }
    }

    // clang-format off
    std::ranges::sort(shares, [](const std::pair<float, std::uint32_t>& lhs, const std::pair<float, std::uint32_t>& rhs) {
        return lhs.first != rhs.first ? lhs.first > rhs.first : lhs.second < rhs.second;
    });
    // clang-format on
    for (std::size_t index = 0; index < std::min(shares.size(), kMaxOccluders); ++index) {
        DrawItem3D draw = view.draws[shares[index].second];
        draw.arguments = 0;
        draw.joined = 0;
        draw.follows = false;
        view.occluderDraws.push_back(draw);
    }
}

// A view asks for the programs that cull copies only once a surface or a caster of it draws many.
void CopyCulling3D::askCulling(ViewState3D& view, const RenderWorld3D::Instances& instances) const {
    view.occluderDraws.clear();
    view.culls = false;
    view.hides = false;
    if (cullingPrograms.empty()) {
        return;
    }

    const auto many = [&](const DrawItem3D& draw) { return DrawItem3D::getCullingCopies(draw, instances) >= InstanceCulling3D::kMinCopies; };
    const bool surfaces = std::ranges::any_of(view.draws, many);
    bool shadows = false;
    for (std::size_t tile = 0; tile < view.shadows.cascadeCount && !shadows; ++tile) {
        shadows = std::ranges::any_of(view.casters[tile], many) || std::ranges::any_of(view.transparentCasters[tile], many);
    }

    view.culls = surfaces || shadows;
    view.hides = surfaces && hidesCopies(view);
}

// A program is made on the frame thread, so the views that culled side by side wait for it to ask. The programs decide only which copies a view cannot see, so while they compile the view draws every copy and shows the same image.
void CopyCulling3D::prepareCulling() {
    for (std::size_t index = 0; index < shared.viewCount; ++index) {
        ViewState3D& view = shared.views[index];
        if (view.leader != index) {
            view.culls = false;
            view.hides = false;
            continue;
        }

        view.culls = view.culls && isCullingReady(InstanceCulling3D::Test::Planes);
        view.hides = view.culls && view.hides && isCullingReady(InstanceCulling3D::Test::Occluders);
    }
}

// The copies of the batches that a view sees, and those of its cascades of shadows, leave their culling to the GPU, while the CPU culled every instance of a run by the frustum already, so a run goes to the GPU only where occluders may hide its instances. A cascade tests the four planes of its sides, since a caster in front of its near plane still casts into it.
void CopyCulling3D::listCulling(ViewState3D& view) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    if (view.hides) {
        collectOccluders(view, instances);
    }

    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.grouped ? view.planningViewProjection : view.viewProjection, shared.depth.depthRange);
    for (DrawItem3D& draw : view.draws) {
        if (DrawItem3D::getDrawQueue(draw) > DrawItem3D::Queue::Mask) {
            break;
        }

        // A hidden surface with a stencil still changes the stencil where its test of depth fails.
        const Material3D::Options& options = DrawItem3D::getDrawMaterial(view, instances, draw).getOptions();
        const bool hides = !view.occluderDraws.empty() && options.depthTest == Material3D::DepthTest::Nearer && !options.stencil;
        cullDraw(draw, view.stream, instances, frustum.getPlanes(), hides ? InstanceCulling3D::Test::Occluders : InstanceCulling3D::Test::Planes, false);
    }

    for (std::size_t tile = 0; tile < view.shadows.cascadeCount; ++tile) {
        const math::Frustum3D reach = math::Frustum3D::fromMatrix(view.shadows.cascades[tile].viewProjection, shared.depth.depthRange);
        for (std::vector<DrawItem3D>* casters : {&view.casters[tile], &view.transparentCasters[tile]}) {
            for (DrawItem3D& draw : *casters) {
                cullDraw(draw, view.stream, instances, reach.getPlanes().first(4), InstanceCulling3D::Test::Planes, true);
            }
        }
    }
}

void CopyCulling3D::cullDraw(DrawItem3D& draw, RecordStream3D& stream, const RenderWorld3D::Instances& instances, std::span<const math::Plane3D> planes, InstanceCulling3D::Test test, bool casts) {
    const bool batched = instances.batches[draw.place].batched;
    const std::uint32_t copies = DrawItem3D::getCullingCopies(draw, instances);
    if (copies < InstanceCulling3D::kMinCopies || copies > InstanceCulling3D::kMaxCopies || (!batched && test == InstanceCulling3D::Test::Planes)) {
        return;
    }

    const std::span<const std::uint32_t> places = batched ? std::span(&draw.place, 1) : std::span<const std::uint32_t>(stream.runPlaces).subspan(draw.first, draw.copies);
    const Mesh3D& mesh = instances.meshes[draw.place];
    const std::optional<DrawItem3D::IndexRange> range = DrawItem3D::getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]);
    if (!range || std::ranges::any_of(places, [&](std::uint32_t place) { return instances.culled[place] == 0; })) {
        return;
    }

    InstanceCulling3D::Task task{.test = test, .casts = casts, .batched = batched, .listed = draw.range.listed, .place = draw.place, .first = batched ? DrawItem3D::getFirstCopy(draw, instances) : draw.first, .count = copies, .sphere = mesh.getSphere(), .planeCount = std::min(planes.size(), InstanceCulling3D::kMaxPlanes), .firstIndex = range->first, .indexCount = range->count};
    std::ranges::copy(planes.first(task.planeCount), task.planes.begin());
    draw.culling = stream.culling.add(task) + 1;
}

// A view of a group camera draws the occluders of the layers that the group sees through its own eye.
void CopyCulling3D::drawOccluders(ViewState3D& view) const {
    if (!ViewState3D::getSightCamera(view).occlusionCulling) {
        return;
    }

    const float aspect = static_cast<float>(view.width) / static_cast<float>(view.height);
    view.occluders.draw({.viewMatrix = view.viewMatrix, .projection = view.projection, .depthRange = shared.depth.depthRange, .layers = ViewState3D::getSightCamera(view).layers, .aspect = aspect}, view.world->getOccluders(), shared.jobs);
}

// The views that share the draws of the view leading them skip an instance only when the occluders hide it from the eye of every one of them. An instance with an outline or under a pass over every surface shows through what hides it, so occluders never skip it.
bool CopyCulling3D::isOccluded(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Sphere3D& drawn) const noexcept {
    if (!ViewState3D::getSightCamera(view).occlusionCulling || instances.outlines[place]) {
        return false;
    }

    // clang-format off
    if (std::ranges::any_of(view.passes, [&](const ViewState3D::MaterialPass& pass) { return pass.overlay && (pass.layers & instances.layers[place]) != 0; })) {
        return false;
    }

    return std::ranges::all_of(std::span(shared.views).first(shared.viewCount), [&](const ViewState3D& other) {
        return other.leader != view.leader || other.occluders.hides(drawn);
    });
    // clang-format on
}

// The tasks take the storage buffers of their records and their places once the frame wrote them.
void CopyCulling3D::writeCulling(ViewState3D& view) {
    RecordStream3D& stream = view.stream;
    const WorldBuffer3D& buffer = shared.buffers[view.buffer];
    for (InstanceCulling3D::Task& task : stream.culling.getTasks()) {
        task.records = task.batched ? buffer.batches[task.place].buffer.getGpuBuffer() : buffer.buffer.getGpuBuffer();
        task.places = task.batched && !task.listed ? worldRecords.getInstanceIndices().getGpuBuffer() : stream.buffer.getGpuBuffer();
    }

    const bool halves = shared.depth.depthRange == math::Mat4::DepthRange::NegativeOneToOne;
    shared.stats.uploadedBytes += stream.culling.write(shared.device, {.viewProjection = view.viewProjection, .width = view.width, .height = view.height, .depthScale = halves ? 0.5F : 1.0F, .depthOffset = halves ? 0.5F : 0.0F, .reversed = shared.depth.reversedDepth});
}

// Every program that a test runs is asked, so they compile side by side.
bool CopyCulling3D::isCullingReady(InstanceCulling3D::Test test) const {
    if (test == InstanceCulling3D::Test::Planes) {
        return cullingPrograms[static_cast<std::size_t>(CullingProgram::Frustum)].isReady(shared.device);
    }

    bool ready = true;
    for (const CullingProgram program : {CullingProgram::Occlusion, CullingProgram::FirstLevel, CullingProgram::Level}) {
        ready = cullingPrograms[static_cast<std::size_t>(program)].isReady(shared.device) && ready;
    }

    return ready;
}

gpu::Device::Pipeline CopyCulling3D::getCullingPipeline(CullingProgram program) const {
    return cullingPrograms[static_cast<std::size_t>(program)].getPipeline(shared.device);
}

} // namespace haylen::graphics3d
