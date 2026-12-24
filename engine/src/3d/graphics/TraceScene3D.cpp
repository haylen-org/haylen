#include "3d/graphics/TraceScene3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <unordered_map>
#include <utility>

#include "3d/graphics/WorldPattern3D.hpp"
#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/3d/spatial/BvhNodes3D.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

TraceScene3D::TraceScene3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& cache) noexcept : device(graphics), jobs(workers), meshCache(cache), textures(graphics, frames, packages) {}

TraceScene3D::TraceScene3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& cache, std::uint32_t onceLayers) noexcept : TraceScene3D(graphics, frames, workers, packages, cache) {
    layers = onceLayers;
    once = true;
}

bool TraceScene3D::canTrace(const gpu::Device::Capabilities& capabilities) noexcept {
    return capabilities.compute && capabilities.maxComputeStorageBuffers >= static_cast<int>(gpu::Device::kMaxStorageBuffers);
}

void TraceScene3D::update(const RenderWorld3D& world, std::span<const std::span<const lighting3d::Light3D>> seenLights, bool changed, bool follows, std::uint64_t frame) {
    if (!canTrace(device.getGpu().getCapabilities())) {
        if (!refused) {
            refuse(std::format("The rays of 3D need a device that runs compute programs with {} storage buffers, and this one does not.", gpu::Device::kMaxStorageBuffers));
        }

        return;
    }

    // A world that moves waits for a frame that leaves it as it is, since every image of it would start again.
    stale = stale || changed;
    if (changed && !follows) {
        dropDraft();
        state = State::Preparing;
        return;
    }

    bool waits = !(once && (standing || empty)) && followShown(follows, frame);
    const std::uint64_t shownRevision = revision;
    if (stale || draft) {
        advanceDraft(world, changed, follows, frame);
    }

    upload();

    // The meshes and the materials may have changed while the scene that took its place in this frame was made.
    if (!once && revision != shownRevision) {
        waits = followShown(follows, frame);
    }

    // A next scene may hold less than the one whose records found no room.
    const bool goesOn = draft.has_value();
    if (standing && !writeRecords(seenLights, once ? math::Vec3{} : (world.getOrigin() - shown.origin).toVec3())) {
        stale = goesOn;
        return;
    }

    if (refused) {
        return;
    }

    const bool settled = !stale && !draft && !waits;
    state = settled && (standing || empty) ? (empty ? State::Empty : State::Ready) : State::Preparing;
}

// A place holds the instance that the scene knows there, or the last one of the world, which a removal moved into it, and then the counts differ.
bool TraceScene3D::isTouched(const RenderWorld3D& world) const noexcept {
    const RenderWorld3D::Instances instances = world.getInstances();
    const Listing& list = draft && draft->placed ? draft->list : shown;
    if (list.roles.size() != world.size() || world.hasChangedClips()) {
        return true;
    }

    // clang-format off
    const auto touches = [this, &list, &instances, &world](std::uint32_t place) {
        return place < world.size() && (list.roles[place] != Role::Drawn || isTraceable(instances, place));
    };
    // clang-format on
    return std::ranges::any_of(world.getChanged(), touches) || std::ranges::any_of(world.getReshown(), touches);
}

bool TraceScene3D::isCurrent() const noexcept {
    const bool sameMeshes = std::ranges::all_of(shown.meshes, [this](const SceneMesh& mesh) { return meshCache.isCurrent(mesh.mesh, mesh.found.revision); });
    const bool sameMaterials = std::ranges::all_of(shown.materials, [](const SceneMaterial& entry) { return entry.version == entry.material.getVersion(); });
    return sameMeshes && sameMaterials && textures.isCurrent();
}

void TraceScene3D::renderTextures() {
    if (standing) {
        textures.render();
    }
}

bool TraceScene3D::replaces(std::size_t place, const Material3D& material) const noexcept {
    const Role role = place < shown.roles.size() ? shown.roles[place] : Role::Drawn;
    return role == Role::StoodFor || (role == Role::Traced && TraceMaterials3D::traces(material));
}

void TraceScene3D::bind(gpu::Device::ComputeBindings& bindings) const {
    for (std::size_t part = 0; part < buffers.size(); ++part) {
        bindings.storageBuffers[part] = buffers[part].getGpuBuffer();
    }

    bindings.textures[kTextureSlot] = textures.getImage();
    bindings.samplers[kTextureSlot] = textures.getSampler();
}

void TraceScene3D::dropDraft() noexcept {
    draft.reset();
    ++generation;
}

// The list of a refused scene stays, so a change of its materials starts another try.
void TraceScene3D::refuse(std::string why) {
    if (draft) {
        shown = std::move(draft->list);
        dropDraft();
    }

    reason = std::move(why);
    state = State::Unsupported;
    refused = true;
    standing = false;
    empty = false;
    stale = false;
    materialsChanged = false;
}

