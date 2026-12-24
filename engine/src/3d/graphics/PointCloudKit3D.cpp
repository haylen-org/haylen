#include "3d/graphics/PointCloudKit3D.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "3d/graphics/PointCloudBody3D.hpp"
#include "3d/graphics/PointCloudSource3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/PointCloudData3D.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::graphics3d {

PointCloudKit3D::PointCloudKit3D(graphics::Device& graphicsDevice, core::JobSystem& jobSystem, const Shaders3D& shaderPackages, std::size_t mostPoints) noexcept : device(&graphicsDevice), jobs(&jobSystem), shaders(&shaderPackages), maxPoints(mostPoints) {}

void PointCloudKit3D::stop() noexcept {
    lifetime.end();
    readings.clear();
    seen.clear();
    planned.clear();
    bodies.clear();
    clouds.clear();
    pool.resize(*device, 0);
    held.clear();
    meshes = {};
    device = nullptr;
    jobs = nullptr;
    shaders = nullptr;
}

void PointCloudKit3D::setMaxPoints(std::size_t value) noexcept {
    maxPoints = value;
    changed = true;
}

std::shared_ptr<PointNodes3D> PointCloudKit3D::getNodes(const std::shared_ptr<const PointCloudData3D>& data) {
    const auto found = std::ranges::find(held, data, &PointNodes3D::getData);
    if (found != held.end()) {
        return *found;
    }

    held.push_back(std::make_shared<PointNodes3D>(data));
    return held.back();
}

const Mesh3D& PointCloudKit3D::getMesh(std::size_t points) {
    const std::size_t blocks = PointPool3D::countBlocks(points);
    Mesh3D& mesh = meshes[static_cast<std::size_t>(std::countr_zero(blocks))];
    if (mesh.isValid()) {
        return mesh;
    }

    constexpr std::uint32_t kCorners = 4;
    const std::size_t quads = blocks * PointPool3D::kBlockPoints;
    MeshData3D data;
    data.positions.assign(quads * kCorners, math::Vec3{});
    data.colors.assign(quads * kCorners, math::Color::white());
    for (std::uint32_t corner = 0; corner < quads * kCorners; corner += kCorners) {
        data.indices.insert(data.indices.end(), {corner, corner + 1, corner + 3, corner, corner + 3, corner + 2});
    }

    // The points stand in the cube from 0 to 1, and the widest ones reach past it.
    mesh = Mesh3D::create(*device, data, {.contour = false});
    mesh.setBounds(math::Box3D{math::Vec3{}, math::Vec3{1.0F, 1.0F, 1.0F}}.expanded(PointCloudBody3D::kReach));
    return mesh;
}

std::size_t PointCloudKit3D::getMostTextures() const noexcept {
    const auto wanted = static_cast<std::size_t>(std::ceil(static_cast<double>(maxPoints) * kPoolRoom / static_cast<double>(PointPool3D::kTexturePoints)));
    const std::size_t fitting = device->getStreamingLimit() / kMemoryShare / PointPool3D::kTextureBytes;
    return std::clamp<std::size_t>(fitting, 1, std::max<std::size_t>(wanted, 1));
}

void PointCloudKit3D::see(std::shared_ptr<PointCloudBody3D> body, const PointPlanner3D::Sight& sight) {
    const std::uint64_t id = body->getId();
    seen.push_back({.body = std::move(body), .id = id, .place = seen.size(), .sight = sight});
}

bool PointCloudKit3D::isSameView() const noexcept {
    return std::ranges::equal(seen, planned, [](const Seen& left, const Seen& right) { return left.id == right.id && left.sight == right.sight; });
}

void PointCloudKit3D::update() {
    // The app may take the points of a cloud away after a view of the frame saw it.
    std::erase_if(seen, [](const Seen& view) { return view.body->getNodes() == nullptr; });
    if (seen.empty()) {
        return;
    }

    looked = true;
    std::ranges::sort(seen, {}, [](const Seen& view) { return std::pair(view.id, view.place); });
    if (!changed && isSameView()) {
        seen.clear();
        return;
    }

    changed = false;
    ++plan;
    gatherClouds();
    makePicks();
    placeNodes();
    showNodes();
    static_cast<void>(dropReadings());
    pool.send(*device);

    // A frame that copied as many nodes as it may goes on with the others in the next one, and so does one that found every read taken and then let some go.
    changed = copies >= kMaxCopies || (lacking && readings.size() < kMaxReads);
    std::swap(seen, planned);
    seen.clear();
    std::ranges::for_each(planned, [](Seen& view) { view.body.reset(); });
    bodies.clear();
    clouds.clear();
}

