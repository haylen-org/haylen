#include "3d/graphics/TraceScene3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <format>
#include <limits>
#include <unordered_map>
#include <utility>

#include "haylen/3d/graphics/LodGroups3D.hpp"
#include "haylen/3d/spatial/BvhNodes.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"

namespace haylen::graphics3d {

TraceScene3D::TraceScene3D(graphics::Device& graphics, graphics::FrameComposer& frames, core::JobSystem& workers, const Shaders3D& packages, TraceMeshes3D& cache) noexcept : device(graphics), jobs(workers), meshCache(cache), textures(graphics, frames, packages) {}

bool TraceScene3D::canTrace(const gpu::Device::Capabilities& capabilities) noexcept {
    return capabilities.compute && capabilities.maxComputeStorageBuffers >= static_cast<int>(gpu::Device::kMaxStorageBuffers);
}

void TraceScene3D::update(const RenderWorld3D& world, std::span<const std::span<const lighting3d::Light3D>> seenLights, bool changed, std::uint64_t frame) {
    if (!canTrace(device.getGpu().getCapabilities())) {
        if (state != State::Unsupported) {
            refuse(std::format("Path tracing needs a device that runs compute programs with {} storage buffers, and this one does not.", gpu::Device::kMaxStorageBuffers));
        }

        return;
    }

    // A world that moves waits for a frame that leaves it as it is, since every image of it would start again.
    if (changed) {
        restart();
        return;
    }

    if (placed && !followMaterials()) {
        restart();
    }

    if (state == State::Unsupported) {
        if (!materialsChanged) {
            return;
        }

        restart();
    }

    if (!listed) {
        listMeshes(world);
    }

    if (!findMeshes(frame)) {
        return;
    }

    if (!placed) {
        listMaterials(world);
        pickRoles(world);
        std::size_t instanceCount = 0;
        const RenderWorld3D::Instances instances = world.getInstances();
        for (std::size_t place = 0; place < roles.size(); ++place) {
            const RenderWorld3D::Batch& batch = instances.batches[place];
            instanceCount += roles[place] == Role::Traced ? (batch.batched ? batch.shown : 1U) : 0U;
        }

        placed = true;
        if (instanceCount == 0) {
            state = State::Empty;
            return;
        }

        if (!layMeshes(instanceCount)) {
            refuse("The surfaces of this world take more memory than one buffer of this device holds. Path tracing needs fewer triangles or fewer copies.");
            return;
        }

        placeInstances(world, instanceCount);
    }

    if (state == State::Empty) {
        return;
    }

    upload();
    if (state == State::Unsupported || !writeRecords(seenLights)) {
        return;
    }

    if (state == State::Preparing && treeUploaded && !uploading) {
        state = State::Ready;
        ++revision;
    }
}

void TraceScene3D::renderTextures() {
    if (state == State::Ready) {
        textures.render();
    }
}

bool TraceScene3D::replaces(std::size_t place, const Material3D& material) const noexcept {
    const Role role = place < roles.size() ? roles[place] : Role::Drawn;
    return role == Role::StoodFor || (role == Role::Traced && TraceMaterials3D::traces(material));
}

void TraceScene3D::bind(gpu::Device::ComputeBindings& bindings) const {
    for (std::size_t part = 0; part < buffers.size(); ++part) {
        bindings.storageBuffers[part] = buffers[part].getGpuBuffer();
    }

    bindings.textures[kTextureSlot] = textures.getImage();
    bindings.samplers[kTextureSlot] = textures.getSampler();
}

void TraceScene3D::restart() noexcept {
    state = State::Preparing;
    listed = false;
    placed = false;
    treeUploaded = false;
    tree.reset();
    ++generation;
}

void TraceScene3D::refuse(std::string why) {
    reason = std::move(why);
    state = State::Unsupported;
    materialsChanged = false;
}

bool TraceScene3D::isTraceable(const RenderWorld3D::Instances& instances, std::size_t place) noexcept {
    const bool holdsShape = instances.palettes[place].empty() && instances.morphWeights[place].empty();
    const bool whole = instances.clips->countPlanes(instances.clipGroups[place], false) == 0;
    return instances.visible[place] != 0 && holdsShape && whole && !instances.splats[place] && !instances.batches[place].written;
}

void TraceScene3D::listMeshes(const RenderWorld3D& world) {
    const RenderWorld3D::Instances instances = world.getInstances();
    meshes.clear();
    meshPlaces.assign(world.size(), std::numeric_limits<std::uint32_t>::max());

    std::unordered_map<std::uint32_t, std::uint32_t> placesOfMeshes;
    for (std::size_t place = 0; place < world.size(); ++place) {
        if (!isTraceable(instances, place)) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const auto [known, added] = placesOfMeshes.try_emplace(mesh.getId(), static_cast<std::uint32_t>(meshes.size()));
        if (added) {
            meshes.push_back({.mesh = mesh});
        }

        meshPlaces[place] = known->second;
    }

    listed = true;
    placed = false;
}

void TraceScene3D::listMaterials(const RenderWorld3D& world) {
    const RenderWorld3D::Instances instances = world.getInstances();
    materials.clear();
    entries.clear();
    firstEntries.assign(world.size(), 0);

    std::unordered_map<std::uint32_t, std::uint32_t> placesOfMaterials;
    for (std::size_t place = 0; place < world.size(); ++place) {
        if (!isTraceable(instances, place)) {
            continue;
        }

        const Mesh3D& mesh = instances.meshes[place];
        const std::vector<Material3D>& held = instances.materials[place];
        firstEntries[place] = static_cast<std::uint32_t>(entries.size());
        for (const MeshData3D::Submesh& submesh : mesh.getSubmeshes(mesh.getLoadedLevel())) {
            if (held.empty()) {
                entries.push_back(0);
                continue;
            }

            // The record 0 belongs to the surfaces that no path meets, so the records of the materials count from 1.
            const Material3D& material = held[std::min<std::size_t>(submesh.material, held.size() - 1)];
            const auto [record, isNew] = placesOfMaterials.try_emplace(material.getId(), static_cast<std::uint32_t>(materials.size() + 1));
            if (isNew) {
                materials.push_back({.material = material, .version = material.getVersion(), .traced = TraceMaterials3D::traces(material)});
            }

            entries.push_back(record->second);
        }
    }

    materialsChanged = true;
}

bool TraceScene3D::findMeshes(std::uint64_t frame) {
    bool found = true;
    bool changed = false;
    for (SceneMesh& mesh : meshes) {
        TraceMeshes3D::Found content = meshCache.find(mesh.mesh, frame);
        found = found && !content.waits;
        if (!content.waits && content.revision != mesh.found.revision) {
            mesh.found = std::move(content);
            changed = true;
        }
    }

    // A mesh that changed may have other submeshes, whose materials the next list finds, and its content stays with the cache.
    if ((changed || !found) && placed) {
        restart();
    }

    return found && listed;
}

bool TraceScene3D::followMaterials() {
    bool same = true;
    for (SceneMaterial& entry : materials) {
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
void TraceScene3D::pickRoles(const RenderWorld3D& world) {
    const RenderWorld3D::Instances instances = world.getInstances();
    const LodGroups3D& groups = world.getLodGroups();
    std::vector<std::uint8_t> tracedGroups(groups.getGroups().size(), 0);
    roles.assign(world.size(), Role::Drawn);
    for (std::size_t place = 0; place < world.size(); ++place) {
        if (!isTraceable(instances, place) || !groups.isDetailed(instances.slots[place]) || instances.drawDistances[place].x > 0.0F) {
            continue;
        }

        const std::shared_ptr<const TraceMesh3D>& mesh = meshes[meshPlaces[place]].found.mesh;
        const std::size_t submeshes = instances.meshes[place].getSubmeshes(instances.meshes[place].getLoadedLevel()).size();
        const auto surfaces = std::span<const std::uint32_t>(entries).subspan(firstEntries[place], submeshes);
        const bool shows = std::ranges::any_of(surfaces, [this](std::uint32_t record) { return record != 0 && materials[record - 1].traced; });
        if (!mesh || mesh->triangles.empty() || !shows) {
            continue;
        }

        roles[place] = Role::Traced;
        if (const LodGroups3D::Member* const member = instances.getMember(place)) {
            tracedGroups[findOuterGroup(world, member->group)] = 1;
        }
    }

    for (std::size_t place = 0; place < world.size(); ++place) {
        const LodGroups3D::Member* const member = instances.getMember(place);
        const bool coarse = member != nullptr && !groups.isDetailed(instances.slots[place]) && tracedGroups[findOuterGroup(world, member->group)] != 0;
        if (coarse || instances.drawDistances[place].x > 0.0F) {
            roles[place] = Role::StoodFor;
        }
    }
}

bool TraceScene3D::layMeshes(std::size_t instanceCount) {
    // A tree over the instances holds fewer than two nodes for each of them.
    std::vector<std::uint64_t> held;
    held.reserve(meshes.size());
    for (const SceneMesh& mesh : meshes) {
        held.push_back(mesh.found.revision);
    }

    const bool grows = instanceCount * 2 > worldNodes;
    const std::size_t nodeRoom = grows ? std::bit_ceil(std::max(instanceCount * 2, kFirstWorldNodes)) : worldNodes;
    std::size_t nodes = nodeRoom;
    std::size_t triangles = 0;
    std::size_t points = 0;
    for (SceneMesh& mesh : meshes) {
        if (!mesh.found.mesh) {
            continue;
        }

        mesh.firstNode = static_cast<std::uint32_t>(nodes);
        mesh.firstTriangle = static_cast<std::uint32_t>(triangles);
        mesh.firstPoint = static_cast<std::uint32_t>(points);
        nodes += mesh.found.mesh->nodes.size() / TraceMesh3D::kNodeVectors;
        triangles += mesh.found.mesh->triangles.size();
        points += mesh.found.mesh->points.size();
        if (!fits(nodes * TraceMesh3D::kNodeVectors) || !fits(triangles) || !fits(points * TraceMesh3D::kDetailVectors)) {
            return false;
        }
    }

    if (!fits(nodes * TraceMesh3D::kNodeVectors) || !fits(instanceCount * kPlaceVectors)) {
        return false;
    }

    bool empty = reserve(Part::Nodes, nodes * TraceMesh3D::kNodeVectors);
    empty = reserve(Part::Triangles, triangles) || empty;
    empty = reserve(Part::Points, points) || empty;
    empty = reserve(Part::Details, points * TraceMesh3D::kDetailVectors) || empty;
    static_cast<void>(reserve(Part::Places, instanceCount * kPlaceVectors));
    if (empty || grows || held != laidMeshes) {
        uploading = Upload{};
    }

    worldNodes = nodeRoom;
    laidMeshes = std::move(held);
    return true;
}

void TraceScene3D::placeInstances(const RenderWorld3D& world, std::size_t instanceCount) {
    const RenderWorld3D::Instances instances = world.getInstances();
    const auto firstEntry = static_cast<std::uint32_t>((materials.size() + 1) * TraceMaterials3D::kVectors * std::tuple_size_v<Words>);
    std::vector<Instance> listing;
    listing.reserve(instanceCount);
    for (std::size_t place = 0; place < roles.size(); ++place) {
        if (roles[place] != Role::Traced) {
            continue;
        }

        const SceneMesh& mesh = meshes[meshPlaces[place]];
        Instance instance{
            .transform = instances.transforms[place],
            .tint = instances.tints[place],
            .box = mesh.found.mesh->box,
            .root = mesh.firstNode,
            .entry = firstEntry + firstEntries[place],
            .flags = (instances.castsShadows[place] != 0 ? kCastsShadows : 0U) | (instances.receivesShadows[place] != 0 ? kReceivesShadows : 0U) | (instances.shadowOnly[place] != 0 ? kShadowOnly : 0U),
            .layers = instances.layers[place],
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

    treeUploaded = false;
    // clang-format off
    jobs.run([listing = std::move(listing)] { return buildTree(listing); }, [this, expected = generation](core::JobSystem::Result<Tree> result) {
        if (expected != generation) {
            return;
        }

        if (!result.isOk()) {
            refuse(std::format("Path tracing could not arrange the instances of this world. {}", result.error));
            return;
        }

        tree = std::move(*result.value);
        treeWritten = 0;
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

    spatial3d::BvhNodes nodes;
    std::vector<std::uint32_t> order;
    nodes.build(boxes, order);
    Tree tree{.depth = nodes.getDepth()};
    TraceMesh3D::writeNodes(nodes, 0, tree.nodes);
    tree.places.reserve(order.size() * kPlaceVectors);
    for (const std::uint32_t place : order) {
        const Instance& instance = instances[kept[place]];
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

void TraceScene3D::upload() {
    std::size_t budget = kUploadVectors;
    if (tree) {
        int deepest = 0;
        for (const SceneMesh& mesh : meshes) {
            deepest = std::max(deepest, mesh.found.mesh ? mesh.found.mesh->depth : 0);
        }

        if (tree->depth + deepest > kMaxDepth) {
            refuse(std::format("The surfaces of this world lie too close together for path tracing, whose rays go through at most {} levels of boxes. Split its largest mesh, or spread or remove the instances that lie on top of each other.", kMaxDepth));
            return;
        }

        // A world whose every instance is squashed flat leaves no node for a ray to start at.
        if (tree->nodes.empty()) {
            state = State::Empty;
            return;
        }

        budget -= uploadTree(budget);
    }

    if (uploading && budget > 0) {
        uploadMeshes(budget);
    }
}

std::size_t TraceScene3D::uploadTree(std::size_t budget) {
    const std::size_t start = treeWritten;
    const std::size_t end = std::min(start + budget, tree->nodes.size() + tree->places.size());
    if (start < tree->nodes.size()) {
        const std::size_t last = std::min(end, tree->nodes.size());
        write(Part::Nodes, start, std::span(tree->nodes).subspan(start, last - start));
    }

    if (end > tree->nodes.size()) {
        const std::size_t first = std::max(start, tree->nodes.size()) - tree->nodes.size();
        write(Part::Places, first, std::span(tree->places).subspan(first, end - tree->nodes.size() - first));
    }

    treeWritten = end;
    if (end == tree->nodes.size() + tree->places.size()) {
        tree.reset();
        treeUploaded = true;
    }

    return end - start;
}

void TraceScene3D::uploadMeshes(std::size_t budget) {
    Upload& at = *uploading;
    while (budget > 0 && at.mesh < meshes.size()) {
        const SceneMesh& mesh = meshes[at.mesh];
        if (!mesh.found.mesh || at.part == kMeshParts.size()) {
            at = {.mesh = at.mesh + 1};
            continue;
        }

        const Part part = kMeshParts[at.part];
        const std::span<const Words> rest = std::span<const Words>(getVectors(*mesh.found.mesh, part)).subspan(at.vector);
        if (rest.empty()) {
            at = {.mesh = at.mesh, .part = at.part + 1};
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

    if (at.mesh == meshes.size()) {
        uploading.reset();
        scratch = {};
    }
}

// The first vector of a node ends with its link, and the second one with the count of its leaf, which is 0 for a node whose link names a child.
void TraceScene3D::copyVectors(const SceneMesh& mesh, Part part, std::span<const Words> vectors) {
    scratch.assign(vectors.begin(), vectors.end());
    if (part == Part::Nodes) {
        for (std::size_t node = 0; node + 1 < scratch.size(); node += TraceMesh3D::kNodeVectors) {
            const bool leaf = scratch[node + 1][3] != 0;
            scratch[node][3] += leaf ? mesh.firstTriangle : mesh.firstNode;
        }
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
bool TraceScene3D::writeRecords(std::span<const std::span<const lighting3d::Light3D>> seenLights) {
    bool lightsChanged = lightLists.size() != seenLights.size();
    lightLists.resize(seenLights.size());
    for (std::size_t list = 0; list < lightLists.size(); ++list) {
        lightsChanged = makeLights(seenLights[list], lightLists[list]) || lightsChanged;
    }

    if (!lightsChanged && !materialsChanged) {
        return true;
    }

    if (materialsChanged) {
        materialRecords.clear();
        for (const SceneMaterial& entry : materials) {
            materialRecords.add(entry.material);
        }

        if (!textures.setSources(materialRecords.getSources())) {
            refuse(std::format("The materials of this world read {} textures, and path tracing holds at most {} on this device. Share textures between the materials.", materialRecords.getSources().size(), device.getGpu().getCapabilities().maxArrayLayers));
            return false;
        }

        constexpr std::size_t kWords = std::tuple_size_v<Words>;
        entryRecords.assign((entries.size() + kWords - 1) / kWords, Words{});
        for (std::size_t entry = 0; entry < entries.size(); ++entry) {
            entryRecords[entry / kWords][entry % kWords] = entries[entry];
        }
    }

    const std::vector<Words>& records = materialRecords.getRecords();
    std::size_t total = records.size() + entryRecords.size();
    for (LightList& list : lightLists) {
        list.lights.first = static_cast<std::uint32_t>(total);
        total += list.records.size();
    }

    if (!fits(total)) {
        refuse("This world has more materials than one buffer of this device holds. Path tracing needs instances that share their materials.");
        return false;
    }

    // The lights follow the materials, so they move with every change of those.
    const bool empty = reserve(Part::Records, total);
    if (materialsChanged || empty) {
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
bool TraceScene3D::makeLights(std::span<const lighting3d::Light3D> seen, LightList& list) {
    using Type = lighting3d::Light3D::Type;
    nextLightRecords.clear();
    std::uint32_t surroundingCount = 0;
    for (const bool surrounding : {true, false}) {
        for (const lighting3d::Light3D& light : seen) {
            const bool everySide = light.type == Type::Ambient || light.type == Type::Hemisphere;
            if (everySide == surrounding && light.visible && light.intensity > 0.0F) {
                const std::array<Words, kLightVectors> record = makeLight(light);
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

std::array<TraceScene3D::Words, TraceScene3D::kLightVectors> TraceScene3D::makeLight(const lighting3d::Light3D& light) noexcept {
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
        pack(light.position, static_cast<float>(light.type)), pack(light.direction, light.range), pack({color.r * intensity, color.g * intensity, color.b * intensity, light.specular}), pack(extra), Words{std::bit_cast<std::uint32_t>(shadows), light.layers, 0, 0},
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