// The next scene takes the content that the meshes have now, so they count again once it stands.
bool TraceScene3D::followShown(bool follows, std::uint64_t frame) {
    bool waits = false;
    if (!draft) {
        for (const SceneMesh& mesh : shown.meshes) {
            const TraceMeshes3D::Found content = meshCache.find(mesh.mesh, frame);
            const bool renewed = content.revision != mesh.found.revision;
            waits = waits || content.waits;
            stale = stale || (follows ? renewed && content.mesh : content.waits || renewed);
        }
    }

    const bool same = followMaterials();
    stale = stale || !same || (refused && materialsChanged);
    return waits;
}

void TraceScene3D::advanceDraft(const RenderWorld3D& world, bool changed, bool follows, std::uint64_t frame) {
    if (!draft) {
        refused = false;
        draft = Draft{};
        listMeshes(world, draft->list);
    } else if (!draft->placed && (changed || once)) {
        listMeshes(world, draft->list);
    }

    if (draft->placed || !findMeshes(draft->list, follows, frame)) {
        return;
    }

    stale = false;
    Listing& list = draft->list;
    list.origin = world.getOrigin();
    listMaterials(world, list);
    pickRoles(world, list);
    std::size_t instanceCount = 0;
    const RenderWorld3D::Instances instances = world.getInstances();
    for (std::size_t place = 0; place < list.roles.size(); ++place) {
        const RenderWorld3D::Batch& batch = instances.batches[place];
        instanceCount += list.roles[place] == Role::Traced ? (batch.batched ? batch.shown : 1U) : 0U;
    }

    if (instanceCount == 0) {
        finishDraft();
        return;
    }

    if (!layMeshes(list, instanceCount, follows)) {
        refuse("The surfaces of this world take more memory than one buffer of this device holds, so rays cannot meet them. Draw fewer triangles or fewer copies.");
        return;
    }

    // The only region of a scene that follows no world takes the next tree over the one that it holds.
    draft->region = standing ? (region + 1) % regionCount : 0;
    standing = standing && draft->region != region;
    draft->placed = true;
    placeInstances(world, list, instanceCount);
}

// A scene without a tree is one of a world without a surface that a path meets.
void TraceScene3D::finishDraft() {
    standing = draft->uploaded;
    empty = !standing;
    region = standing ? draft->region : region;
    shown = std::move(draft->list);
    shownPlaces = std::move(draft->surfaces);
    materialsChanged = true;
    ++revision;
    dropDraft();
}

bool TraceScene3D::isTraceable(const RenderWorld3D::Instances& instances, std::size_t place) const noexcept {
    const bool holdsShape = instances.palettes[place].empty() && instances.morphWeights[place].empty();
    const bool whole = instances.clips->countPlanes(instances.clipGroups[place], false) == 0;
    const bool seen = instances.visible[place] != 0 && (instances.layers[place] & layers) != 0;
    return seen && holdsShape && whole && !instances.splats[place] && !instances.batches[place].written;
}

void TraceScene3D::listMeshes(const RenderWorld3D& world, Listing& list) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    list.meshes.clear();
    list.meshPlaces.assign(world.size(), std::numeric_limits<std::uint32_t>::max());

    std::unordered_map<std::uint32_t, std::uint32_t> placesOfMeshes;
    for (std::size_t place = 0; place < world.size(); ++place) {
        if (!isTraceable(instances, place)) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const auto [known, added] = placesOfMeshes.try_emplace(mesh.getId(), static_cast<std::uint32_t>(list.meshes.size()));
        if (added) {
            list.meshes.push_back({.mesh = mesh});
        }

        list.meshPlaces[place] = known->second;
    }
}

void TraceScene3D::listMaterials(const RenderWorld3D& world, Listing& list) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    list.materials.clear();
    list.entries.clear();
    list.firstEntries.assign(world.size(), 0);

    std::unordered_map<std::uint32_t, std::uint32_t> placesOfMaterials;
    for (std::size_t place = 0; place < world.size(); ++place) {
        if (!isTraceable(instances, place)) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const std::vector<Material3D>& held = instances.materials[place];
        list.firstEntries[place] = static_cast<std::uint32_t>(list.entries.size());
        for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes(mesh.getLoadedLevel())) {
            if (held.empty()) {
                list.entries.push_back(0);
                continue;
            }

            // The record 0 belongs to the surfaces that no path meets, so the records of the materials count from 1.
            const Material3D& material = held[std::min<std::size_t>(submesh.material, held.size() - 1)];
            const auto [record, isNew] = placesOfMaterials.try_emplace(material.getId(), static_cast<std::uint32_t>(list.materials.size() + 1));
            if (isNew) {
                list.materials.push_back({.material = material, .version = material.getVersion(), .traced = TraceMaterials3D::traces(material)});
            }

            list.entries.push_back(record->second);
        }
    }
}

