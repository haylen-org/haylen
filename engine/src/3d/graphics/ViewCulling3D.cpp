#include "3d/graphics/ViewCulling3D.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <limits>
#include <optional>
#include <string_view>
#include <tuple>
#include <unordered_set>
#include <utility>

#include "3d/graphics/ClipOwners3D.hpp"
#include "3d/graphics/CloudDrawer3D.hpp"
#include "3d/graphics/DrawBinder3D.hpp"
#include "3d/graphics/MeshState3D.hpp"
#include "3d/graphics/RenderState3D.hpp"
#include "3d/graphics/SurfaceBits3D.hpp"
#include "3d/graphics/WorldEffects3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CopyBlocks3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Tier3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// The ranges of the draws of a whole instance: one for its copies that draw mirrored and one for the others, each where it has some.
void ViewCulling3D::takeWhole(std::vector<DrawItem3D::CopyRange>& ranges, const RenderWorld3D::Instances& instances, std::uint32_t place) {
    ranges.clear();
    for (const bool mirrored : {false, true}) {
        if (instances.getCopyCount(place, mirrored) != 0) {
            ranges.push_back({.mirrored = mirrored});
        }
    }
}

// Adds the ranges of the blocks of a batch that the stream names in their order, one for each stretch of records that follow one another. The modern tier lists the places of records that lie apart in the stream, 4 bytes for each copy, and draws them all at once. The portable tier reads whole records from its stream, so it draws the longest stretches from the buffer of the batch and lists only the copies of the short ones.
void ViewCulling3D::takeBlocks(RecordStream3D& stream, const RenderWorld3D::Instances& instances, std::uint32_t place, std::vector<DrawItem3D::CopyRange>& ranges) const {
    constexpr std::size_t kPortableRanges = 16;
    const CopyBlocks3D& copies = instances.batches[place].blocks;
    const std::size_t most = shared.deviceSupport.getTier() == Tier3D::Modern ? 1 : kPortableRanges;
    for (const bool flips : {false, true}) {
        const std::size_t first = ranges.size();
        for (const std::uint32_t index : stream.chosenBlocks) {
            const CopyBlocks3D::Block& block = copies.getBlocks()[index];
            if ((block.first >= copies.getStraightCount()) != flips) {
                continue;
            }

            const std::uint32_t record = instances.getFirstRecord(place, block);
            if (ranges.size() > first && ranges.back().first + ranges.back().count == record) {
                ranges.back().count += block.count;
            } else {
                ranges.push_back({.first = record, .count = block.count, .mirrored = flips != instances.isMirrored(place)});
            }
        }

        listShortRanges(stream, place, ranges, first, most);
    }
}

// Joins the shortest of the ranges from the first on into one that the stream lists, so at most the given count stays.
void ViewCulling3D::listShortRanges(RecordStream3D& stream, std::uint32_t place, std::vector<DrawItem3D::CopyRange>& ranges, std::size_t first, std::size_t most) {
    const std::span<DrawItem3D::CopyRange> taken = std::span(ranges).subspan(first);
    if (taken.size() <= most) {
        return;
    }

    std::ranges::sort(taken, [](const DrawItem3D::CopyRange& lhs, const DrawItem3D::CopyRange& rhs) { return lhs.count != rhs.count ? lhs.count > rhs.count : lhs.first < rhs.first; });
    const std::span<DrawItem3D::CopyRange> apart = taken.subspan(most - 1);
    std::ranges::sort(apart, {}, &DrawItem3D::CopyRange::first);
    DrawItem3D::CopyRange list{.first = static_cast<std::uint32_t>(stream.runPlaces.size()), .listed = true, .mirrored = apart.front().mirrored};
    for (const DrawItem3D::CopyRange& range : apart) {
        for (std::uint32_t record = range.first; record < range.first + range.count; ++record) {
            stream.runPlaces.push_back(record);
        }

        list.count += range.count;
    }

    stream.batchRuns.push_back({.place = place, .first = list.first, .count = list.count});
    ranges.resize(first + most - 1);
    ranges.push_back(list);
}

// Lists a draw of a view for each range of copies and gathers what its material asks of the view.
void ViewCulling3D::listDraw(ViewState3D& view, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, const Material3D& material, std::span<const DrawItem3D::CopyRange> ranges) const {
    const auto listed = static_cast<std::uint32_t>(ranges.size());
    for (const DrawItem3D::CopyRange& range : ranges) {
        view.draws.push_back(draw);
        view.draws.back().shells = static_cast<std::uint32_t>(material.getShells());
        view.draws.back().key |= range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U;
        view.draws.back().range = range;
    }

    view.digest = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(view.digest, draw.place), draw.submesh), draw.level), draw.pass), static_cast<std::uint8_t>(draw.fade) | (draw.clips != 0 ? 256U : 0U) | (draw.reached ? 512U : 0U));
    view.digest = ViewState3D::fold(view.digest, draw.clips != 0 ? instances.clips->getVersion(instances.clipGroups[draw.place]) : 0U);
    const Mesh3D& mesh = instances.meshes[draw.place];
    if (stillness.foldSurface(view.digest, mesh, material)) {
        detailLevels.askLevels(view, {.sphere = instances.bounds[draw.place], .scale = ViewState3D::getLargestScale(instances, draw.place), .mesh = &mesh, .slot = mesh.getSubmeshes(draw.level)[draw.submesh].material}, material);
    }

    view.splatDraws += DrawItem3D::isCloud(instances, draw) ? listed : 0U;
    view.weightedDraws += DrawItem3D::isWeighted(view, instances, draw, material) ? listed : 0U;
    view.blendedDraws += DrawItem3D::getQueue(material) == DrawItem3D::Queue::Blend && !ViewState3D::isUntoned(material) ? listed : 0U;
    view.untonedDraws += ViewState3D::isUntoned(material) ? listed : 0U;
    view.stencilDraws += material.getOptions().stencil ? listed : 0U;
    view.transmissiveDraws += Material3D::isTransmissive(material.getOptions()) ? listed : 0U;
    view.readsTime = view.readsTime || DrawItem3D::readsTime(material);
    view.softDraws += DrawItem3D::isSoft(material) ? listed : 0U;
    if (const std::optional<lighting3d::Environment3D>& environment = material.getOptions().reflectionEnvironment) {
        ViewState3D::takeReflectionEnvironment(view, *environment);
    }
}

// The contour of a surface draws in the queue of the surface, after or before the surfaces of its material, since its key takes the tangents without lights that no standard surface has, so the contours of a material and a mesh join their runs as the surfaces do. The digest of the view follows the surface, whose material holds the contour.
void ViewCulling3D::listContour(ViewState3D& view, const DrawItem3D& draw, std::span<const DrawItem3D::CopyRange> ranges) {
    for (const DrawItem3D::CopyRange& range : ranges) {
        view.draws.push_back(draw);
        view.draws.back().key = (draw.key & ~(std::uint64_t{SurfaceBits3D::kLitBit} << SurfaceBits3D::kPipelineShift)) | (std::uint64_t{SurfaceBits3D::kTangentBit} << SurfaceBits3D::kPipelineShift) | (range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U);
        view.draws.back().part = DrawItem3D::Part::Contour;
        view.draws.back().range = range;
    }
}

