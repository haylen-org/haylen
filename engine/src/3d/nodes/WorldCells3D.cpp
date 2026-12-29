#include "haylen/3d/nodes/WorldCells3D.hpp"

#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "haylen/3d/nodes/NodeProperties3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/nodes/ComponentTypes.hpp"
#include "haylen/nodes/Dimension.hpp"
#include "haylen/nodes/MissingNode.hpp"
#include "haylen/nodes/NodeSerializer.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "haylen/nodes/Prefab.hpp"

namespace haylen::nodes3d {

WorldCells3D::WorldCells3D(nodes::NodesPlugin& nodesPlugin, assets::Manager& manager, NodeTree3D& target, const Options& value) : plugin(nodesPlugin), assets(manager), tree(target.weak_from_this()), options(value) {
    checkOptions(value);
    if (value.parent.isValid() && &value.parent.getTree() != &target) {
        throw std::invalid_argument("The parent of the cells of a world must be a node of the tree that holds them.");
    }

    const NodeProperties3D properties{.name = "cells"};
    if (value.parent.isValid()) {
        root = target.add(value.parent, properties);
    } else {
        root = target.add(properties);
        base = target.getOrigin();
    }

    // clang-format off
    shifting = target.originShifting.connect([this] {
        if (root.isValid()) {
            heldPosition = root.getPosition();
        }
    });
    shifted = target.originShifted.connect([this](const OriginShift3D& shift) { followOrigin(shift); }, {.priority = NodeTree3D::kCellsPriority});
    // clang-format on
}

WorldCells3D::~WorldCells3D() {
    shifting.disconnect();
    shifted.disconnect();
}

// A state that the tree went back to brings the nodes as they stood, so only the point that the root stands for is found again. A root under a node of the app moves with that node.
void WorldCells3D::followOrigin(const OriginShift3D& shift) {
    if (!root.isValid() || root.getParent().isValid()) {
        return;
    }

    base += unturn(root.getRotation(), shift.offset);
    if (shift.restored) {
        return;
    }

    root.setPosition(heldPosition);
    for (const std::unique_ptr<Entry>& entry : entries) {
        if (entry->place.isValid()) {
            entry->place.setPosition(getPlace(*entry));
        }
    }
}

math::DVec3 WorldCells3D::unturn(math::Quat rotation, math::DVec3 offset) noexcept {
    if (rotation == math::Quat{}) {
        return offset;
    }

    const double x = -static_cast<double>(rotation.x);
    const double y = -static_cast<double>(rotation.y);
    const double z = -static_cast<double>(rotation.z);
    const double w = rotation.w;
    const double scale = 2.0 / (x * x + y * y + z * z + w * w);

    // clang-format off
    const auto cross = [x, y, z](math::DVec3 value) { return math::DVec3{y * value.z - z * value.y, z * value.x - x * value.z, x * value.y - y * value.x}; };
    // clang-format on
    const math::DVec3 across = cross(offset);
    return offset + (across * w + cross(across)) * scale;
}

// Everything that the call still needs is local, since a listener of a node that goes may let go of the cells.
void WorldCells3D::destroy() {
    Node3D top = std::exchange(root, {});
    std::vector<std::string> groups = std::exchange(released, {});
    for (const auto& [name, holders] : std::exchange(groupHolders, {})) {
        groups.push_back(name);
    }

    entries.clear();
    places.clear();
    counts = {};
    doomed.clear();
    changes.clear();
    waiting.clear();
    building = 0;
    pending = 0;

    for (const std::string& group : groups) {
        assets.unloadGroup(group);
    }

    lifetime.end();
    if (top.isValid()) {
        top.destroy();
    }
}

void WorldCells3D::checkOptions(const Options& value) {
    if (!std::isfinite(value.loadDistance) || value.loadDistance < 0.0F || !(value.farDistance >= 0.0F) || !std::isfinite(value.unloadMargin) || value.unloadMargin < 0.0F) {
        throw std::invalid_argument("The distances of the cells of a world must be numbers of meters from 0 up, of which only the far distance may be infinite.");
    }

    if (value.maxLoads == 0) {
        throw std::invalid_argument("The cells of a world need room for at least one load at a time.");
    }

    if (!std::isfinite(value.retryDelay) || value.retryDelay < 0.0F || !std::isfinite(value.fadeDuration) || value.fadeDuration < 0.0F) {
        throw std::invalid_argument("The times of the cells of a world must be finite numbers of seconds from 0 up.");
    }
}

void WorldCells3D::checkCell(const Cell& cell) {
    if (cell.name.empty()) {
        throw std::invalid_argument("A cell of a world needs a name.");
    }

    const std::string subject = "The cell \"" + cell.name + "\"";
    if (!cell.prefab) {
        throw std::invalid_argument(subject + " needs a prefab.");
    }

    if (cell.prefab->getDimension() != nodes::Dimension::ThreeD || (cell.farPrefab && cell.farPrefab->getDimension() != nodes::Dimension::ThreeD)) {
        throw std::invalid_argument(subject + " takes prefabs of 3D alone.");
    }

    if (!cell.position.isFinite() || !cell.bounds.min.isFinite() || !cell.bounds.max.isFinite() || cell.bounds.isEmpty()) {
        throw std::invalid_argument(subject + " needs a finite position and finite bounds whose largest corner does not lie below the smallest one.");
    }

    if (cell.loadDistance && (!std::isfinite(*cell.loadDistance) || *cell.loadDistance < 0.0F)) {
        throw std::invalid_argument(subject + " needs a load distance in meters from 0 up.");
    }

    if (!(cell.farScreenSize >= 0.0F && cell.farScreenSize < 1.0F)) {
        throw std::invalid_argument(subject + " needs a far screen size from 0 to below 1.");
    }

    nodes::NodeSerializer::validateOverrides(cell.overrides);
}

void WorldCells3D::add(Cell cell) {
    if (!root.isValid()) {
        throw std::logic_error("The cells of the world are gone, so they take no cell anymore.");
    }

    checkCell(cell);
    if (contains(cell.name)) {
        throw std::invalid_argument("The world already has a cell named \"" + cell.name + "\".");
    }

    if (entries.size() >= kMaxCells) {
        throw std::length_error("A world holds up to " + std::to_string(kMaxCells) + " cells.");
    }

    // A group that is not defined throws here instead of at the first load.
    if (!cell.group.empty()) {
        static_cast<void>(assets.getGroupProgress(cell.group));
    }

    auto entry = std::make_unique<Entry>();
    cell.rotation = cell.rotation.getNormalized();
    entry->area = cell.bounds.transformed(math::Mat4::compose({}, cell.rotation, {1.0F, 1.0F, 1.0F}));
    entry->cell = std::move(cell);
    places.emplace(entry->cell.name, entries.size());
    entries.push_back(std::move(entry));
    ++counts[static_cast<std::size_t>(State::Unloaded)];
}

bool WorldCells3D::remove(std::string_view name) {
    const auto found = places.find(std::string(name));
    if (found == places.end()) {
        return false;
    }

    // clang-format off
    run([this, found] {
        const std::size_t index = found->second;
        Entry& entry = *entries[index];
        giveUp(entry.content);
        giveUp(entry.far);
        dropContent(entry);
        entry.far = {};
        closePlace(entry);
        --counts[static_cast<std::size_t>(entry.state)];

        // Nobody hears of a cell that is gone.
        std::erase_if(changes, [&entry](const Change& change) { return change.name == entry.cell.name; });
        places.erase(found);
        if (index != entries.size() - 1) {
            entries[index] = std::move(entries.back());
            places.at(entries[index]->cell.name) = index;
        }

        entries.pop_back();
    });
    // clang-format on
    return true;
}

bool WorldCells3D::contains(std::string_view name) const {
    return places.contains(std::string(name));
}

std::vector<std::string> WorldCells3D::getNames() const {
    std::vector<std::string> names;
    names.reserve(entries.size());
    for (const std::unique_ptr<Entry>& entry : entries) {
        names.push_back(entry->cell.name);
    }

    return names;
}

WorldCells3D::Entry& WorldCells3D::require(std::string_view name) const {
    const auto found = places.find(std::string(name));
    if (found == places.end()) {
        throw std::invalid_argument("The world has no cell named \"" + std::string(name) + "\".");
    }

    return *entries[found->second];
}

WorldCells3D::State WorldCells3D::getState(std::string_view name) const {
    return require(name).state;
}

Node3D WorldCells3D::getNode(std::string_view name) const {
    return require(name).content.node;
}

const core::Json& WorldCells3D::getOverrides(std::string_view name) const {
    return require(name).cell.overrides;
}

void WorldCells3D::setOverrides(std::string_view name, core::Json value) {
    Entry& entry = require(name);
    nodes::NodeSerializer::validateOverrides(value);
    entry.cell.overrides = std::move(value);
}

void WorldCells3D::saveOverrides(std::string_view name) {
    Entry& entry = require(name);
    if (!entry.content.node.isValid()) {
        throw std::logic_error("The nodes of the cell \"" + entry.cell.name + "\" do not stand, so none of their changes can be kept.");
    }

    core::Json saved = nodes::NodeSerializer::save(entry.content.node);
    if (!saved.contains("prefab")) {
        throw std::logic_error("The cell \"" + entry.cell.name + "\" has a prefab made in code, which has no file to compare its nodes with. Keep its changes with overrides of your own.");
    }

    for (const char* key : {"dimension", "prefab", "prefabOptions"}) {
        saved.erase(key);
    }

    entry.cell.overrides = std::move(saved);
}

void WorldCells3D::setOptions(const Options& value) {
    checkOptions(value);
    const Node3D parent = options.parent;
    options = value;
    options.parent = parent;
}

void WorldCells3D::update(std::span<const math::Vec3> viewers, float deltaSeconds) {
    if (!root.isValid()) {
        destroy();
        throw std::logic_error("The cells of the world are gone, so nothing updates them anymore.");
    }

    if (!std::ranges::all_of(viewers, [](math::Vec3 viewer) { return viewer.isFinite(); })) {
        throw std::invalid_argument("The viewers of the cells of a world must be finite points.");
    }

    if (!std::isfinite(deltaSeconds) || deltaSeconds < 0.0F) {
        throw std::invalid_argument("The cells of a world move on by a finite number of seconds from 0 up.");
    }

    // A node above the cells that is scaled to nothing leaves no place to measure from, so the cells wait as they are until it has a size again.
    if (!root.getWorldMatrix().isInvertible()) {
        return;
    }

    // clang-format off
    run([this, viewers, deltaSeconds] {
        localViewers.clear();
        for (const math::Vec3 viewer : viewers) {
            localViewers.push_back(root.toLocal(viewer));
        }

        levelsType = plugin.getComponentTypes().find("haylen.lodGroup3d");
        pending = 0;
        for (const std::unique_ptr<Entry>& entry : entries) {
            advance(*entry, deltaSeconds);
        }
    });
    // clang-format on
}

void WorldCells3D::run(core::FunctionRef<void()> work) {
    if (working) {
        work();
        return;
    }

    // The world may have gone while a load of a cell was on its way.
    if (!root.isValid()) {
        destroy();
        return;
    }

    const core::Lifetime alive = lifetime.getLifetime();
    const std::shared_ptr<nodes::NodeTree> held = tree.lock();
    std::optional<nodes::NodeTree::HeldChildren> children;
    if (held) {
        children.emplace(*held);
    }

    {
        const WorkScope scope(working);
        work();
        startLoads();
    }

    if (!root.isValid()) {
        destroy();
        return;
    }

    if (children) {
        children->announce();
    }

    if (!alive.isEnded()) {
        conclude();
    }
}

// Each step leaves the list before it runs, since a listener may call the cells again, which concludes what remains, or end them.
void WorldCells3D::conclude() {
    const core::Lifetime alive = lifetime.getLifetime();
    while (!alive.isEnded() && !doomed.empty()) {
        Node3D node = std::move(doomed.back());
        doomed.pop_back();
        if (node.isValid()) {
            node.destroy();
        }
    }

    while (!alive.isEnded() && !released.empty()) {
        const std::string group = std::move(released.back());
        released.pop_back();
        if (!groupHolders.contains(group)) {
            assets.unloadGroup(group);
        }
    }

    while (!alive.isEnded() && !changes.empty()) {
        const Change change = std::move(changes.front());
        changes.erase(changes.begin());
        stateChanged.emit(change);
    }

    while (!alive.isEnded() && !waiting.empty() && isReady()) {
        const Waiting next = std::move(waiting.front());
        waiting.erase(waiting.begin());
        if (!next.owner.isEnded()) {
            next.done(getFailures());
        }
    }
}

float WorldCells3D::measure(const Entry& entry) const noexcept {
    const math::Vec3 place = getPlace(entry);
    float nearest = std::numeric_limits<float>::infinity();
    for (const math::Vec3 viewer : localViewers) {
        const math::Vec3 from = viewer - place;
        nearest = std::min(nearest, (entry.area.clamp(from) - from).getLengthSquared());
    }

    return std::sqrt(nearest);
}

bool WorldCells3D::isInReach(float distance, float reach, bool loaded) const noexcept {
    return std::isfinite(distance) && distance <= (loaded ? reach + options.unloadMargin : reach);
}

void WorldCells3D::advance(Entry& entry, float deltaSeconds) {
    using Stage = Part::Stage;
    forgetLost(entry);
    entry.distance = measure(entry);

    const bool farHeld = entry.far.stage == Stage::Building || entry.far.stage == Stage::Standing;
    const bool farNear = entry.cell.farPrefab && levelsType && isInReach(entry.distance, options.farDistance, farHeld);
    const bool contentHeld = entry.content.stage == Stage::Building || entry.state == State::Loaded;
    const bool near = isInReach(entry.distance, entry.cell.loadDistance.value_or(options.loadDistance), contentHeld);
    countDown(entry.far, farNear, deltaSeconds);
    countDown(entry.content, near, deltaSeconds);
    advanceContent(entry, near, deltaSeconds);
    advanceFar(entry, farNear);
    closePlace(entry);
}

void WorldCells3D::countDown(Part& part, bool wanted, float deltaSeconds) {
    part.due = wanted;
    if (part.stage == Part::Stage::Failed) {
        part.retry -= deltaSeconds;
        if (!wanted || part.retry <= 0.0F) {
            part.stage = Part::Stage::Absent;
        }
    }

    if (wanted && part.stage == Part::Stage::Absent) {
        ++pending;
    }
}

void WorldCells3D::advanceContent(Entry& entry, bool near, float deltaSeconds) {
    using Stage = Part::Stage;
    if (entry.content.stage != Stage::Standing) {
        if (!near) {
            giveUp(entry.content);
            entry.content.error.clear();
            releaseGroup(entry);
            setState(entry, State::Unloaded);
        }

        return;
    }

    if (near) {
        if (entry.state == State::Unloading) {
            showContent(entry, true);
            setState(entry, State::Loaded);
        }

        return;
    }

    // The nodes stay until a far view that is on its way can take their place.
    if (entry.state == State::Loaded) {
        if (!entry.far.due || entry.far.stage == Stage::Standing || entry.far.stage == Stage::Failed) {
            showContent(entry, false);
            entry.fade = 0.0F;
            setState(entry, State::Unloading);
        }

        return;
    }

    entry.fade = showsFar(entry) ? entry.fade + deltaSeconds : 0.0F;
    if (entry.fade >= options.fadeDuration) {
        dropContent(entry);
        setState(entry, State::Unloaded);
    }
}

// A far view that stands stays behind the nodes, which it takes the place of as they leave.
void WorldCells3D::advanceFar(Entry& entry, bool near) {
    if (near || (entry.far.stage == Part::Stage::Standing && entry.content.stage == Part::Stage::Standing)) {
        return;
    }

    giveUp(entry.far);
    if (entry.far.node.isValid()) {
        doomed.push_back(entry.far.node);
    }

    entry.far = {};
}

void WorldCells3D::forgetLost(Entry& entry) {
    if (entry.far.stage == Part::Stage::Standing && !entry.far.node.isValid()) {
        entry.far = {};
    }

    if (entry.content.stage == Part::Stage::Standing && !entry.content.node.isValid()) {
        dropContent(entry);
        setState(entry, State::Unloaded);
    }
}

void WorldCells3D::startLoads() {
    while (root.isValid() && pending > 0 && building < options.maxLoads) {
        Entry* next = nullptr;
        bool far = false;
        for (const std::unique_ptr<Entry>& entry : entries) {
            const bool farWaits = entry->far.due && entry->far.stage == Part::Stage::Absent;
            const bool contentWaits = entry->content.due && entry->content.stage == Part::Stage::Absent;
            if ((farWaits || contentWaits) && (next == nullptr || entry->distance < next->distance)) {
                next = entry.get();
                far = farWaits;
            }
        }

        if (next == nullptr) {
            pending = 0;
            return;
        }

        --pending;
        start(*next, far);
    }
}

void WorldCells3D::start(Entry& entry, bool far) {
    Part& part = far ? entry.far : entry.content;
    part.stage = Part::Stage::Building;
    part.build = std::make_unique<core::LifetimeSource>();
    ++building;
    if (!far) {
        setState(entry, State::Loading);
    }

    try {
        const std::string& group = entry.cell.group;
        if (far || group.empty()) {
            build(entry, far);
            return;
        }

        ++groupHolders[group];
        entry.holdsGroup = true;
        // clang-format off
        assets.preload(group, {}, [this, &entry](const std::vector<assets::Manager::GroupFailure>& failures) {
            run([this, &entry, &failures] {
                if (failures.empty()) {
                    build(entry, false);
                } else {
                    fail(entry, false, failures.front().describe());
                }
            });
        }, part.build->getLifetime());
        // clang-format on
    } catch (const std::exception& failure) {
        fail(entry, far, core::ExceptionText::describe(failure));
    }
}

// The build takes a copy of the prefab, so what it resolved of the files leaves the memory with the nodes.
void WorldCells3D::build(Entry& entry, bool far) {
    openPlace(entry);
    nodes::NodesPlugin::InstanceOptions instance{.parent = far ? entry.farPlace : entry.place, .owner = (far ? entry.far : entry.content).build->getLifetime()};
    if (!far) {
        instance.overrides = entry.cell.overrides;
        // clang-format off
        instance.onMissing = [name = entry.cell.name](const nodes::MissingNode& missing) {
            core::Log::warning("The changes of the cell \"{}\" name the node \"{}\", which its prefab does not hold, so the cell stands without them.", name, missing.path);
        };
        // clang-format on
    }

    auto prefab = std::make_shared<const nodes::Prefab>(far ? *entry.cell.farPrefab : *entry.cell.prefab);
    // clang-format off
    plugin.instantiateAsync(std::move(prefab), tree.lock(), std::move(instance), [this, &entry, far](const core::Result<nodes::Node>& node) {
        run([this, &entry, far, &node] { finish(entry, far, node); });
    });
    // clang-format on
}

// A build that was cancelled lost its place, so the next update starts it again.
void WorldCells3D::finish(Entry& entry, bool far, const core::Result<nodes::Node>& node) {
    if (!node.isOk() && node.getFailure().code != core::Failure::kCancelled) {
        fail(entry, far, node.getFailure().message);
        return;
    }

    Part& part = far ? entry.far : entry.content;
    giveUp(part);
    part.error.clear();
    if (node.isOk()) {
        part.node = Node3D::from(node.getValue());
        part.stage = Part::Stage::Standing;
    }

    if (far) {
        return;
    }

    if (node.isOk()) {
        showContent(entry, true);
        setState(entry, State::Loaded);
    } else {
        releaseGroup(entry);
        setState(entry, State::Unloaded);
    }
}

void WorldCells3D::fail(Entry& entry, bool far, const std::string& error) {
    Part& part = far ? entry.far : entry.content;
    giveUp(part);
    part.stage = Part::Stage::Failed;
    part.retry = options.retryDelay;

    // A cell that fails for the same reason again does not fill the log.
    if (part.error != error) {
        core::Log::warning("The {} of the cell \"{}\" did not load, so the cell tries again while a viewer is near. {}", far ? "far view" : "content", entry.cell.name, error);
        part.error = error;
    }

    if (!far) {
        releaseGroup(entry);
        setState(entry, State::Failed, error);
    }
}

void WorldCells3D::giveUp(Part& part) {
    if (part.stage == Part::Stage::Building) {
        part.build.reset();
        part.stage = Part::Stage::Absent;
        --building;
    }
}

void WorldCells3D::openPlace(Entry& entry) {
    const std::shared_ptr<nodes::NodeTree> held = tree.lock();
    auto& nodes = static_cast<NodeTree3D&>(*held);
    if (!entry.place.isValid()) {
        entry.place = nodes.add(root, {.name = entry.cell.name, .position = getPlace(entry), .rotation = entry.cell.rotation});
        if (levelsType) {
            // A group needs a size above 0 to hold a second level, and this one is smaller than anything that a view shows.
            const float size = std::max(entry.cell.farScreenSize, 1e-6F);
            entry.levels = entry.place.addComponent(levelsType, {{"screenSizes", {size}}, {"minLodLevel", 1}});
        }
    }

    if (entry.cell.farPrefab && levelsType && !entry.farPlace.isValid()) {
        entry.farPlace = nodes.add(entry.place, {.name = "far"});
        entry.farPlace.addComponent(levelsType, {{"lodGroupLevel", 1}});
    }
}

void WorldCells3D::closePlace(Entry& entry) {
    // clang-format off
    const auto holds = [](const Part& part) { return part.stage == Part::Stage::Building || part.stage == Part::Stage::Standing; };
    // clang-format on
    if (holds(entry.content) || holds(entry.far) || entry.place == Node3D{}) {
        return;
    }

    doomed.push_back(std::exchange(entry.place, {}));
    entry.farPlace = {};
    entry.levels = {};
}

void WorldCells3D::dropContent(Entry& entry) {
    if (entry.content.node.isValid()) {
        doomed.push_back(entry.content.node);
    }

    entry.content.node = {};
    entry.content.stage = Part::Stage::Absent;
    releaseGroup(entry);
}

void WorldCells3D::releaseGroup(Entry& entry) {
    if (!std::exchange(entry.holdsGroup, false)) {
        return;
    }

    const auto found = groupHolders.find(entry.cell.group);
    if (--found->second == 0) {
        groupHolders.erase(found);
        released.push_back(entry.cell.group);
    }
}

void WorldCells3D::showContent(Entry& entry, bool value) {
    if (entry.levels.isValid()) {
        entry.levels.set("minLodLevel", core::Variant::fromInteger(value ? 0 : 1));
    }
}

bool WorldCells3D::showsFar(const Entry& entry) {
    return !entry.levels.isValid() || entry.levels.get("lodLevel").to<std::int64_t>() > 0;
}

void WorldCells3D::setState(Entry& entry, State value, std::string error) {
    if (entry.state == value) {
        return;
    }

    --counts[static_cast<std::size_t>(entry.state)];
    ++counts[static_cast<std::size_t>(value)];
    entry.state = value;
    changes.push_back({.name = entry.cell.name, .state = value, .error = std::move(error)});
}

bool WorldCells3D::isReady() const noexcept {
    // clang-format off
    const auto awaited = [](const Part& part) { return part.due && (part.stage == Part::Stage::Absent || part.stage == Part::Stage::Building); };
    // clang-format on
    return std::ranges::none_of(entries, [&awaited](const std::unique_ptr<Entry>& entry) { return awaited(entry->content) || awaited(entry->far); });
}

float WorldCells3D::getProgress() const noexcept {
    std::size_t due = 0;
    std::size_t done = 0;
    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const Part* part : {&entry->content, &entry->far}) {
            due += part->due ? 1 : 0;
            done += part->due && (part->stage == Part::Stage::Standing || part->stage == Part::Stage::Failed) ? 1 : 0;
        }
    }

    return due == 0 ? 1.0F : static_cast<float>(done) / static_cast<float>(due);
}

std::vector<std::string> WorldCells3D::getFailures() const {
    std::vector<std::string> failures;
    for (const std::unique_ptr<Entry>& entry : entries) {
        for (const Part* part : {&entry->far, &entry->content}) {
            if (part->due && part->stage == Part::Stage::Failed) {
                failures.push_back(entry->cell.name + ": " + part->error);
            }
        }
    }

    return failures;
}

void WorldCells3D::whenReady(ReadyCallback done, core::Lifetime owner) {
    if (isReady()) {
        done(getFailures());
        return;
    }

    waiting.push_back({.done = std::move(done), .owner = std::move(owner)});
}

} // namespace haylen::nodes3d