bool TraceScene3D::findMeshes(Listing& list, bool follows, std::uint64_t frame) {
    bool found = true;
    for (SceneMesh& mesh : list.meshes) {
        mesh.found = meshCache.find(mesh.mesh, frame);
        if (!mesh.found.waits) {
            continue;
        }

        // The materials of the submeshes follow the mesh as it is, so the last content stands for it only while it has as many.
        const bool stands = mesh.found.mesh && mesh.found.mesh->submeshes == mesh.mesh.getSubmeshes(mesh.mesh.getLoadedLevel()).size();
        if (stands ? !follows && !once : !follows || !mesh.mesh.isDynamic()) {
            found = false;
            continue;
        }

        if (!stands) {
            mesh.found = {};
        }
    }

    return found;
}

bool TraceScene3D::followMaterials() {
    bool same = true;
    for (SceneMaterial& entry : shown.materials) {
        if (entry.version == entry.material.getVersion()) {
            continue;
        }

        const bool traced = TraceMaterials3D::traces(entry.material);
        same = same && traced == entry.traced;
        entry.version = entry.material.getVersion();
        entry.traced = traced;
        materialsChanged = true;
    }

    return same;
}

std::uint32_t TraceScene3D::findOuterGroup(const RenderWorld3D& world, std::uint32_t group) noexcept {
    const std::span<const LodGroups3D::Group> groups = world.getLodGroups().getGroups();
    while (groups[group].parent != LodGroups3D::kNone) {
        group = groups[group].parent;
    }

    return group;
}

// The finest level of a group of levels stands in the scene, so the other levels of a group whose finest one paths meet leave the view, as does an instance that shows only from a distance on, in the place of others that stand near.
void TraceScene3D::pickRoles(const RenderWorld3D& world, Listing& list) const {
    const RenderWorld3D::Instances instances = world.getInstances();
    const LodGroups3D& groups = world.getLodGroups();
    std::vector<std::uint8_t> tracedGroups(groups.getGroups().size(), 0);
    list.roles.assign(world.size(), Role::Drawn);
    for (std::size_t place = 0; place < world.size(); ++place) {
        if (!isTraceable(instances, place) || !groups.isDetailed(instances.slots[place]) || instances.drawDistances[place].x > 0.0F) {
            continue;
        }

        const std::shared_ptr<const TraceMesh3D>& mesh = list.meshes[list.meshPlaces[place]].found.mesh;
        const std::size_t submeshes = instances.meshes[place].getSubmeshes(instances.meshes[place].getLoadedLevel()).size();
        const auto surfaces = std::span<const std::uint32_t>(list.entries).subspan(list.firstEntries[place], submeshes);
        const bool shows = std::ranges::any_of(surfaces, [&list](std::uint32_t record) { return record != 0 && list.materials[record - 1].traced; });
        if (!mesh || mesh->triangles.empty() || !shows) {
            continue;
        }

        list.roles[place] = Role::Traced;
        if (const LodGroups3D::Member* const member = instances.getMember(place)) {
            tracedGroups[findOuterGroup(world, member->group)] = 1;
        }
    }

    for (std::size_t place = 0; place < world.size(); ++place) {
        const LodGroups3D::Member* const member = instances.getMember(place);
        const bool coarse = member != nullptr && !groups.isDetailed(instances.slots[place]) && tracedGroups[findOuterGroup(world, member->group)] != 0;
        if (coarse || instances.drawDistances[place].x > 0.0F) {
            list.roles[place] = Role::StoodFor;
        }
    }
}

bool TraceScene3D::layMeshes(const Listing& list, std::size_t instanceCount, bool follows) {
    // A tree over the instances holds fewer than two nodes for each of them.
    const bool grows = instanceCount * 2 > worldNodes || (follows && regionCount == 1 && !single);
    if (!grows) {
        freeMeshes(list);
        for (const SceneMesh& mesh : list.meshes) {
            addMesh(mesh);
        }

        if (hasRoom(laidExtent)) {
            return true;
        }
    }

    // A camera that traces its paths needs one region alone, so a device without room for two still traces a world that a grid of light probes follows.
    const bool pair = follows || regionCount > 1;
    const bool laysPair = pair && layAnew(list, instanceCount, 2, follows);
    single = pair && !laysPair;
    return laysPair || layAnew(list, instanceCount, 1, follows);
}