// The lines of a surface blend in its place of the order of the view, after it.
void ViewCulling3D::listWireframe(ViewState3D& view, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, const Material3D& material, DrawItem3D::Queue queue, const Listed& listed) const {
    const Material3D& lines = material.getWireframe();
    const Mesh3D& mesh = instances.meshes[draw.place];
    DrawItem3D drawn = draw;
    drawn.key = DrawItem3D::makeKey(queue == DrawItem3D::Queue::Overlay ? queue : DrawItem3D::Queue::Blend, SurfaceVariants3D::getPipelineBits(mesh, lines, false, false), mesh, lines, listed.distance, listed.clouded);
    drawn.part = DrawItem3D::Part::Wireframe;
    listDraw(view, drawn, instances, lines, listed.ranges);
}

// The sphere around everything that an instance draws in a view: its bounds, and past them the widest line of the contours of its materials and of the passes that draw it, so a line stays until it left the view too. The shader widens a line in meters by the mean of the axes of the matrix of each copy, which the longest one bounds, and a line in points by the distance of each vertex along the camera, which the far side of the bounds bounds.
math::Sphere3D ViewCulling3D::getDrawnBounds(const ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, const math::Mat4& viewProjection) const noexcept {
    math::Sphere3D drawn = instances.bounds[place];
    RenderWorld3D::ContourReach reach = instances.contours[place];
    for (const ViewState3D::MaterialPass& pass : view.passes) {
        if (!pass.overlay && (pass.layers & instances.layers[place]) != 0) {
            reach = reach.join(pass.material);
        }
    }

    if (reach.meters > 0.0F) {
        const math::Vec3 scale = instances.scales[place];
        const RenderWorld3D::Batch& batch = instances.batches[place];
        drawn.radius += reach.meters * std::max({std::abs(scale.x), scale.y, scale.z}) * (batch.batched ? batch.scale : 1.0F);
    }

    if (reach.points > 0.0F) {
        const math::Vec4 wRow = viewProjection.getRow(3);
        const float distance = math::Vec4::dot(wRow, math::Vec4::fromVec3(drawn.center, 1.0F)) + wRow.getXyz().getLength() * drawn.radius;
        const float height = viewProjection.getRow(1).getXyz().getLength() * static_cast<float>(view.height);
        drawn.radius += reach.points * 2.0F * std::max(distance, 0.0F) * shared.getViewPixelsPerPoint(view) / std::max(height, 1e-6F);
    }

    return drawn;
}