// Every view stands beside the other views of its cloud, so a cloud names them as one range once all of them are there.
void PointCloudKit3D::gatherClouds() {
    sights.clear();
    std::ranges::transform(seen, std::back_inserter(sights), &Seen::sight);
    for (std::size_t first = 0; first < seen.size();) {
        const std::uint64_t id = seen[first].id;
        std::size_t last = first + 1;
        while (last < seen.size() && seen[last].id == id) {
            ++last;
        }

        const std::shared_ptr<PointCloudBody3D>& body = seen[first].body;
        bodies.push_back(body);
        clouds.push_back({.octree = &body->getNodes()->getOctree(), .sights = std::span(sights).subspan(first, last - first), .pixelSpacing = body->getPixelSpacing(), .castsShadows = body->isCastingShadows()});
        first = last;
    }
}

void PointCloudKit3D::makePicks() {
    planner.plan(clouds, {.points = maxPoints, .blocks = getMostTextures() * PointPool3D::kPlannedBlocks}, picks);

    // The pool grows with what the views need and holds every pick before the first one makes another node leave.
    std::size_t blocks = 0;
    for (const PointPlanner3D::Pick& pick : picks) {
        PointNodes3D& nodes = *bodies[pick.cloud]->getNodes();
        blocks += PointPool3D::countBlocks(nodes.getOctree().getNodes()[pick.node].count);
        if (const std::uint32_t block = nodes.getBlock(pick.node); block != PointPool3D::kNone) {
            pool.use(block, plan);
        }
    }

    const std::size_t textures = (blocks + PointPool3D::kPlannedBlocks - 1) / PointPool3D::kPlannedBlocks;
    pool.resize(*device, std::max(pool.getTextureCount(), textures));
}

void PointCloudKit3D::placeNodes() {
    copies = 0;
    lacking = false;
    for (const PointPlanner3D::Pick& pick : picks) {
        const std::shared_ptr<PointNodes3D>& nodes = bodies[pick.cloud]->getNodes();
        if (nodes->getBlock(pick.node) == PointPool3D::kNone) {
            bring(nodes, pick.node);
        }
    }
}

void PointCloudKit3D::bring(const std::shared_ptr<PointNodes3D>& nodes, std::uint32_t node) {
    const PointCloudSource3D& source = nodes->getData()->getSource();
    const PointOctree3D::Node& target = nodes->getOctree().getNodes()[node];
    if (source.getFile().empty()) {
        if (copies < kMaxCopies) {
            scratch.resize(target.count * PointPacker3D::kPointBytes);
            source.read(target, scratch);
            copies += store(*nodes, node, scratch) ? 1U : 0U;
        }

        return;
    }

    const auto found = std::ranges::find_if(readings, [&nodes, node](const std::shared_ptr<Reading>& reading) { return reading->nodes == nodes && reading->node == node; });
    if (found != readings.end()) {
        Reading& reading = **found;
        reading.picked = plan;
        if (reading.arrived && store(*nodes, node, reading.bytes)) {
            nodes->setLoad(node, PointNodes3D::Load::None);
            readings.erase(found);
        }

        return;
    }

    if (nodes->getLoad(node) == PointNodes3D::Load::Failed) {
        return;
    }

    if (readings.size() == kMaxReads) {
        lacking = true;
        return;
    }

    nodes->setLoad(node, PointNodes3D::Load::Reading);
    readings.push_back(std::make_shared<Reading>(Reading{.nodes = nodes, .node = node, .bytes = std::vector<std::uint8_t>(target.count * PointPacker3D::kPointBytes), .picked = plan}));
    read(readings.back());
}

bool PointCloudKit3D::store(PointNodes3D& nodes, std::uint32_t node, std::span<const std::uint8_t> bytes) {
    std::uint32_t& block = nodes.getBlock(node);
    if (!pool.take(bytes.size() / PointPacker3D::kPointBytes, plan, block)) {
        return false;
    }

    pool.write(block, bytes);
    return true;
}

// The points go into the pool as they arrive, so a view that draws only every few frames finds them there.
void PointCloudKit3D::read(const std::shared_ptr<Reading>& reading) {
    // clang-format off
    jobs->run([reading]() -> std::optional<std::uint64_t> {
        try {
            const PointNodes3D& nodes = *reading->nodes;
            nodes.getData()->getSource().read(nodes.getOctree().getNodes()[reading->node], reading->bytes);
            return std::nullopt;
        } catch (const io::PackageReader::Waiting& missing) {
            return missing.getOffset();
        }
    }, [this, reading](const core::Result<std::optional<std::uint64_t>>& result) {
        if (!result.isOk()) {
            fail(*reading, result.getFailure().message);
            std::erase(readings, reading);
        } else if (result.getValue()) {
            reading->waitingAt = result.getValue();
            return;
        } else if (store(*reading->nodes, reading->node, reading->bytes)) {
            reading->nodes->setLoad(reading->node, PointNodes3D::Load::None);
            std::erase(readings, reading);
        } else {
            reading->arrived = true;
        }

        changed = true;
    }, {.owner = lifetime.getLifetime(), .pool = core::JobSystem::Pool::Io});
    // clang-format on
}