// The regions have room for a world that grows, unless the device has none for that much, and a mesh whose vertices the app writes has room for its next content beside the one that the scene shows.
bool TraceScene3D::layAnew(const Listing& list, std::size_t instanceCount, std::size_t regions, bool follows) {
    if (instanceCount * 2 > worldNodes || regions != regionCount) {
        const std::size_t roomy = std::bit_ceil(std::max(instanceCount * 2, kFirstWorldNodes));
        worldNodes = fits(roomy / 2 * regions * kPlaceVectors) ? roomy : instanceCount * 2;
        regionCount = regions;
    }

    standing = false;
    region = 0;
    uploading = {};
    waiting.clear();
    laid.clear();
    laidPlaces.clear();
    laidExtent = {.nodes = regionCount * worldNodes};
    Extent roomy;
    for (const SceneMesh& mesh : list.meshes) {
        addMesh(mesh);
        if (follows && mesh.found.mesh && mesh.mesh.isDynamic()) {
            const Extent next = measure(mesh);
            roomy = {.nodes = roomy.nodes + next.nodes, .triangles = roomy.triangles + next.triangles, .points = roomy.points + next.points};
        }
    }

    const std::size_t places = regionCount * (worldNodes / 2) * kPlaceVectors;
    if (!fits(laidExtent) || !fits(places)) {
        waiting.clear();
        laid.clear();
        laidPlaces.clear();
        regionCount = 0;
        worldNodes = 0;
        return false;
    }

    roomy = {.nodes = roomy.nodes + laidExtent.nodes, .triangles = roomy.triangles + laidExtent.triangles, .points = roomy.points + laidExtent.points};
    const Extent& room = fits(roomy) ? roomy : laidExtent;
    reserve(Part::Nodes, room.nodes * TraceMesh3D::kNodeVectors);
    reserve(Part::Triangles, room.triangles);
    reserve(Part::Points, room.points);
    reserve(Part::Details, room.points * TraceMesh3D::kDetailVectors);
    reserve(Part::Places, places);
    return true;
}

// The places of the contents that neither the scene that stands nor the next one names are free, whether the buffers hold those contents by now or not.
void TraceScene3D::freeMeshes(const Listing& list) {
    named.assign(laid.size(), 0);
    // clang-format off
    const auto keep = [this](const Listing& names) {
        for (const SceneMesh& mesh : names.meshes) {
            if (const auto found = laidPlaces.find(mesh.found.revision); found != laidPlaces.end()) {
                named[found->second] = 1;
            }
        }
    };
    // clang-format on
    keep(list);
    if (standing) {
        keep(shown);
    }

    if (!waiting.empty() && named[waiting.front()] == 0) {
        uploading = {};
    }

    std::erase_if(waiting, [this](std::size_t place) { return named[place] == 0; });
    for (std::size_t place = 0; place < laid.size(); ++place) {
        if (named[place] == 0 && laid[place].revision != 0) {
            laidPlaces.erase(laid[place].revision);
            laid[place].revision = 0;
            laid[place].mesh.reset();
        }
    }
}

// The tree over the triangles of a mesh that the app bends in every frame takes a few nodes more or fewer each time, so its place has room for some more.
TraceScene3D::Extent TraceScene3D::measure(const SceneMesh& mesh) noexcept {
    const TraceMesh3D& content = *mesh.found.mesh;
    const std::size_t nodes = content.nodes.size() / TraceMesh3D::kNodeVectors;
    return {.nodes = mesh.mesh.isDynamic() ? nodes + nodes / 4 : nodes, .triangles = content.triangles.size(), .points = content.points.size()};
}

void TraceScene3D::addMesh(const SceneMesh& mesh) {
    const TraceMeshes3D::Found& found = mesh.found;
    if (!found.mesh || findLaid(found.revision) != nullptr) {
        return;
    }

    const Extent content{.nodes = found.mesh->nodes.size() / TraceMesh3D::kNodeVectors, .triangles = found.mesh->triangles.size(), .points = found.mesh->points.size()};
    auto place = std::ranges::find_if(laid, [&content](const LaidMesh& held) { return held.revision == 0 && held.room.holds(content); });
    if (place == laid.end()) {
        const Extent room = measure(mesh);
        const LaidMesh next{.firstNode = static_cast<std::uint32_t>(laidExtent.nodes), .firstTriangle = static_cast<std::uint32_t>(laidExtent.triangles), .firstPoint = static_cast<std::uint32_t>(laidExtent.points), .room = room};
        place = laid.insert(laid.end(), next);
        laidExtent = {.nodes = laidExtent.nodes + room.nodes, .triangles = laidExtent.triangles + room.triangles, .points = laidExtent.points + room.points};
    }

    place->revision = found.revision;
    place->mesh = found.mesh;
    const auto index = static_cast<std::size_t>(place - laid.begin());
    laidPlaces.emplace(found.revision, index);
    waiting.push_back(index);
}

const TraceScene3D::LaidMesh* TraceScene3D::findLaid(std::uint64_t content) const noexcept {
    const auto found = laidPlaces.find(content);
    return found != laidPlaces.end() ? &laid[found->second] : nullptr;
}