// Skips the hidden and shadow only instances and those outside the frustum of the camera, then lists a draw for every submesh of the others and of the passes that draw them, and sorts them.
void ViewCulling3D::cull(ViewState3D& view) const {
    const bool shadowed = view.shadows.hasTiles();
    const RenderWorld3D::Instances instances = view.world->getInstances();
    view.draws.clear();
    std::swap(view.cloudedInstances, view.previousClouded);
    view.cloudedInstances.clear();
    if (!view.continues) {
        view.previousClouded.clear();
    }

    view.caps.clear();
    view.capDraws.clear();
    view.stream.clear();
    view.hiddenLevels.clear();
    view.shownLevels.clear();
    view.shownBatches.clear();
    view.instances = 0;
    for (ViewState3D::ReflectionEnvironment& reflection : view.reflectionEnvironments) {
        reflection.listed = false;
    }

    view.culled = 0;
    view.distanceCulled = 0;
    view.occlusionCulled = 0;
    view.lodDraws = 0;
    detailLevels.beginLevels(view);
    extensions.takePasses(view);
    view.weightedDraws = 0;
    view.blendedDraws = 0;
    view.untonedDraws = 0;
    view.stencilDraws = 0;
    view.transmissiveDraws = 0;
    view.softDraws = 0;
    view.splatDraws = 0;
    view.readsTime = std::ranges::any_of(view.fogVolumes, [&view](const ViewState3D::BoxCandidate& candidate) { return view.world->getFogVolumes()[candidate.place].volume.isMoving(); });
    view.previousDigest = view.digest;
    view.digest = ViewState3D::fold(ViewState3D::fold(0, view.world->getLightsVersion()), shared.qualityVersion);
    const ShadowPlanner3D::Shares shares = shared.getShadowShares(view);
    view.digest = ViewState3D::fold(ViewState3D::fold(view.digest, std::bit_cast<std::uint32_t>(shares.sun)), std::bit_cast<std::uint32_t>(shares.local));
    view.digest = ViewState3D::fold(view.digest, std::bit_cast<std::uint32_t>(shared.getViewPixelsPerPoint(view)));
    stillness.foldCamera(view);
    stillness.foldCaustics(view.digest, *view.world);
    for (const CloudLayers3D::Shadow& shadow : view.cloudShadows) {
        if (shadow.strength > 0.0F) {
            shared.foldTexture(view.digest, shadow.picture);
            for (const float value : {shadow.area, shadow.level, shadow.offset.x, shadow.offset.y, shadow.strength}) {
                view.digest = ViewState3D::fold(view.digest, std::bit_cast<std::uint32_t>(value));
            }
        }
    }

    for (const ViewState3D::DecalCandidate& candidate : view.decals) {
        const RenderWorld3D::DecalOptions& decal = view.world->getDecals()[candidate.place].options;
        for (const graphics::Texture* texture : {&decal.baseColorTexture, &decal.normalTexture, &decal.ormTexture, &decal.emissiveTexture}) {
            shared.foldTexture(view.digest, *texture);
        }
    }

    for (std::size_t index = 0; index < view.lightCandidates.size() - view.lightsCut; ++index) {
        shared.foldTexture(view.digest, ViewState3D::getLights(view)[view.lightCandidates[index].place].cookie);
    }

    if (view.prepares) {
        view.verdicts.clear();
        view.weightedDraws += view.like.weighted ? 1U : 0U;
        view.blendedDraws += view.like.blended ? 1U : 0U;
        view.untonedDraws += view.like.untoned ? 1U : 0U;
        view.stencilDraws += view.like.stencil ? 1U : 0U;
        view.transmissiveDraws += view.like.transmissive ? 1U : 0U;
        view.softDraws += view.like.soft ? 1U : 0U;
        view.splatDraws += view.like.splats ? 1U : 0U;
        listPrepared(view, instances, shadowed);
    } else {
        showGroups(view, instances, shadowed);
        classify(view, instances);
    }

    for (std::uint32_t place = 0; place < view.verdicts.size(); ++place) {
        const ViewState3D::Verdict verdict = view.verdicts[place];
        if (verdict != ViewState3D::Verdict::Visible) {
            view.culled += verdict == ViewState3D::Verdict::Outside ? 1U : 0U;
            view.distanceCulled += verdict == ViewState3D::Verdict::Distant ? 1U : 0U;
            view.occlusionCulled += verdict == ViewState3D::Verdict::Occluded ? 1U : 0U;
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const LodGroups3D::Member* member = instances.getMember(place);
        const int groupStep = member != nullptr ? DetailLevels3D::getMemberStep(view, member->group, member->level).value_or(0) : 0;
        if (instances.drawsBlocks(place)) {
            showBlocks(view, instances, place, shadowed, groupStep);
            continue;
        }

        LodLevels3D::Shown shown;
        if (!mesh.getLods().empty()) {
            shown = showLevel(view, instances, place, shadowed, groupStep != 0);
        }

        // An instance fades with its group unless some material of it has no program that leaves points out, which then comes and leaves at once.
        if (groupStep != 0) {
            const bool fades = askLevel(view, instances, place, shown.level, shadowed) == LodPrograms3D::Readiness::Ready;
            if (groupStep < 0) {
                if (fades) {
                    listInstance(view, instances, place, shown.level, shadowed, Listing::Leaving, -groupStep);
                }

                continue;
            }

            shown = {.level = shown.level, .leaving = shown.level, .step = fades ? groupStep : 0};
        }

        if (shown.leaving != shown.level && shown.step > 0) {
            listInstance(view, instances, place, shown.leaving, shadowed, Listing::Leaving, shown.step);
        }

        if (mesh.getSubmeshes(shown.level).empty()) {
            view.hiddenLevels.push_back({.place = place, .level = shown.level});
            continue;
        }

        if (listInstance(view, instances, place, shown.level, shadowed, Listing::Shown, shown.step)) {
            ++view.instances;
            view.lodDraws += shown.level > 0 ? 1U : 0U;
        }
    }

    // A batch that left the view shows its blocks at their levels at once when it comes back.
    std::erase_if(view.blockLevels, [this](const auto& entry) { return entry.second.frame != shared.frame; });
    sortDraws(view.draws);
    std::ranges::sort(view.cloudedInstances);
    joinRuns(view.draws, view.stream, instances, false, view.receiverLayers, view.cells != nullptr);
    for (std::size_t tile = 0; tile < view.casters.size(); ++tile) {
        std::vector<DrawItem3D>& casters = view.casters[tile];
        casters.clear();
        if (tile >= view.shadows.cascadeCount) {
            continue;
        }

        gatherCasters(view, tile, view.shadows.cascades[tile].casters, casters);
        joinRuns(casters, view.stream, instances, true);
        std::vector<DrawItem3D>& transparent = view.transparentCasters[tile];
        transparent.clear();
        gatherCasters(view, tile, view.shadows.cascades[tile].transparent, transparent);
        joinRuns(transparent, view.stream, instances, true);
    }

    copyCulling.askCulling(view, instances);
}

// The level that a view shows an instance at. An instance whose group fades keeps its level, since its surfaces fade with the group, and any other keeps its level until the programs of the change are ready, since a view that waits for a program shows nothing. A mesh that streams its levels hears which one it needs and shows the finest that it holds until then.
LodLevels3D::Shown ViewCulling3D::showLevel(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, bool holds) const {
    const LodLevels3D::Instance instance = DetailLevels3D::getLevelsInstance(instances, place);
    const Mesh3D& mesh = instances.meshes[place];
    const std::uint32_t picked = DetailLevels3D::pickLevel(view, instances, place);
    mesh.requestLevel(picked);
    const LodLevels3D::Shown shown = view.levels.choose(instance, std::max(picked, mesh.getLoadedLevel()), instances.teleported[place] != 0);
    if (shown.wanted == shown.level || holds) {
        return shown;
    }

    const LodPrograms3D::Readiness leaving = askLevel(view, instances, place, shown.level, shadowed);
    const LodPrograms3D::Readiness readiness = LodPrograms3D::join(leaving, askLevel(view, instances, place, shown.wanted, shadowed));
    return readiness == LodPrograms3D::Readiness::Unknown ? shown : view.levels.change(instance, shown.wanted, readiness == LodPrograms3D::Readiness::Ready);
}

// A view shows a batch by its blocks: it leaves out the blocks outside its frustum and picks a level for every other one, or keeps the level of each while the group of the instance fades. The change of a block takes `kBlockSteps` steps, so the blocks that change together share their draws and a batch takes a bounded count of them, whatever its count of blocks. The mesh hears the finest level that a block in sight needs.
void ViewCulling3D::showBlocks(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed, int groupStep) const {
    constexpr int kBlockSteps = 4;
    constexpr int kStep = LodLevels3D::kSteps / kBlockSteps;
    const Mesh3D& mesh = instances.meshes[place];
    const bool leveled = !mesh.getLods().empty();
    const std::span<const CopyBlocks3D::Block> blocks = instances.batches[place].blocks.getBlocks();
    const math::Mat4& viewProjection = view.grouped ? view.planningViewProjection : view.viewProjection;
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, shared.depth.depthRange);
    const float margin = getDrawnBounds(view, instances, place, viewProjection).radius - instances.bounds[place].radius;
    if (leveled) {
        ViewState3D::BlockLevels& kept = view.blockLevels[instances.slots[place]];
        kept.frame = shared.frame;
        kept.levels.begin(view.levelsFrame);
        view.shownBatches.push_back({.place = place, .first = static_cast<std::uint32_t>(view.shownLevels.size()), .count = static_cast<std::uint32_t>(blocks.size())});
    }

    view.seenBlocks.clear();
    std::uint32_t finest = std::numeric_limits<std::uint32_t>::max();
    for (std::uint32_t index = 0; index < blocks.size(); ++index) {
        math::Sphere3D bounds = RenderWorld3D::placeBounds(blocks[index].bounds, instances.transforms[place]);
        bounds.radius += margin;
        const bool seen = instances.culled[place] == 0 || frustum.classify(bounds) != math::Frustum3D::Containment::Outside;
        LodLevels3D::Shown shown;
        if (leveled) {
            shown = showBlockLevel(view, instances, place, index, shadowed, groupStep != 0 || !seen);
            view.shownLevels.push_back(static_cast<std::uint8_t>(shown.level));
        }

        if (!seen) {
            continue;
        }

        finest = std::min(finest, shown.wanted);
        if (groupStep != 0) {
            view.seenBlocks.push_back({.block = index, .level = shown.level, .fade = groupStep});
            continue;
        }

        const bool changes = shown.step > 0 && shown.leaving != shown.level;
        const int step = changes ? std::clamp((shown.step + kStep / 2) / kStep, 1, kBlockSteps - 1) * kStep : 0;
        view.seenBlocks.push_back({.block = index, .level = shown.level, .fade = step});
        if (changes) {
            view.seenBlocks.push_back({.block = index, .level = shown.leaving, .fade = -step});
        }
    }

    if (view.seenBlocks.empty()) {
        return;
    }

    if (leveled) {
        mesh.requestLevel(finest);
    }

    listBlocks(view, instances, place, shadowed);
}

// The level of a block of copies, which follows the rules of an instance: it is measured by the largest copy of the block where the block comes closest to the eye, so no copy shows coarser than it would alone, and a change waits for its programs. A block that holds still for its group keeps its level, and one out of sight takes its level at once.
LodLevels3D::Shown ViewCulling3D::showBlockLevel(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t block, bool shadowed, bool holds) const {
    const Mesh3D& mesh = instances.meshes[place];
    const CopyBlocks3D& copies = instances.batches[place].blocks;
    const CopyBlocks3D::Block& entry = copies.getBlocks()[block];
    const math::Sphere3D whole = RenderWorld3D::placeBounds(entry.bounds, instances.transforms[place]);
    math::Sphere3D largest = RenderWorld3D::placeBounds({.center = entry.bounds.center, .radius = entry.radius}, instances.transforms[place]);
    const math::Vec3 toEye = ViewState3D::getSightCamera(view).position - whole.center;
    const float distance = toEye.getLength();
    if (distance > 0.0F) {
        largest.center = largest.center + toEye * (std::clamp(whole.radius - largest.radius, 0.0F, distance) / distance);
    }

    LodLevels3D& levels = view.blockLevels.at(instances.slots[place]).levels;
    const LodLevels3D::Instance instance{.slot = block, .generation = copies.getGeneration(), .mesh = mesh.getId()};
    const float share = ViewState3D::getShare(view, largest, ViewState3D::getProjectionScale(view)) * instances.lodBiases[place];
    const std::uint32_t picked = LodLevels3D::pick(mesh.getLods(), share, levels.getLevel(instance, entry.level));
    const LodLevels3D::Shown shown = levels.choose(instance, std::max(picked, mesh.getLoadedLevel()), instances.teleported[place] != 0);
    if (shown.wanted == shown.level || holds) {
        return shown;
    }

    const LodPrograms3D::Readiness leaving = askLevel(view, instances, place, shown.level, shadowed);
    const LodPrograms3D::Readiness readiness = LodPrograms3D::join(leaving, askLevel(view, instances, place, shown.wanted, shadowed));
    return readiness == LodPrograms3D::Readiness::Unknown ? shown : levels.change(instance, shown.wanted, readiness == LodPrograms3D::Readiness::Ready);
}

