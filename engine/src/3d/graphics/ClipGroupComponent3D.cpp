#include "3d/graphics/ClipGroupComponent3D.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include "haylen/math/Mat3.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

ClipGroupComponent3D::ClipGroupComponent3D(core::TypeRegistry& types, LoadMaterial load) : ComponentType(types.add<Settings>()), pools(std::make_shared<Pools>()), loadMaterial(std::move(load)) {}

void ClipGroupComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    type.name("ClipGroupComponent3D");
    type.defaults();
    type.field<&Settings::planes>("planes", {.flags = saved});
    type.field<&Settings::mode>("mode", {.flags = saved});
    type.field<&Settings::shadows>("shadows", {.flags = saved});
    type.field<&Settings::cap>("cap", {.flags = {.serialize = true, .inspect = true, .asset = true}});
}

void ClipGroupComponent3D::setCap(const nodes::Component& component, const std::optional<Material3D>& material) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    static_cast<Pool&>(place.pool).setCap(place.index, material);
}

std::vector<nodes::ComponentType::Asset> ClipGroupComponent3D::getAssets(const core::Json& options) const {
    Settings settings;
    readOptions(&settings, options);
    return {{.path = settings.cap, .type = "material3d"}};
}

ClipGroupComponent3D::Pool* ClipGroupComponent3D::find(const nodes3d::NodeTree3D& tree) const noexcept {
    const auto found = std::ranges::find_if(pools->list, [&tree](const Pool* pool) { return &pool->getTree() == &tree; });
    return found != pools->list.end() ? *found : nullptr;
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> ClipGroupComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

ClipGroupComponent3D::Pool::Pool(const ClipGroupComponent3D& groupType, nodes3d::NodeTree3D& owner) : ComponentPool(groupType), pools(groupType.pools), loadMaterial(groupType.loadMaterial), tree(owner) {
    pools->list.push_back(this);
}

ClipGroupComponent3D::Pool::~Pool() {
    std::erase(pools->list, this);
    releaseAll();
}

void ClipGroupComponent3D::Pool::add(const nodes::Node& node) {
    entries.push_back({.node = nodes3d::Node3D::from(node)});
    bySlot[node.getIndex()] = entries.size() - 1;
    stale = true;
}

// What the group cut joins the group around it, if any, once the groups are made again.
void ClipGroupComponent3D::Pool::remove(std::size_t index) {
    if (attached) {
        attached->removeClipGroup(entries[index].group);
    }

    bySlot.erase(entries[index].node.getIndex());
    if (index != entries.size() - 1) {
        entries[index] = std::move(entries.back());
        bySlot[entries[index].node.getIndex()] = index;
    }

    entries.pop_back();
    stale = true;
}

void ClipGroupComponent3D::Pool::apply(std::size_t index) {
    Entry& entry = entries[index];
    const std::string& path = entry.settings.cap;
    if (path != entry.loadedCap) {
        std::optional<Material3D> cap;
        if (!path.empty()) {
            cap = loadMaterial(path);
            Material3D::checkClipCap(cap->getOptions());
        }

        entry.cap = std::move(cap);
        entry.loadedCap = path;
    }

    show(entry);
}

// A clone keeps a cap made in code, which no property of the component names.
void ClipGroupComponent3D::Pool::copy(std::size_t index, const nodes::Node& node) {
    add(node);
    Entry& made = entries.back();
    const Entry& copied = entries[index];
    made.settings = copied.settings;
    made.cap = copied.cap;
    made.loadedCap = copied.loadedCap;
}

// Only the property names the cap by a path, so a material made in code leaves the path empty.
void ClipGroupComponent3D::Pool::setCap(std::size_t index, const std::optional<Material3D>& material) {
    if (material) {
        Material3D::checkClipCap(material->getOptions());
    }

    Entry& entry = entries[index];
    entry.settings.cap.clear();
    entry.loadedCap.clear();
    entry.cap = material;
    show(entry);
}

void ClipGroupComponent3D::Pool::show(Entry& entry) {
    place(entry);
    ClipPlanes3D::check(entry.placed.planes);
    if (attached && attached->containsClipGroup(entry.group)) {
        attached->setClipGroup(entry.group, entry.placed);
    }
}

void ClipGroupComponent3D::Pool::run(nodes::Phase, const Batch&) {}

void ClipGroupComponent3D::Pool::prepare(const std::shared_ptr<RenderWorld3D>& world) {
    if (world != attached) {
        releaseAll();
        attached = world;
        stale = true;
    }

    if (attached && stale) {
        build();
    }
}

void ClipGroupComponent3D::Pool::sync(const std::shared_ptr<RenderWorld3D>& world) {
    prepare(world);
    if (!attached) {
        return;
    }

    if (std::ranges::any_of(entries, [this](const Entry& entry) { return find(entry.node.getParent()) != entry.placed.parent; })) {
        build();
    }

    for (Entry& entry : entries) {
        if (entry.node.getWorldMatrix() != entry.transform) {
            place(entry);
            attached->setClipGroup(entry.group, entry.placed);
        }
    }
}

// Every group leaves the one around it first, so groups that trade places never lie inside each other on the way.
void ClipGroupComponent3D::Pool::build() {
    for (Entry& entry : entries) {
        place(entry);
        entry.placed.parent = {};
        if (entry.group.isValid()) {
            attached->setClipGroup(entry.group, entry.placed);
        } else {
            entry.group = attached->addClipGroup(entry.placed);
        }
    }

    for (Entry& entry : entries) {
        entry.placed.parent = find(entry.node.getParent());
        attached->setClipGroup(entry.group, entry.placed);
    }

    stale = false;
    ++buildCount;
}

// A node that squashes its space onto a plane, such as one scaled to nothing, shows nothing below it, so its group has nothing to cut and takes no planes.
void ClipGroupComponent3D::Pool::place(Entry& entry) {
    entry.transform = entry.node.getWorldMatrix();
    entry.placed.mode = entry.settings.mode;
    entry.placed.shadows = entry.settings.shadows;
    entry.placed.cap = entry.cap;
    entry.placed.planes.clear();
    const bool flat = !entry.transform.isInvertible();
    entry.placed.frame = flat ? math::Mat4::identity() : entry.transform;
    const math::Mat3 normals = flat ? math::Mat3::identity() : entry.transform.getNormalMatrix();
    for (const math::Vec4& value : entry.settings.planes) {
        const math::Plane3D plane = readPlane(value);
        if (!flat) {
            entry.placed.planes.push_back(math::Plane3D::fromPoint(normals * plane.normal, entry.transform.apply(plane.normal * plane.distance)));
        }
    }
}

math::Plane3D ClipGroupComponent3D::Pool::readPlane(const math::Vec4& value) {
    const math::Vec3 normal = value.getXyz();
    if (normal.isZero() || !normal.isFinite() || !std::isfinite(value.w)) {
        throw std::invalid_argument("A plane of a clip group takes four finite numbers, the x, y and z of a normal that is not zero and the distance of the plane along it.");
    }

    return math::Plane3D::fromNormal(normal, value.w);
}

ClipGroup3D ClipGroupComponent3D::Pool::find(const nodes3d::Node3D& node) const {
    for (nodes3d::Node3D holder = node; !entries.empty() && holder.isValid(); holder = holder.getParent()) {
        const auto found = bySlot.find(holder.getIndex());
        if (found != bySlot.end()) {
            return entries[found->second].group;
        }
    }

    return {};
}

void ClipGroupComponent3D::Pool::releaseAll() {
    for (Entry& entry : entries) {
        if (attached) {
            attached->removeClipGroup(entry.group);
        }

        entry.group = {};
    }
}

} // namespace haylen::graphics3d