bool TraceScene3D::hasRoom(const Extent& extent) const noexcept {
    return extent.nodes * TraceMesh3D::kNodeVectors <= getRoom(Part::Nodes) && extent.triangles <= getRoom(Part::Triangles) && extent.points <= getRoom(Part::Points) && extent.points * TraceMesh3D::kDetailVectors <= getRoom(Part::Details);
}

bool TraceScene3D::fits(const Extent& extent) const noexcept {
    return fits(extent.nodes * TraceMesh3D::kNodeVectors) && fits(extent.triangles) && fits(extent.points * TraceMesh3D::kDetailVectors);
}

void TraceScene3D::placeInstances(const RenderWorld3D& world, const Listing& list, std::size_t instanceCount) {
    const RenderWorld3D::Instances instances = world.getInstances();
    const auto firstEntry = static_cast<std::uint32_t>((list.materials.size() + 1) * TraceMaterials3D::kVectors * std::tuple_size_v<Words>);
    std::vector<Instance> listing;
    listing.reserve(instanceCount);
    for (std::size_t place = 0; place < list.roles.size(); ++place) {
        if (list.roles[place] != Role::Traced) {
            continue;
        }

        const TraceMeshes3D::Found& found = list.meshes[list.meshPlaces[place]].found;
        Instance instance{
            .transform = instances.transforms[place],
            .tint = instances.tints[place],
            .box = found.mesh->box,
            .root = findLaid(found.revision)->firstNode,
            .entry = firstEntry + list.firstEntries[place],
            .flags = (instances.castsShadows[place] != 0 ? kCastsShadows : 0U) | (instances.receivesShadows[place] != 0 ? kReceivesShadows : 0U) | (instances.shadowOnly[place] != 0 ? kShadowOnly : 0U),
            .layers = instances.layers[place],
            .place = static_cast<std::uint32_t>(place),
            .content = found.revision,
        };

        const RenderWorld3D::Batch& batch = instances.batches[place];
        if (!batch.batched) {
            listing.push_back(instance);
            continue;
        }

        const Copies3D& copies = batch.copies;
        for (std::size_t copy = 0; copy < copies.transforms.size(); ++copy) {
            if (copies.isVisible(copy)) {
                instance.transform = instances.transforms[place] * copies.transforms[copy];
                instance.copyTint = copies.tints.empty() ? math::Color::white() : copies.tints[copy];
                listing.push_back(instance);
            }
        }
    }

    // clang-format off
    jobs.run([listing = std::move(listing)] { return buildTree(listing); }, [this, expected = generation](core::Result<Tree> tree) {
        if (expected != generation || !draft) {
            return;
        }

        if (!tree.isOk()) {
            refuse(std::format("The instances of this world could not be arranged for rays. {}", tree.getFailure().message));
            return;
        }

        draft->tree = std::move(tree).getValue();
    }, {.owner = owner.getLifetime()});
    // clang-format on
}

// An instance that its matrix squashes flat has no space that a ray turns into, so it stays out.
TraceScene3D::Tree TraceScene3D::buildTree(std::span<const Instance> instances) {
    std::vector<std::uint32_t> kept;
    std::vector<math::Box3D> boxes;
    kept.reserve(instances.size());
    boxes.reserve(instances.size());
    for (std::size_t index = 0; index < instances.size(); ++index) {
        if (instances[index].transform.isInvertible()) {
            kept.push_back(static_cast<std::uint32_t>(index));
            boxes.push_back(instances[index].box.transformed(instances[index].transform));
        }
    }

    spatial3d::BvhNodes3D nodes;
    std::vector<std::uint32_t> order;
    nodes.build(boxes, order);
    Tree tree{.depth = nodes.getDepth()};
    TraceMesh3D::writeNodes(nodes, 0, tree.nodes);
    tree.places.reserve(order.size() * kPlaceVectors);
    tree.placed.reserve(order.size());
    for (const std::uint32_t place : order) {
        const Instance& instance = instances[kept[place]];
        tree.placed.push_back({.box = boxes[place], .digest = digest(instance), .place = instance.place});
        const math::Mat4 inverse = instance.transform.getAffineInverse();
        const math::Color tint = instance.tint.getLinear() * instance.copyTint.getLinear();
        for (std::size_t row = 0; row < 3; ++row) {
            tree.places.push_back(pack(inverse.getRow(row)));
        }

        tree.places.push_back({instance.root, instance.entry, instance.flags, instance.layers});
        for (std::size_t row = 0; row < 3; ++row) {
            tree.places.push_back(pack(instance.transform.getRow(row)));
        }

        tree.places.push_back(pack({tint.r, tint.g, tint.b, tint.a}));
    }

    return tree;
}