// The blocks that a view shows at one level and one step of a change draw together, the levels that come before those that leave.
void ViewCulling3D::listBlocks(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, bool shadowed) const {
    const Mesh3D& mesh = instances.meshes[place];
    std::ranges::sort(view.seenBlocks, [](const ViewState3D::SeenBlock& lhs, const ViewState3D::SeenBlock& rhs) { return std::tuple(lhs.level, -lhs.fade, lhs.block) < std::tuple(rhs.level, -rhs.fade, rhs.block); });
    bool drawn = false;
    std::size_t index = 0;
    while (index < view.seenBlocks.size()) {
        const ViewState3D::SeenBlock first = view.seenBlocks[index];
        view.stream.chosenBlocks.clear();
        while (index < view.seenBlocks.size() && view.seenBlocks[index].level == first.level && view.seenBlocks[index].fade == first.fade) {
            view.stream.chosenBlocks.push_back(view.seenBlocks[index].block);
            view.digest = ViewState3D::fold(view.digest, view.seenBlocks[index].block);
            ++index;
        }

        if (mesh.getSubmeshes(first.level).empty()) {
            continue;
        }

        // A level whose programs leave no points out comes and leaves at once.
        const bool fades = first.fade != 0 && askLevel(view, instances, place, first.level, shadowed) == LodPrograms3D::Readiness::Ready;
        if (first.fade < 0 && !fades) {
            continue;
        }

        view.blockRanges.clear();
        takeBlocks(view.stream, instances, place, view.blockRanges);
        const bool shown = listInstance(view, instances, place, first.level, shadowed, first.fade < 0 ? Listing::Leaving : Listing::Shown, fades ? std::abs(first.fade) : 0, view.blockRanges);
        drawn = drawn || shown;
    }

    if (drawn) {
        ++view.instances;
        view.lodDraws += view.seenBlocks.front().level > 0 ? 1U : 0U;
    }
}

// Chooses the level of every group, the groups around it first. A group inside one that fades or shows another level keeps the level it has, so no surface fades twice.
void ViewCulling3D::showGroups(ViewState3D& view, const RenderWorld3D::Instances& instances, bool shadowed) const {
    const LodGroups3D& groups = view.world->getLodGroups();
    view.groups.assign(groups.getGroups().size(), {});
    for (const std::uint32_t slot : groups.getOrder()) {
        const LodGroups3D::Group& group = groups.getGroups()[slot];
        ViewState3D::SeenGroup& seen = view.groups[slot];
        if (group.parent != LodGroups3D::kNone) {
            const std::optional<int> step = DetailLevels3D::getMemberStep(view, group.parent, group.options.lodGroupLevel);
            seen.hidden = !step;
            seen.step = step.value_or(0);
        }

        if (seen.hidden) {
            continue;
        }

        const LodLevels3D::Instance instance{.slot = slot, .generation = group.generation};
        seen.shown = view.groupLevels.choose(instance, DetailLevels3D::pickGroupLevel(view, slot), false);
        if (seen.shown.wanted == seen.shown.level || seen.step != 0) {
            continue;
        }

        const LodPrograms3D::Readiness leaving = askGroup(view, instances, slot, seen.shown.level, shadowed);
        const LodPrograms3D::Readiness readiness = LodPrograms3D::join(leaving, askGroup(view, instances, slot, seen.shown.wanted, shadowed));
        if (readiness != LodPrograms3D::Readiness::Unknown) {
            seen.shown = view.groupLevels.change(instance, seen.shown.wanted, true);
        }
    }
}

// Whether the programs of every member that a level of a group draws are known, where a member without programs that leave points out changes at once and holds no other back.
LodPrograms3D::Readiness ViewCulling3D::askGroup(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t slot, std::uint32_t level, bool shadowed) const {
    const LodGroups3D& groups = view.world->getLodGroups();
    const LodGroups3D::Group& group = groups.getGroups()[slot];
    const std::uint32_t layers = ViewState3D::getSightCamera(view).layers;
    LodPrograms3D::Readiness readiness = LodPrograms3D::Readiness::Ready;
    for (const std::uint32_t member : group.instances) {
        const std::uint32_t place = instances.placesOfSlots[member];
        if (instances.members[member].level == level && instances.visible[place] != 0 && instances.shadowOnly[place] == 0 && (instances.layers[place] & layers) != 0) {
            readiness = LodPrograms3D::join(readiness, askLevel(view, instances, place, std::max(DetailLevels3D::pickLevel(view, instances, place), instances.meshes[place].getLoadedLevel()), shadowed));
        }
    }

    for (const std::uint32_t child : group.groups) {
        if (groups.getGroups()[child].options.lodGroupLevel == level) {
            readiness = LodPrograms3D::join(readiness, askGroup(view, instances, child, DetailLevels3D::pickGroupLevel(view, child), shadowed));
        }
    }

    return readiness;
}

// Whether the programs that a level of an instance fades through are ready, which the frame looks for while nothing is known of them. Instances of one mesh with the same materials fade through the same programs.
LodPrograms3D::Readiness ViewCulling3D::askLevel(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed) const {
    std::uint64_t key = ViewState3D::fold(ViewState3D::fold(0, instances.meshes[place].getId()), level);
    for (const Material3D& material : instances.materials[place]) {
        key = ViewState3D::fold(key, material.getId());
    }

    for (const ViewState3D::MaterialPass& pass : view.passes) {
        key = ViewState3D::fold(key, (pass.layers & instances.layers[place]) != 0 ? pass.material.getId() : 0U);
    }

    const LodPrograms3D::Readiness readiness = view.lodPrograms.getReadiness(key);
    if (readiness == LodPrograms3D::Readiness::Unknown && view.lodPrograms.ask(key)) {
        listInstance(view, instances, place, level, shadowed, Listing::Asked);
    }

    return readiness;
}