// The other nodes of the file may still load, and the log names the file once.
void PointCloudKit3D::fail(Reading& reading, const std::string& error) {
    if (!reading.nodes->hasFailed()) {
        core::Log::error("Some points of the cloud in \"{}\" did not load, so it draws without them. {}", reading.nodes->getData()->getSource().getFile(), error);
    }

    reading.nodes->setLoad(reading.node, PointNodes3D::Load::Failed);
}

// A read that a worker runs ends before its points may go, and one that waits for its bytes goes at once.
bool PointCloudKit3D::dropReadings() {
    // clang-format off
    const std::size_t dropped = std::erase_if(readings, [this](const std::shared_ptr<Reading>& reading) {
        const bool done = reading->arrived || reading->waitingAt.has_value();
        if (!done || reading->picked == plan) {
            return false;
        }

        reading->nodes->setLoad(reading->node, PointNodes3D::Load::None);
        return true;
    });
    // clang-format on
    return dropped > 0;
}

// A pick comes after its parent, so one pass finds the nodes that draw.
void PointCloudKit3D::showNodes() {
    drawn.assign(picks.size(), 0);
    children.assign(picks.size(), 0);
    waiting = false;
    for (std::size_t index = 0; index < picks.size(); ++index) {
        const PointPlanner3D::Pick& pick = picks[index];
        PointNodes3D& nodes = *bodies[pick.cloud]->getNodes();
        const bool root = pick.parent == PointPlanner3D::kNone;
        const bool here = nodes.getBlock(pick.node) != PointPool3D::kNone;
        drawn[index] = here && (root || drawn[pick.parent] != 0) ? 1 : 0;
        waiting = waiting || (root && !here && nodes.getLoad(pick.node) != PointNodes3D::Load::Failed);
        if (drawn[index] != 0 && !root) {
            children[pick.parent] |= static_cast<std::uint8_t>(1U << pick.octant);
        }
    }

    std::ranges::for_each(bodies, &PointCloudBody3D::beginNodes, [](const std::shared_ptr<PointCloudBody3D>& body) -> PointCloudBody3D& { return *body; });
    for (std::size_t index = 0; index < picks.size(); ++index) {
        if (drawn[index] != 0) {
            const PointPlanner3D::Pick& pick = picks[index];
            PointCloudBody3D& body = *bodies[pick.cloud];
            body.addNode({.node = pick.node, .block = body.getNodes()->getBlock(pick.node), .children = children[index]});
        }
    }

    for (const std::shared_ptr<PointCloudBody3D>& body : bodies) {
        body->endNodes();
    }
}

void PointCloudKit3D::beginFrame() {
    // A frame without a view of a cloud is a plan that picks nothing, so the clouds wait for nothing and the reads that wait for their bytes go.
    if (!std::exchange(looked, false) && !planned.empty()) {
        planned.clear();
        waiting = false;
        ++plan;
    }

    // Only this list still holds the nodes of data that no cloud shows and no read fills.
    // clang-format off
    std::erase_if(held, [this](const std::shared_ptr<PointNodes3D>& nodes) {
        if (nodes.use_count() > 1) {
            return false;
        }

        nodes->leave(pool);
        return true;
    });
    // clang-format on

    const std::size_t most = held.empty() ? 0 : getMostTextures();
    if (pool.getTextureCount() > most) {
        pool.resize(*device, most);
        changed = true;
    }
}

bool PointCloudKit3D::settle() {
    // The next frame lets go of the points of a cloud that ended with its last read.
    const bool dropped = dropReadings();
    const bool ended = std::ranges::any_of(held, [](const std::shared_ptr<PointNodes3D>& nodes) { return nodes.use_count() == 1; });
    bool moving = dropped || ended || (changed && !planned.empty());
    for (const std::shared_ptr<Reading>& reading : readings) {
        if (reading->waitingAt && !reading->nodes->getData()->getSource().isWaiting(*reading->waitingAt)) {
            reading->waitingAt.reset();
            read(reading);
        }

        moving = moving || (!reading->arrived && !reading->waitingAt);
    }

    return moving;
}

} // namespace haylen::graphics3d