std::uint64_t TraceScene3D::digest(const Instance& instance) noexcept {
    core::Fnv1a<std::uint64_t> found;
    for (const float value : instance.transform.values) {
        found.mix(std::bit_cast<std::uint32_t>(value));
    }

    for (const math::Color& tint : {instance.tint, instance.copyTint}) {
        for (const float value : {tint.r, tint.g, tint.b, tint.a}) {
            found.mix(std::bit_cast<std::uint32_t>(value));
        }
    }

    found.mix(instance.content);
    found.mix(instance.flags);
    found.mix(instance.layers);
    return found.getValue();
}

// A change of a material reaches the digests of the instances that wear it alone.
std::span<const TraceScene3D::Surface> TraceScene3D::getSurfaces() {
    if (surfacesRevision == revision) {
        return shownSurfaces;
    }

    surfacesRevision = revision;
    materialDigests.assign(shown.roles.size(), 0);
    for (std::size_t place = 0; place < shown.roles.size(); ++place) {
        if (shown.roles[place] != Role::Traced) {
            continue;
        }

        core::Fnv1a<std::uint64_t> digest;
        const std::size_t submeshes = shown.meshes[shown.meshPlaces[place]].found.mesh->submeshes;
        for (const std::uint32_t record : std::span<const std::uint32_t>(shown.entries).subspan(shown.firstEntries[place], submeshes)) {
            const SceneMaterial* const worn = record > 0 ? &shown.materials[record - 1] : nullptr;
            digest.mix(worn != nullptr ? worn->material.getId() : 0U);
            digest.mix(worn != nullptr ? worn->version : 0U);
        }

        materialDigests[place] = digest.getValue();
    }

    shownSurfaces.clear();
    for (const Placed& placed : shownPlaces) {
        core::Fnv1a<std::uint64_t> digest(placed.digest);
        digest.mix(materialDigests[placed.place]);
        shownSurfaces.push_back({.box = placed.box, .digest = digest.getValue()});
    }

    return shownSurfaces;
}

void TraceScene3D::upload() {
    std::size_t budget = kUploadVectors;
    if (draft && draft->tree) {
        int deepest = 0;
        for (const SceneMesh& mesh : draft->list.meshes) {
            deepest = std::max(deepest, mesh.found.mesh ? mesh.found.mesh->depth : 0);
        }

        if (draft->tree->depth + deepest > kMaxDepth) {
            refuse(std::format("The surfaces of this world lie too close together for rays, which go through at most {} levels of boxes. Split its largest mesh, or spread or remove the instances that lie on top of each other.", kMaxDepth));
            return;
        }

        // A world whose every instance is squashed flat leaves no node for a ray to start at.
        if (draft->tree->nodes.empty()) {
            finishDraft();
            return;
        }

        budget -= uploadTree(budget);
    }

    if (budget > 0) {
        uploadMeshes(budget);
    }

    if (draft && draft->uploaded && waiting.empty()) {
        finishDraft();
    }
}

std::size_t TraceScene3D::uploadTree(std::size_t budget) {
    Draft& next = *draft;
    const Tree& tree = *next.tree;
    const std::size_t start = next.written;
    const std::size_t end = std::min(start + budget - budget % TraceMesh3D::kNodeVectors, tree.nodes.size() + tree.places.size());
    const std::size_t firstNode = next.region * worldNodes;
    const std::size_t firstPlace = next.region * (worldNodes / 2);
    if (start < tree.nodes.size()) {
        const std::size_t last = std::min(end, tree.nodes.size());
        scratch.assign(tree.nodes.begin() + static_cast<std::ptrdiff_t>(start), tree.nodes.begin() + static_cast<std::ptrdiff_t>(last));
        moveLinks(scratch, firstNode, firstPlace);
        write(Part::Nodes, firstNode * TraceMesh3D::kNodeVectors + start, scratch);
    }

    if (end > tree.nodes.size()) {
        const std::size_t first = std::max(start, tree.nodes.size()) - tree.nodes.size();
        write(Part::Places, firstPlace * kPlaceVectors + first, std::span(tree.places).subspan(first, end - tree.nodes.size() - first));
    }

    next.written = end;
    if (end == tree.nodes.size() + tree.places.size()) {
        next.surfaces = std::move(next.tree->placed);
        next.tree.reset();
        next.uploaded = true;
    }

    return end - start;
}