// Starts the pipelines that the surfaces of the levels asked for draw through, with and without points left out, and tells which ones still compile. The view asks again once it draws through other programs.
void ViewCulling3D::answerLevels(ViewState3D& view) {
    ViewState3D& leader = shared.views[view.leader];
    if (&leader == &view) {
        const std::uint64_t digest = foldPrograms(view);
        if (view.programsDigest != digest) {
            view.programsDigest = digest;
            view.lodPrograms.forget();
        }
    }

    // The levels ask ahead of their draws, so their programs compile in the background for a view that shows too.
    shared.pipelineWaits.setPatient(true);
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const std::uint64_t surfaceBits = ViewState3D::getViewBits(view) | (view.motion.isValid() ? SurfaceBits3D::kMotionBit : 0U);
    std::vector<std::string_view> features;
    for (const ViewState3D::AskedDraw& asked : leader.askedDraws) {
        LodPrograms3D::Asked& level = leader.lodPrograms.getAsked()[asked.level];
        const Mesh3D& mesh = instances.meshes[asked.draw.place];
        const Material3D& material = DrawItem3D::getDrawMaterial(leader, instances, asked.draw);
        const graphics::Shader& shader = variants.getSurfaceShader(material);
        const RenderState3D render = RenderState3D::of(material.getOptions());
        const MeshState3D meshState = DrawItem3D::getMeshState(view, asked.draw, material, false);
        const std::uint64_t color = variants.getColorBits(view, asked.draw, mesh, material);
        const std::uint64_t surface = SurfaceVariants3D::getSurfaceBits(mesh, material, SurfaceVariants3D::getPipelineBits(mesh, material, false, false)) | DrawItem3D::getDrawBits(asked.draw, mesh);
        const bool drawsSurface = ViewState3D::drawsGBuffer(view);
        const bool drawsDepth = meshState.depthTest == MeshState3D::DepthTest::Equal;
        const bool cuts = variants.findNearestVariant(shader, (color | SurfaceBits3D::kMaskBit) & SurfaceBits3D::kMeshVariantBits, SurfaceVariants3D::Pass::View, features).has_value();
        const bool cutsSurface = !(drawsSurface || drawsDepth) || variants.findNearestVariant(shader, (surface | SurfaceBits3D::kMaskBit | surfaceBits) & ~(SurfaceBits3D::kLayoutBits | SurfaceBits3D::kContourNormalsBit), SurfaceVariants3D::Pass::Surfaces, features).has_value();
        level.refused = level.refused || !cuts || !cutsSurface;

        const gpu::Device& gpu = shared.device.getGpu();
        for (const std::uint64_t mask : {std::uint64_t{0}, std::uint64_t{SurfaceBits3D::kMaskBit}}) {
            if (mask != 0 && level.refused) {
                continue;
            }

            level.waits = gpu.getPipelineState(pipelines.getMeshPipeline(shader, meshState, color | mask, mesh, view)) == gpu::Device::PipelineState::Compiling || level.waits;
            if (drawsSurface) {
                level.waits = gpu.getPipelineState(pipelines.getSurfacePipeline(shader, surface | mask | surfaceBits, mesh, view, false, false, render)) == gpu::Device::PipelineState::Compiling || level.waits;
            }

            if (drawsDepth) {
                level.waits = gpu.getPipelineState(pipelines.getSurfacePipeline(shader, surface | mask | ViewState3D::getViewBits(view), mesh, view, true, false, render)) == gpu::Device::PipelineState::Compiling || level.waits;
            }
        }

        // A preparation waits for the programs as it waits for those of its draws.
        if (view.prepares && level.waits) {
            shared.pipelineWaits.add();
        }
    }

    leader.lodPrograms.answer();
    shared.pipelineWaits.setPatient(!view.shows);
}

// What picks the programs of the opaque surfaces of a view besides their meshes and materials.
std::uint64_t ViewCulling3D::foldPrograms(const ViewState3D& view) const {
    return ViewState3D::fold(foldTraits(view), view.coarse ? 1U : 0U);
}

std::uint64_t ViewCulling3D::foldTraits(const ViewState3D& view) const {
    const bool screen = DrawItem3D::readsScreenLight(view);
    const std::array<bool, 8> traits{view.lightTraits.effects, view.shadows.hasTiles(), view.shadows.pcss, view.shadows.moments, screen, view.prepassed, view.stencilDepth, ViewState3D::drawsGBuffer(view) && view.motion.isValid()};
    std::uint64_t digest = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(0, ViewState3D::getViewBits(view)), static_cast<std::uint64_t>(view.samples)), static_cast<std::uint64_t>(view.format));
    digest = ViewState3D::fold(digest, ViewState3D::drawsGBuffer(view) ? 1U : 0U);
    for (const bool trait : traits) {
        digest = ViewState3D::fold(digest, trait ? 1U : 0U);
    }

    return digest;
}

// Lists the draws of an instance, or of some ranges of its copies, at a level of detail that draws something, at a step of a change of level, where every surface that fades leaves out the points that the other level draws.
bool ViewCulling3D::listInstance(ViewState3D& view, const RenderWorld3D::Instances& instances, std::uint32_t place, std::uint32_t level, bool shadowed, Listing listing, int step, std::span<const DrawItem3D::CopyRange> ranges) const {
    if (ranges.empty()) {
        takeWhole(view.wholeRanges, instances, place);
        ranges = view.wholeRanges;
    }

    const Mesh3D& mesh = instances.meshes[place];
    const std::vector<Material3D>& materials = instances.materials[place];
    const std::span<const MeshData3D::Submesh> submeshes = mesh.getSubmeshes(level);
    const Camera3D& sight = ViewState3D::getSightCamera(view);
    const std::optional<math::Vec3>& sortPoint = instances.sortPoints[place];
    const math::Vec3 sorted = sortPoint ? (instances.transforms[place] * math::Vec4::fromVec3(*sortPoint, 1.0F)).getXyz() : instances.bounds[place].center;
    const float distance = math::Vec3::dot(sorted - sight.position, sight.getForward());
    const bool shows = listing == Listing::Shown;
    const bool reached = WorldEffects3D::reachInstance(view, instances, place);
    const auto fade = static_cast<std::int8_t>(shows ? step : -step);
    bool drawn = false;
    const bool clouded = view.marchesClouds && shows && CloudDrawer3D::blends(view, materials) && CloudDrawer3D::isBehindClouds(view, sorted, instances.arrivals[place]);
    std::optional<std::uint32_t> capped;
    for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
        const Material3D& material = DrawItem3D::getMaterial(materials, submeshes[submesh].material);
        if (material.getId() == view.without) {
            continue;
        }

        const DrawItem3D draw{.place = place, .submesh = submesh, .level = level, .order = instances.arrivals[place], .fade = fade, .reached = reached};
        const ClipPlanes3D::Side side = listSubmesh(view, draw, instances, material, {.queue = DrawItem3D::getDrawQueue(material), .distance = distance, .shadowed = shadowed, .clouded = clouded, .listing = listing, .ranges = ranges});
        drawn = drawn || side != ClipPlanes3D::Side::Cut;
        if (side == ClipPlanes3D::Side::Crossed && !capped && ClipOwners3D::ofSurface(&sight, instances, place, material).findCap() != nullptr) {
            capped = submesh;
        }
    }

    if (shows && capped) {
        capDrawer.listCaps(view, instances, place, level, *capped, ranges);
    }

    // A cloud of splats draws no submesh that a pass could draw again with its material.
    if (instances.splats[place]) {
        return drawn;
    }

    // The passes draw the submeshes again with their materials, in the queue of the material or over every surface.
    for (std::uint32_t pass = 0; pass < view.passes.size(); ++pass) {
        const ViewState3D::MaterialPass& taken = view.passes[pass];
        if ((instances.layers[place] & taken.layers) == 0) {
            continue;
        }

        const DrawItem3D::Queue queue = taken.overlay ? DrawItem3D::Queue::Overlay : DrawItem3D::getDrawQueue(taken.material);
        for (std::uint32_t submesh = 0; submesh < submeshes.size(); ++submesh) {
            const Material3D& material = DrawItem3D::getMaterial(materials, submeshes[submesh].material);
            if (material.getId() == view.without || (!taken.tags.empty() && !DrawItem3D::sharesTag(material.getOptions().tags, taken.tags))) {
                continue;
            }

            const DrawItem3D draw{.place = place, .submesh = submesh, .level = level, .order = instances.arrivals[place], .pass = pass + 1, .fade = fade, .reached = reached};
            const ClipPlanes3D::Side side = listSubmesh(view, draw, instances, taken.material, {.queue = queue, .distance = distance, .shadowed = shadowed, .clouded = clouded, .listing = listing, .ranges = ranges});
            drawn = drawn || side != ClipPlanes3D::Side::Cut;
        }
    }

    return drawn;
}