void TraceScene3D::uploadMeshes(std::size_t budget) {
    Upload& at = uploading;
    while (budget > 0 && !waiting.empty()) {
        LaidMesh& mesh = laid[waiting.front()];
        if (at.part == kMeshParts.size()) {
            mesh.mesh.reset();
            waiting.pop_front();
            at = {};
            continue;
        }

        const Part part = kMeshParts[at.part];
        const std::span<const Words> rest = std::span<const Words>(getVectors(*mesh.mesh, part)).subspan(at.vector);
        if (rest.empty()) {
            at = {.part = at.part + 1};
            continue;
        }

        // The upload takes whole nodes, whose links read the count beside them.
        const std::size_t room = part == Part::Nodes ? budget - budget % TraceMesh3D::kNodeVectors : budget;
        const std::size_t count = std::min(rest.size(), room);
        if (count == 0) {
            return;
        }

        const std::array<std::size_t, kMeshParts.size()> starts{mesh.firstNode * TraceMesh3D::kNodeVectors, mesh.firstTriangle, mesh.firstPoint, mesh.firstPoint * TraceMesh3D::kDetailVectors};
        copyVectors(mesh, part, rest.first(count));
        write(part, starts[at.part] + at.vector, scratch);
        at.vector += count;
        budget -= count;
    }

    // The vectors of the largest upload leave with a scene that no change follows.
    if (waiting.empty() && !draft && !stale) {
        scratch = {};
    }
}

// The first vector of a node ends with its link, and the second one with the count of its leaf, which is 0 for a node whose link names a child.
void TraceScene3D::moveLinks(std::span<Words> nodes, std::size_t firstNode, std::size_t firstLeaf) noexcept {
    for (std::size_t node = 0; node + 1 < nodes.size(); node += TraceMesh3D::kNodeVectors) {
        const bool leaf = nodes[node + 1][3] != 0;
        nodes[node][3] += static_cast<std::uint32_t>(leaf ? firstLeaf : firstNode);
    }
}

void TraceScene3D::copyVectors(const LaidMesh& mesh, Part part, std::span<const Words> vectors) {
    scratch.assign(vectors.begin(), vectors.end());
    if (part == Part::Nodes) {
        moveLinks(scratch, mesh.firstNode, mesh.firstTriangle);
    }

    if (part == Part::Triangles) {
        for (Words& triangle : scratch) {
            triangle[0] += mesh.firstPoint;
            triangle[1] += mesh.firstPoint;
            triangle[2] += mesh.firstPoint;
        }
    }
}

// The paths of a view start over by the hash of its own lights, so the light that one view sees never holds up the image of another.
bool TraceScene3D::writeRecords(std::span<const std::span<const lighting3d::Light3D>> seenLights, math::Vec3 offset) {
    bool lightsChanged = lightLists.size() != seenLights.size();
    lightLists.resize(seenLights.size());
    for (std::size_t list = 0; list < lightLists.size(); ++list) {
        lightsChanged = makeLights(seenLights[list], offset, lightLists[list]) || lightsChanged;
    }

    if (!lightsChanged && !materialsChanged) {
        return true;
    }

    if (materialsChanged) {
        materialRecords.clear();
        const math::Vec3 start = WorldPattern3D::wrap(shown.origin);
        for (const SceneMaterial& entry : shown.materials) {
            materialRecords.add(entry.material, start);
        }

        if (!textures.setSources(materialRecords.getSources())) {
            refuse(std::format("The materials of this world read {} textures, and rays read at most {} on this device. Share textures between the materials.", materialRecords.getSources().size(), device.getGpu().getCapabilities().maxArrayLayers));
            return false;
        }

        constexpr std::size_t kWords = std::tuple_size_v<Words>;
        entryRecords.assign((shown.entries.size() + kWords - 1) / kWords, Words{});
        for (std::size_t entry = 0; entry < shown.entries.size(); ++entry) {
            entryRecords[entry / kWords][entry % kWords] = shown.entries[entry];
        }
    }

    const std::vector<Words>& records = materialRecords.getRecords();
    std::size_t total = records.size() + entryRecords.size();
    for (LightList& list : lightLists) {
        list.lights.first = static_cast<std::uint32_t>(total);
        total += list.records.size();
    }

    if (!fits(total)) {
        refuse("This world has more materials than one buffer of this device holds, so rays cannot read them. Share materials between its instances.");
        return false;
    }

    // The lights follow the materials, so they move with every change of those.
    const bool renewed = reserve(Part::Records, total);
    if (materialsChanged || renewed) {
        write(Part::Records, 0, records);
        write(Part::Records, records.size(), entryRecords);
    }

    for (const LightList& list : lightLists) {
        write(Part::Records, list.lights.first, list.records);
    }

    revision += materialsChanged ? 1U : 0U;
    materialsChanged = false;
    return true;
}