// An instance that the clip planes cut away draws nothing, and one that they keep whole draws as if it had none. A preparation draws each instance whole and cut, since a plane may reach it later. The splats of a cloud take no planes.
ClipPlanes3D::Side ViewCulling3D::listSubmesh(ViewState3D& view, const DrawItem3D& draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const {
    const ClipOwners3D owners = ClipOwners3D::ofSurface(&ViewState3D::getSightCamera(view), instances, draw.place, material);
    if (instances.splats[draw.place] || !owners.cuts()) {
        listParts(view, draw, instances, material, listed);
        return ClipPlanes3D::Side::Kept;
    }

    const ClipPlanes3D::Side side = view.prepares ? ClipPlanes3D::Side::Crossed : DrawItem3D::getClipSide(owners.gather(), instances, draw.place);
    if (side == ClipPlanes3D::Side::Kept || view.prepares) {
        listParts(view, draw, instances, material, listed);
    }

    if (side == ClipPlanes3D::Side::Crossed) {
        DrawItem3D clipped = draw;
        clipped.clips = owners.getNumber();
        listParts(view, clipped, instances, material, listed);
    }

    return side;
}

// An opaque surface that planes cross draws among the masked ones, whose edges take the share of the samples that the cut leaves, so it hides nothing before it draws.
void ViewCulling3D::listParts(ViewState3D& view, DrawItem3D draw, const RenderWorld3D::Instances& instances, const Material3D& material, const Listed& listed) const {
    const Mesh3D& mesh = instances.meshes[draw.place];
    const bool cloud = instances.splats[draw.place].has_value();
    const DrawItem3D::Queue queue = draw.clips != 0 && listed.queue == DrawItem3D::Queue::Opaque ? DrawItem3D::Queue::Mask : listed.queue;
    draw.key = DrawItem3D::makeKey(queue, SurfaceVariants3D::getPipelineBits(mesh, material, listed.shadowed, false) | (draw.clips != 0 ? SurfaceBits3D::kMaskBit : 0U), mesh, material, listed.distance, listed.clouded);
    if (material.drawsSurface() || cloud) {
        listSurface(view, draw, instances, material, listed.listing, listed.ranges);
    }

    if (listed.listing != Listing::Shown || cloud) {
        return;
    }

    if (material.hasContour() && queue != DrawItem3D::Queue::Overlay) {
        listContour(view, draw, listed.ranges);
    }

    if (material.hasWireframe()) {
        listWireframe(view, draw, instances, material, queue, listed);
    }
}

// Opaque and masked surfaces fade between two levels, while the blended ones, those without tone mapping and those over every surface show the level that comes from its first step, as the contours and the wireframes do.
void ViewCulling3D::listSurface(ViewState3D& view, DrawItem3D draw, const RenderWorld3D::Instances& instances, const Material3D& material, Listing listing, std::span<const DrawItem3D::CopyRange> ranges) const {
    const bool fades = DrawItem3D::getDrawQueue(draw) <= DrawItem3D::Queue::Mask && !ViewState3D::isUntoned(material) && !DrawItem3D::isCloud(instances, draw);
    if (listing == Listing::Shown) {
        draw.fade = fades ? draw.fade : std::int8_t{0};
        listDraw(view, draw, instances, material, ranges);
        return;
    }

    if (!fades) {
        return;
    }

    if (listing == Listing::Leaving) {
        listDraw(view, draw, instances, material, ranges);
        return;
    }

    for (const DrawItem3D::CopyRange& range : ranges) {
        view.askedDraws.push_back({.draw = draw, .level = view.lodPrograms.getAsked().size() - 1});
        view.askedDraws.back().draw.key |= range.mirrored ? ShadowPlanner3D::kMirroredKey : 0U;
    }
}

// A view that prepares draws one instance for all those that share a mesh, materials, layers, shadows, a stencil and what cuts them, at every level of detail, whether it is hidden, far away or out of sight, so the work follows the assets of the world and never the count of its instances.
void ViewCulling3D::listPrepared(ViewState3D& view, const RenderWorld3D::Instances& instances, bool shadowed) const {
    const std::uint32_t layers = ViewState3D::getSightCamera(view).layers;
    std::unordered_set<std::uint64_t> listed;
    view.prepared.clear();
    for (std::uint32_t place = 0; place < instances.meshes.size(); ++place) {
        const RenderWorld3D::Batch& batch = instances.batches[place];
        if (batch.batched && batch.shown == 0) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const bool drawn = instances.shadowOnly[place] == 0 && (instances.layers[place] & layers) != 0;
        const bool grouped = instances.getMember(place) != nullptr;
        const std::array<bool, 3> traits{drawn, grouped, instances.getCopyCount(place, false) != 0};
        std::uint64_t key = ViewState3D::fold(DrawItem3D::getInstanceTraits(instances, place), mesh.getId());
        for (const bool trait : traits) {
            key = ViewState3D::fold(key, trait ? 1U : 0U);
        }

        for (const Material3D& material : instances.materials[place]) {
            key = ViewState3D::fold(key, material.getId());
        }

        if (!listed.insert(key).second) {
            continue;
        }

        for (std::uint32_t level = 0; level <= mesh.getLods().size(); ++level) {
            if (mesh.getSubmeshes(level).empty()) {
                continue;
            }

            view.prepared.push_back({.place = place, .level = level});
            if (drawn) {
                ++view.instances;
                view.lodDraws += level > 0 ? 1U : 0U;
                listInstance(view, instances, place, level, shadowed);
            }
        }

        // The levels of the mesh and of its group fade through programs of their own, which the preparation waits for too.
        if (drawn && (grouped || !mesh.getLods().empty()) && ViewState3D::getSightCamera(view).lodFadeDuration > 0.0F && shared.shaders.getFeatures().has(Features3D::kAlphaMask)) {
            for (std::uint32_t level = 0; level <= mesh.getLods().size(); ++level) {
                askLevel(view, instances, place, level, shadowed);
            }
        }
    }
}

// The jobs of the job system test the instances of a large world, each a span of them, and a small world tests all of its own in the job of its view. An instance that takes no culling skips the tests of the frustum and the occluders.
void ViewCulling3D::classify(ViewState3D& view, const RenderWorld3D::Instances& instances) const {
    const math::Mat4& viewProjection = view.grouped ? view.planningViewProjection : view.viewProjection;
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(viewProjection, shared.depth.depthRange);
    const Camera3D& sight = ViewState3D::getSightCamera(view);
    view.verdicts.resize(instances.meshes.size());
    // clang-format off
    shared.jobs.parallelFor(0, view.verdicts.size(), kClassifiedInstances, [&](std::size_t begin, std::size_t end) {
        for (std::size_t index = begin; index < end; ++index) {
            const auto place = static_cast<std::uint32_t>(index);
            const RenderWorld3D::Batch& batch = instances.batches[place];
            ViewState3D::Verdict& verdict = view.verdicts[place];
            verdict = ViewState3D::Verdict::Hidden;
            if (instances.visible[place] == 0 || instances.shadowOnly[place] != 0 || (instances.layers[place] & sight.layers) == 0 || (batch.batched && batch.shown == 0)) {
                continue;
            }

            if (view.cells && !DrawBinder3D::drawsInCell(view, instances, place)) {
                continue;
            }

            const LodGroups3D::Member* member = instances.getMember(place);
            if (member != nullptr && !DetailLevels3D::getMemberStep(view, member->group, member->level)) {
                continue;
            }

            const math::Sphere3D drawn = getDrawnBounds(view, instances, place, viewProjection);
            const bool culled = instances.culled[place] != 0;
            if (culled && frustum.classify(drawn) == math::Frustum3D::Containment::Outside) {
                verdict = ViewState3D::Verdict::Outside;
                continue;
            }

            const float range = math::Vec3::distance(instances.bounds[place].center, sight.position);
            const math::Vec2 drawDistance = instances.drawDistances[place];
            if (range < drawDistance.x || range > drawDistance.y) {
                verdict = ViewState3D::Verdict::Distant;
                continue;
            }

            verdict = culled && copyCulling.isOccluded(view, instances, place, drawn) ? ViewState3D::Verdict::Occluded : ViewState3D::Verdict::Visible;
        }
    });
    // clang-format on
}

// Adds the draws of a caster of a tile whose frustum it has, with the shells of its material, unless clip planes cut the caster away. The blocks of a batch cast by the ranges of those that the tile reaches at the level of the caster, which the submeshes of the level share.
void ViewCulling3D::addCaster(std::vector<DrawItem3D>& casters, RecordStream3D& stream, const ShadowPlanner3D::Caster& caster, const math::Frustum3D& frustum, const RenderWorld3D::Instances& instances) const {
    const MeshData3D::Submesh& submesh = instances.meshes[caster.place].getSubmeshes(caster.level)[caster.submesh];
    const Material3D& material = DrawItem3D::getMaterial(instances.materials[caster.place], submesh.material);
    const ClipPlanes3D::Side side = DrawItem3D::getCasterSide(instances, caster.place, material);
    if (side == ClipPlanes3D::Side::Cut) {
        return;
    }

    const DrawItem3D draw{.key = caster.key, .place = caster.place, .submesh = caster.submesh, .level = caster.level, .shells = static_cast<std::uint32_t>(material.getShells()), .clips = side == ClipPlanes3D::Side::Crossed ? ClipOwners3D::ofShadow(instances, caster.place, material).getNumber() : 0U};
    if (!instances.drawsBlocks(caster.place)) {
        casters.push_back(draw);
        return;
    }

    auto found = std::ranges::find_if(stream.casts, [&caster](const RecordStream3D::CastBlocks& cast) { return cast.place == caster.place && cast.level == caster.level; });
    if (found == stream.casts.end()) {
        const std::span<const CopyBlocks3D::Block> blocks = instances.batches[caster.place].blocks.getBlocks();
        stream.chosenBlocks.clear();
        for (std::uint32_t index = 0; index < blocks.size(); ++index) {
            if (blocks[index].level == caster.level && ShadowPlanner3D::reachesBlock(instances, caster.place, blocks[index], frustum)) {
                stream.chosenBlocks.push_back(index);
            }
        }

        const auto first = static_cast<std::uint32_t>(stream.castRanges.size());
        takeBlocks(stream, instances, caster.place, stream.castRanges);
        stream.casts.push_back({.place = caster.place, .level = caster.level, .first = first, .count = static_cast<std::uint32_t>(stream.castRanges.size()) - first});
        found = std::prev(stream.casts.end());
    }

    for (const DrawItem3D::CopyRange& range : std::span<const DrawItem3D::CopyRange>(stream.castRanges).subspan(found->first, found->count)) {
        if (range.mirrored == DrawItem3D::isMirrored(draw)) {
            casters.push_back(draw);
            casters.back().range = range;
        }
    }
}

// The casters of a cascade become draws, and the digest of the view folds in each one and its surface.
void ViewCulling3D::gatherCasters(ViewState3D& view, std::size_t tile, std::span<const ShadowPlanner3D::Caster> planned, std::vector<DrawItem3D>& casters) const {
    const RenderWorld3D::Instances instances = view.world->getInstances();
    const math::Frustum3D frustum = math::Frustum3D::fromMatrix(view.shadows.cascades[tile].viewProjection, shared.depth.depthRange);
    view.stream.casts.clear();
    view.stream.castRanges.clear();
    for (const ShadowPlanner3D::Caster& caster : planned) {
        if (view.cells && !DrawBinder3D::drawsInCell(view, instances, caster.place)) {
            continue;
        }

        const std::size_t listed = casters.size();
        addCaster(casters, view.stream, caster, frustum, instances);
        for (const DrawItem3D& draw : std::span<const DrawItem3D>(casters).subspan(listed)) {
            view.digest = ViewState3D::fold(ViewState3D::fold(view.digest, draw.range.first), draw.range.count);
        }

        const Mesh3D& mesh = instances.meshes[caster.place];
        const Material3D& material = DrawItem3D::getMaterial(instances.materials[caster.place], mesh.getSubmeshes(caster.level)[caster.submesh].material);
        view.digest = ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(ViewState3D::fold(view.digest, tile), caster.place), caster.submesh), caster.level);
        if (stillness.foldSurface(view.digest, mesh, material)) {
            detailLevels.askCutoutLevels(material);
        }
    }
}

// Draws of equal keys keep the order in which their instances joined the world. A blended instance draws its submeshes together, in their order, each with its wireframe right after it, and the other draws of equal keys go by level of detail and submesh first, so the instances that share a submesh at one level, a mesh and a material lie next to each other.
void ViewCulling3D::sortDraws(std::vector<DrawItem3D>& draws) {
    // clang-format off
    std::ranges::sort(draws, [](const DrawItem3D& lhs, const DrawItem3D& rhs) {
        if (lhs.key != rhs.key) {
            return lhs.key < rhs.key;
        }

        const bool blended = (lhs.key >> 62U) >= static_cast<std::uint64_t>(DrawItem3D::Queue::Blend);
        if (blended) {
            if (lhs.order != rhs.order) {
                return lhs.order < rhs.order;
            }

            return lhs.submesh != rhs.submesh ? lhs.submesh < rhs.submesh : lhs.part < rhs.part;
        }

        if (lhs.level != rhs.level) {
            return lhs.level < rhs.level;
        }

        if (lhs.submesh == rhs.submesh && lhs.fade != rhs.fade) {
            return lhs.fade < rhs.fade;
        }

        if (lhs.submesh == rhs.submesh && lhs.clips != rhs.clips) {
            return lhs.clips < rhs.clips;
        }

        if (lhs.submesh == rhs.submesh && lhs.reached != rhs.reached) {
            return rhs.reached;
        }

        return lhs.submesh != rhs.submesh ? lhs.submesh < rhs.submesh : lhs.order < rhs.order;
    });
    // clang-format on
}