// The lights that reach every point from every side come first, since the paths add them where they leave the world.
bool TraceScene3D::makeLights(std::span<const lighting3d::Light3D> seen, math::Vec3 offset, LightList& list) {
    using Type = lighting3d::Light3D::Type;
    nextLightRecords.clear();
    std::uint32_t surroundingCount = 0;
    for (const bool surrounding : {true, false}) {
        for (const lighting3d::Light3D& light : seen) {
            const bool everySide = light.type == Type::Ambient || light.type == Type::Hemisphere;
            if (everySide == surrounding && light.visible && light.intensity > 0.0F) {
                const std::array<Words, kLightVectors> record = makeLight(light, offset);
                nextLightRecords.insert(nextLightRecords.end(), record.begin(), record.end());
                surroundingCount += surrounding ? 1U : 0U;
            }
        }
    }

    if (nextLightRecords == list.records) {
        return false;
    }

    core::Fnv1a<std::uint64_t> digest;
    for (const Words& vector : nextLightRecords) {
        for (const std::uint32_t word : vector) {
            digest.mix(word);
        }
    }

    list.records.swap(nextLightRecords);
    list.lights.surrounding = surroundingCount;
    list.lights.count = static_cast<std::uint32_t>(list.records.size() / kLightVectors);
    list.lights.digest = digest.getValue();
    return true;
}

std::array<TraceScene3D::Words, TraceScene3D::kLightVectors> TraceScene3D::makeLight(const lighting3d::Light3D& light, math::Vec3 offset) noexcept {
    using Type = lighting3d::Light3D::Type;
    const float intensity = light.getStandardIntensity();
    const math::Color color = light.getLinearColor();
    math::Vec4 extra{0.0F, 0.0F, light.sourceRadius, 0.0F};
    if (light.type == Type::Spot) {
        const float outer = std::cos(light.outerConeAngle);
        const float spread = std::cos(light.innerConeAngle) - outer;
        extra.x = outer;
        extra.y = spread > 0.0F ? 1.0F / spread : std::numeric_limits<float>::max();
    } else if (light.type == Type::Directional) {
        extra.z = light.sourceAngle;
    } else if (light.type == Type::Ambient) {
        extra = {color.r * intensity, color.g * intensity, color.b * intensity, 0.0F};
    } else if (light.type == Type::Hemisphere) {
        lighting3d::Light3D below = light;
        below.color = light.groundColor;
        const math::Color ground = below.getLinearColor();
        extra = {ground.r * intensity, ground.g * intensity, ground.b * intensity, 0.0F};
    } else if (light.isArea()) {
        extra = math::Vec4::fromVec3(light.widthAxis * (light.size.x * 0.5F), light.size.y * 0.5F);
    }

    const float shadows = light.castsShadows ? light.shadowIntensity : 0.0F;
    return {
        pack(light.position + offset, static_cast<float>(light.type)), pack(light.direction, light.range), pack({color.r * intensity, color.g * intensity, color.b * intensity, light.specular}), pack(extra), Words{std::bit_cast<std::uint32_t>(shadows), light.layers, 0, 0},
    };
}

const std::vector<TraceScene3D::Words>& TraceScene3D::getVectors(const TraceMesh3D& mesh, Part part) noexcept {
    switch (part) {
    case Part::Nodes:
        return mesh.nodes;
    case Part::Triangles:
        return mesh.triangles;
    case Part::Points:
        return mesh.points;
    default:
        return mesh.details;
    }
}

TraceScene3D::Words TraceScene3D::pack(math::Vec3 vector, float last) noexcept {
    return pack(math::Vec4::fromVec3(vector, last));
}

TraceScene3D::Words TraceScene3D::pack(math::Vec4 vector) noexcept {
    return std::bit_cast<Words>(std::array{vector.x, vector.y, vector.z, vector.w});
}

bool TraceScene3D::fits(std::size_t vectors) const noexcept {
    return vectors * sizeof(Words) <= device.getGpu().getCapabilities().maxStorageBufferSize;
}

std::size_t TraceScene3D::getRoom(Part part) const noexcept {
    const graphics::Buffer& buffer = buffers[static_cast<std::size_t>(part)];
    return buffer.isValid() ? buffer.getSize() / sizeof(Words) : 0;
}

bool TraceScene3D::reserve(Part part, std::size_t vectors) {
    graphics::Buffer& buffer = buffers[static_cast<std::size_t>(part)];
    const std::size_t bytes = std::max<std::size_t>(vectors, 1) * sizeof(Words);
    if (buffer.isValid() && buffer.getSize() >= bytes) {
        return false;
    }

    const std::size_t most = device.getGpu().getCapabilities().maxStorageBufferSize / sizeof(Words) * sizeof(Words);
    const std::size_t grown = buffer.isValid() ? buffer.getSize() * 2 : bytes;
    buffer = device.createBuffer(std::min(std::max(bytes, grown), most), {.usage = {.storage = true}, .update = graphics::Buffer::Update::Dynamic, .label = "haylen-paths3d", .announcesLoss = false});
    return true;
}

void TraceScene3D::write(Part part, std::size_t vector, std::span<const Words> words) {
    if (!words.empty()) {
        device.writeBuffer(buffers[static_cast<std::size_t>(part)], vector * sizeof(Words), std::as_bytes(words));
    }
}

} // namespace haylen::graphics3d