// The draws of a run of instances that share a submesh, a mesh and a material, which the sort leaves next to each other, become one draw of every instance of the run, whose records a stream lays out one after another. Blended surfaces keep a draw for each instance, since they draw in the order of their distance, and so does a batched instance, which draws the copies of its batch, while casters draw depth alone, in any order. The instances of a run take the same decals, by the layers that the decals of the view ask for.
void ViewCulling3D::joinRuns(std::vector<DrawItem3D>& draws, RecordStream3D& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers, bool apart) const {
    std::size_t kept = 0;
    std::size_t index = 0;
    while (index < draws.size()) {
        DrawItem3D run = draws[index];
        const bool blended = (run.key >> 62U) >= static_cast<std::uint64_t>(DrawItem3D::Queue::Blend);
        std::size_t end = index + 1;
        if (!apart && (casters || !blended) && !instances.batches[run.place].batched) {
            while (end < draws.size() && sharesDraw(draws[end], run, instances, receiverLayers)) {
                ++end;
            }
        }

        if (end - index > 1) {
            run.copies = static_cast<std::uint32_t>(end - index);
            run.first = static_cast<std::uint32_t>(stream.runPlaces.size());
            for (std::size_t member = index; member < end; ++member) {
                stream.runPlaces.push_back(draws[member].place);
            }
        }

        if (run.shells > 0) {
            addShells(run, std::span(draws).subspan(index, end - index), stream, instances);
        }

        draws[kept] = run;
        ++kept;
        index = end;
    }

    draws.resize(kept);
    const gpu::Device::Capabilities& capabilities = shared.device.getGpu().getCapabilities();
    if (!apart && shared.deviceSupport.getTier() == Tier3D::Modern && capabilities.indirectBuffers && capabilities.indirectFirstInstance) {
        joinPools(draws, stream, instances, casters, receiverLayers);
    }
}

// The draws of the meshes of one pool that share a material lie next to each other too, and join as the records of one indirect draw, each with its range of the indices and its instances in the stream, where the draws of a single instance take a place as well.
void ViewCulling3D::joinPools(std::vector<DrawItem3D>& draws, RecordStream3D& stream, const RenderWorld3D::Instances& instances, bool casters, std::uint32_t receiverLayers) {
    std::size_t index = 0;
    while (index < draws.size()) {
        const std::size_t first = index;
        ++index;
        if (!isPooled(draws[first], instances, casters)) {
            continue;
        }

        while (index < draws.size() && isPooled(draws[index], instances, casters) && sharesPool(draws[index], draws[first], instances, receiverLayers)) {
            ++index;
        }

        if (index - first < 2) {
            continue;
        }

        for (std::size_t member = first; member < index; ++member) {
            DrawItem3D& draw = draws[member];
            if (draw.copies == 1) {
                draw.first = static_cast<std::uint32_t>(stream.runPlaces.size());
                stream.runPlaces.push_back(draw.place);
            }

            const Mesh3D& mesh = instances.meshes[draw.place];
            const DrawItem3D::IndexRange range = DrawItem3D::getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]).value_or(DrawItem3D::IndexRange{});
            draw.arguments = static_cast<std::uint32_t>(stream.arguments.size());
            draw.follows = member != first;
            stream.arguments.push_back({.indexCount = range.count, .instanceCount = draw.copies, .firstIndex = range.first, .firstInstance = draw.first});
        }

        draws[first].joined = static_cast<std::uint32_t>(index - first);
    }
}

// A draw joins those of its pool when their order means nothing, it draws one copy of each instance and its mesh draws any index.
bool ViewCulling3D::isPooled(const DrawItem3D& draw, const RenderWorld3D::Instances& instances, bool casters) {
    const bool blended = (draw.key >> 62U) >= static_cast<std::uint64_t>(DrawItem3D::Queue::Blend);
    if ((blended && !casters) || draw.shells > 0 || instances.batches[draw.place].batched || instances.splats[draw.place]) {
        return false;
    }

    const Mesh3D& mesh = instances.meshes[draw.place];
    return mesh.getPoolId() != 0 && DrawItem3D::getIndexRange(mesh, mesh.getSubmeshes(draw.level)[draw.submesh]).has_value();
}

// The meshes of a pool hold the same attributes, so the draws of one material and one pass share their pipeline and their bindings, as long as they take the same decals.
bool ViewCulling3D::sharesPool(const DrawItem3D& draw, const DrawItem3D& first, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers) {
    const Mesh3D& mesh = instances.meshes[draw.place];
    const Mesh3D& firstMesh = instances.meshes[first.place];
    if (mesh.getPoolId() != firstMesh.getPoolId() || draw.pass != first.pass || draw.part != first.part || draw.fade != first.fade || draw.clips != first.clips || draw.reached != first.reached || DrawItem3D::getDrawBits(draw, mesh) != DrawItem3D::getDrawBits(first, firstMesh)) {
        return false;
    }

    return draw.key >> 62U == first.key >> 62U && (draw.pass != 0 || getMaterialId(draw, instances) == getMaterialId(first, instances)) && DrawItem3D::getReceiver(instances, draw.place, receiverLayers) == DrawItem3D::getReceiver(instances, first.place, receiverLayers);
}

std::uint32_t ViewCulling3D::getMaterialId(const DrawItem3D& draw, const RenderWorld3D::Instances& instances) {
    const std::uint32_t slot = instances.meshes[draw.place].getSubmeshes(draw.level)[draw.submesh].material;
    return DrawItem3D::getMaterial(instances.materials[draw.place], slot).getId();
}

// The shells of a draw follow one another for each of its copies, from the skin outward, so a blended coat draws over its own skin. The shells spread evenly from 0 to 1.
void ViewCulling3D::addShells(DrawItem3D& draw, std::span<const DrawItem3D> members, RecordStream3D& stream, const RenderWorld3D::Instances& instances) {
    draw.firstShell = static_cast<std::uint32_t>(stream.shells.entries.size());
    const std::uint32_t last = std::max(draw.shells - 1, 1U);
    for (const DrawItem3D& member : members) {
        const RenderWorld3D::Batch& batch = instances.batches[member.place];
        const std::uint32_t first = batch.batched ? DrawItem3D::getFirstCopy(member, instances) : member.place;
        const std::uint32_t copies = batch.batched ? DrawItem3D::getDrawnCopies(member, instances) : 1U;
        for (std::uint32_t copy = first; copy < first + copies; ++copy) {
            const std::uint32_t record = member.range.listed ? stream.runPlaces[copy] : copy;
            for (std::uint32_t shell = 0; shell < draw.shells; ++shell) {
                stream.shells.places.push_back(member.place);
                stream.shells.entries.push_back((shell * RecordStream3D::kLastShell / last) << RecordStream3D::kShellPlaceBits | record);
            }
        }
    }
}

// The keys of two draws that share a run differ at most in the steps of distance of their low bits, which lie below the bit of the mirrored copies.
bool ViewCulling3D::sharesDraw(const DrawItem3D& draw, const DrawItem3D& run, const RenderWorld3D::Instances& instances, std::uint32_t receiverLayers) noexcept {
    if (draw.key / ShadowPlanner3D::kMirroredKey != run.key / ShadowPlanner3D::kMirroredKey) {
        return false;
    }

    if (DrawItem3D::getReceiver(instances, draw.place, receiverLayers) != DrawItem3D::getReceiver(instances, run.place, receiverLayers)) {
        return false;
    }

    if (draw.submesh != run.submesh || draw.level != run.level || instances.batches[draw.place].batched) {
        return false;
    }

    const Mesh3D& mesh = instances.meshes[draw.place];
    if (mesh.getId() != instances.meshes[run.place].getId()) {
        return false;
    }

    if (draw.pass != run.pass || draw.part != run.part || draw.fade != run.fade || draw.clips != run.clips || draw.reached != run.reached) {
        return false;
    }

    return draw.pass != 0 || getMaterialId(draw, instances) == getMaterialId(run, instances);
}

} // namespace haylen::graphics3d
