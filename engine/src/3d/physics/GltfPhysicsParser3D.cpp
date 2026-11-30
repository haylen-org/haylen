#include "3d/physics/GltfPhysicsParser3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::physics3d {

const std::array<std::pair<std::string_view, GltfPhysicsParser3D::ImplicitShape::Kind>, 5> GltfPhysicsParser3D::kShapeKinds{{{"sphere", ImplicitShape::Kind::Sphere}, {"box", ImplicitShape::Kind::Box}, {"capsule", ImplicitShape::Kind::Capsule}, {"cylinder", ImplicitShape::Kind::Cylinder}, {"plane", ImplicitShape::Kind::Plane}}};

GltfPhysicsParser3D::Description GltfPhysicsParser3D::parse() const {
    Description description;
    if (const core::Json* shapes = find(document.extensions, kImplicitShapes)) {
        const core::Json& extension = requireObject(*shapes, "the extension \"KHR_implicit_shapes\"");
        if (const core::Json* list = find(extension, "shapes")) {
            description.shapes = readShapes(*list);
        }
    }

    if (const core::Json* physics = find(document.extensions, kRigidBodies)) {
        const std::string owner = "the extension \"KHR_physics_rigid_bodies\"";
        const core::Json& extension = requireObject(*physics, owner);
        if (const core::Json* list = findList(extension, "physicsMaterials", owner)) {
            for (std::size_t index = 0; index < list->size(); ++index) {
                description.materials.push_back(readMaterial((*list)[index], std::format("physics material {}", index)));
            }
        }

        if (const core::Json* list = findList(extension, "collisionFilters", owner)) {
            for (std::size_t index = 0; index < list->size(); ++index) {
                description.filters.push_back(readFilter((*list)[index], std::format("collision filter {}", index)));
            }
        }

        if (const core::Json* list = findList(extension, "physicsJoints", owner)) {
            for (std::size_t index = 0; index < list->size(); ++index) {
                description.joints.push_back(readJoint((*list)[index], std::format("physics joint {}", index)));
            }
        }
    }

    description.nodes.resize(document.nodes.size());
    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        if (const core::Json* physics = find(document.nodes[node].extensions, kRigidBodies)) {
            description.nodes[node] = readNode(*physics, description, node);
        }
    }

    return description;
}

std::vector<GltfPhysicsParser3D::ImplicitShape> GltfPhysicsParser3D::readShapes(const core::Json& list) const {
    if (!list.is_array()) {
        wrong("shapes", "the extension \"KHR_implicit_shapes\"", "a list");
    }

    std::vector<ImplicitShape> shapes;
    for (std::size_t index = 0; index < list.size(); ++index) {
        shapes.push_back(readShape(list[index], index));
    }

    return shapes;
}

// A shape names its type and keeps its sizes in the object of that name, and a type that this version does not know refuses the shape.
GltfPhysicsParser3D::ImplicitShape GltfPhysicsParser3D::readShape(const core::Json& value, std::size_t index) const {
    using Kind = ImplicitShape::Kind;
    const std::string owner = std::format("shape {}", index);
    const core::Json& shape = requireObject(value, owner);
    const core::Json* type = find(shape, "type");
    if (type == nullptr || !type->is_string()) {
        wrong("type", owner, "one of \"sphere\", \"box\", \"capsule\", \"cylinder\" and \"plane\"");
    }

    const std::string& name = type->get_ref<const std::string&>();
    ImplicitShape result;
    const auto known = std::ranges::find(kShapeKinds, name, &std::pair<std::string_view, Kind>::first);
    if (known == kShapeKinds.end()) {
        throw std::invalid_argument(std::format("The shape {} of the glTF file \"{}\" is a \"{}\", which Haylen does not know. Give the collider a sphere, a box, a capsule, a cylinder, a plane or a mesh.", index, document.file, name));
    }

    result.kind = known->second;
    const core::Json* sizesValue = find(shape, name);
    const core::Json empty = core::Json::object();
    const core::Json& sizes = sizesValue != nullptr ? requireObject(*sizesValue, owner) : empty;
    const std::string sizesOwner = std::format("the \"{}\" of shape {}", name, index);

    switch (result.kind) {
    case Kind::Sphere:
        result.radius = readPositive(sizes, "radius", sizesOwner, 0.5F);
        break;
    case Kind::Box: {
        const std::optional<math::Vec3> size = readVec3(sizes, "size", sizesOwner);
        result.size = size.value_or(math::Vec3{1.0F, 1.0F, 1.0F});
        if (!(result.size.x > 0.0F && result.size.y > 0.0F && result.size.z > 0.0F)) {
            wrong("size", sizesOwner, "three numbers above zero");
        }

        break;
    }
    case Kind::Capsule:
    case Kind::Cylinder:
        result.height = readPositive(sizes, "height", sizesOwner, 0.5F);
        result.radiusTop = readNonNegative(sizes, "radiusTop", sizesOwner, 0.25F);
        result.radiusBottom = readNonNegative(sizes, "radiusBottom", sizesOwner, 0.25F);
        if (result.radiusTop == 0.0F && result.radiusBottom == 0.0F) {
            wrong("radiusTop", sizesOwner, "above zero when the \"radiusBottom\" is zero");
        }

        break;
    case Kind::Plane:
        if (find(sizes, "sizeX") != nullptr) {
            result.sizeX = readPositive(sizes, "sizeX", sizesOwner, 1.0F);
        }

        if (find(sizes, "sizeZ") != nullptr) {
            result.sizeZ = readPositive(sizes, "sizeZ", sizesOwner, 1.0F);
        }

        result.doubleSided = readBoolean(sizes, "doubleSided", sizesOwner, false);
        break;
    }

    return result;
}

GltfPhysicsParser3D::Material GltfPhysicsParser3D::readMaterial(const core::Json& value, const std::string& owner) const {
    const core::Json& object = requireObject(value, owner);
    Material material;
    material.staticFriction = readNonNegative(object, "staticFriction", owner, material.staticFriction);
    material.dynamicFriction = readNonNegative(object, "dynamicFriction", owner, material.dynamicFriction);
    material.restitution = readNonNegative(object, "restitution", owner, material.restitution);

    material.frictionCombine = readCombine(object, "frictionCombine", owner);
    material.restitutionCombine = readCombine(object, "restitutionCombine", owner);
    return material;
}

GltfPhysicsParser3D::Filter GltfPhysicsParser3D::readFilter(const core::Json& value, const std::string& owner) const {
    const core::Json& object = requireObject(value, owner);
    Filter filter;
    filter.systems = readNames(object, "collisionSystems", owner).value_or(std::vector<std::string>{});
    filter.collideWith = readNames(object, "collideWithSystems", owner);
    filter.notCollideWith = readNames(object, "notCollideWithSystems", owner);
    if (filter.collideWith && filter.notCollideWith) {
        throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" gives both \"collideWithSystems\" and \"notCollideWithSystems\", of which a filter takes one.", owner, document.file));
    }

    return filter;
}

GltfPhysicsParser3D::JointKind GltfPhysicsParser3D::readJoint(const core::Json& value, const std::string& owner) const {
    const core::Json& object = requireObject(value, owner);
    JointKind joint;
    for (const std::string_view key : {std::string_view("limits"), std::string_view("drives")}) {
        const core::Json* list = find(object, key);
        if (list == nullptr) {
            continue;
        }

        if (!list->is_array()) {
            wrong(key, owner, "a list");
        }

        for (std::size_t index = 0; index < list->size(); ++index) {
            const std::string item = std::format("{} {} of {}", key == "limits" ? "limit" : "drive", index, owner);
            if (key == "limits") {
                joint.limits.push_back(readLimit((*list)[index], item));
            } else {
                joint.drives.push_back(readDrive((*list)[index], item));
            }
        }
    }

    return joint;
}

GltfPhysicsParser3D::Limit GltfPhysicsParser3D::readLimit(const core::Json& value, const std::string& owner) const {
    const core::Json& object = requireObject(value, owner);
    Limit limit;
    limit.linearAxes = readAxes(object, "linearAxes", owner);
    limit.angularAxes = readAxes(object, "angularAxes", owner);
    if (limit.linearAxes.empty() == limit.angularAxes.empty()) {
        throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" names \"linearAxes\" or \"angularAxes\", one of the two.", owner, document.file));
    }

    limit.min = readOptionalNumber(object, "min", owner);
    limit.max = readOptionalNumber(object, "max", owner);
    if (limit.min && limit.max && *limit.min > *limit.max) {
        wrong("min", owner, "at most its \"max\"");
    }

    if (find(object, "stiffness") != nullptr) {
        limit.stiffness = readNonNegative(object, "stiffness", owner, 0.0F);
    }

    limit.damping = readNonNegative(object, "damping", owner, 0.0F);

    return limit;
}

GltfPhysicsParser3D::Drive GltfPhysicsParser3D::readDrive(const core::Json& value, const std::string& owner) const {
    const core::Json& object = requireObject(value, owner);
    const core::Json* type = find(object, "type");
    const core::Json* mode = find(object, "mode");
    if (type == nullptr || !type->is_string() || (*type != "linear" && *type != "angular")) {
        wrong("type", owner, "\"linear\" or \"angular\"");
    }

    if (mode == nullptr || !mode->is_string() || (*mode != "force" && *mode != "acceleration")) {
        wrong("mode", owner, "\"force\" or \"acceleration\"");
    }

    Drive drive;
    drive.angular = *type == "angular";
    drive.acceleration = *mode == "acceleration";
    const std::optional<std::size_t> axis = readIndex(object, "axis", owner, 3);
    if (!axis) {
        wrong("axis", owner, "the axis 0, 1 or 2 of the frame of the joint");
    }

    drive.axis = static_cast<int>(*axis);
    if (find(object, "maxForce") != nullptr) {
        drive.maxForce = readNonNegative(object, "maxForce", owner, 0.0F);
    }

    drive.positionTarget = readOptionalNumber(object, "positionTarget", owner);
    drive.velocityTarget = readOptionalNumber(object, "velocityTarget", owner);
    drive.stiffness = readNonNegative(object, "stiffness", owner, 0.0F);
    drive.damping = readNonNegative(object, "damping", owner, 0.0F);

    return drive;
}

GltfPhysicsParser3D::NodePhysics GltfPhysicsParser3D::readNode(const core::Json& value, const Description& description, std::size_t node) const {
    const std::string owner = std::format("the \"KHR_physics_rigid_bodies\" of node {}", node);
    const core::Json& object = requireObject(value, owner);
    NodePhysics physics;
    if (const core::Json* motion = find(object, "motion")) {
        physics.motion = readMotion(*motion, std::format("the motion of node {}", node));
    }

    if (const core::Json* collider = find(object, "collider")) {
        const std::string colliderOwner = std::format("the collider of node {}", node);
        const core::Json& colliderObject = requireObject(*collider, colliderOwner);
        const core::Json* geometry = find(colliderObject, "geometry");
        if (geometry == nullptr) {
            wrong("geometry", colliderOwner, "a shape or a mesh");
        }

        Collider result;
        result.geometry = readGeometry(*geometry, description, colliderOwner);
        result.material = readIndex(colliderObject, "physicsMaterial", colliderOwner, description.materials.size());
        result.filter = readIndex(colliderObject, "collisionFilter", colliderOwner, description.filters.size());
        physics.collider = result;
    }

    if (const core::Json* trigger = find(object, "trigger")) {
        const std::string triggerOwner = std::format("the trigger of node {}", node);
        const core::Json& triggerObject = requireObject(*trigger, triggerOwner);
        Trigger result;
        if (const core::Json* geometry = find(triggerObject, "geometry")) {
            result.geometry = readGeometry(*geometry, description, triggerOwner);
        }

        if (const core::Json* nodes = find(triggerObject, "nodes")) {
            if (!nodes->is_array() || nodes->empty() || !std::ranges::all_of(*nodes, [this](const core::Json& each) { return each.is_number_unsigned() && each.get<std::size_t>() < document.nodes.size(); })) {
                wrong("nodes", triggerOwner, "a list of nodes of the file");
            }

            for (const core::Json& each : *nodes) {
                result.nodes.push_back(each.get<std::size_t>());
            }
        }

        if (result.geometry.has_value() == !result.nodes.empty()) {
            throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" gives a \"geometry\" or \"nodes\", one of the two.", triggerOwner, document.file));
        }

        result.filter = readIndex(triggerObject, "collisionFilter", triggerOwner, description.filters.size());
        physics.trigger = result;
    }

    if (const core::Json* joint = find(object, "joint")) {
        const std::string jointOwner = std::format("the joint of node {}", node);
        const core::Json& jointObject = requireObject(*joint, jointOwner);
        const std::optional<std::size_t> connected = readIndex(jointObject, "connectedNode", jointOwner, document.nodes.size());
        const std::optional<std::size_t> kind = readIndex(jointObject, "joint", jointOwner, description.joints.size());
        if (!connected || !kind) {
            wrong(connected ? "joint" : "connectedNode", jointOwner, connected ? "a physics joint of the file" : "a node of the file");
        }

        physics.joint = NodeJoint{.connectedNode = *connected, .joint = *kind, .enableCollision = readBoolean(jointObject, "enableCollision", jointOwner, false)};
    }

    return physics;
}

GltfPhysicsParser3D::Motion GltfPhysicsParser3D::readMotion(const core::Json& value, const std::string& owner) const {
    const core::Json& object = requireObject(value, owner);
    Motion motion;
    motion.kinematic = readBoolean(object, "isKinematic", owner, false);
    if (find(object, "mass") != nullptr) {
        motion.mass = readPositive(object, "mass", owner, 1.0F);
    }

    motion.centerOfMass = readVec3(object, "centerOfMass", owner);
    motion.inertiaDiagonal = readVec3(object, "inertiaDiagonal", owner);
    if (motion.inertiaDiagonal && !(motion.inertiaDiagonal->x > 0.0F && motion.inertiaDiagonal->y > 0.0F && motion.inertiaDiagonal->z > 0.0F)) {
        wrong("inertiaDiagonal", owner, "three numbers above zero");
    }

    if (const core::Json* orientation = find(object, "inertiaOrientation")) {
        if (!orientation->is_array() || orientation->size() != 4 || !std::ranges::all_of(*orientation, [](const core::Json& each) { return each.is_number(); })) {
            wrong("inertiaOrientation", owner, "a rotation of four numbers of length one");
        }

        const math::Quat rotation{(*orientation)[0].get<float>(), (*orientation)[1].get<float>(), (*orientation)[2].get<float>(), (*orientation)[3].get<float>()};
        if (!std::isfinite(rotation.getLength()) || std::abs(rotation.getLength() - 1.0F) > 1.0e-3F) {
            wrong("inertiaOrientation", owner, "a rotation of four numbers of length one");
        }

        motion.inertiaOrientation = rotation;
    }

    motion.linearVelocity = readVec3(object, "linearVelocity", owner).value_or(math::Vec3{});
    motion.angularVelocity = readVec3(object, "angularVelocity", owner).value_or(math::Vec3{});
    motion.gravityFactor = readNumber(object, "gravityFactor", owner, 1.0F);
    return motion;
}

GltfPhysicsParser3D::Geometry GltfPhysicsParser3D::readGeometry(const core::Json& value, const Description& description, const std::string& owner) const {
    const std::string geometryOwner = "the geometry of " + owner;
    const core::Json& object = requireObject(value, geometryOwner);
    Geometry geometry;
    geometry.shape = readIndex(object, "shape", geometryOwner, description.shapes.size());
    geometry.mesh = readIndex(object, "mesh", geometryOwner, document.meshes.size());
    geometry.convexHull = readBoolean(object, "convexHull", geometryOwner, false);
    if (geometry.shape.has_value() == geometry.mesh.has_value()) {
        throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" names a \"shape\" or a \"mesh\", one of the two.", geometryOwner, document.file));
    }

    return geometry;
}

const core::Json& GltfPhysicsParser3D::requireObject(const core::Json& value, const std::string& owner) const {
    if (!value.is_object()) {
        throw std::invalid_argument(std::format("The {} of the glTF file \"{}\" must be an object.", owner, document.file));
    }

    return value;
}

const core::Json* GltfPhysicsParser3D::find(const core::Json& object, std::string_view key) const {
    if (!object.is_object()) {
        return nullptr;
    }

    const auto found = object.find(key);
    return found != object.end() ? &*found : nullptr;
}

const core::Json* GltfPhysicsParser3D::findList(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* list = find(object, key);
    if (list != nullptr && !list->is_array()) {
        wrong(key, owner, "a list");
    }

    return list;
}

float GltfPhysicsParser3D::readPositive(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const {
    const float number = readNumber(object, key, owner, fallback);
    if (!(number > 0.0F)) {
        wrong(key, owner, "a number above zero");
    }

    return number;
}

float GltfPhysicsParser3D::readNonNegative(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const {
    const float number = readNumber(object, key, owner, fallback);
    if (!(number >= 0.0F)) {
        wrong(key, owner, "a number of zero or more");
    }

    return number;
}

float GltfPhysicsParser3D::readNumber(const core::Json& object, std::string_view key, const std::string& owner, float fallback) const {
    return readOptionalNumber(object, key, owner).value_or(fallback);
}

std::optional<float> GltfPhysicsParser3D::readOptionalNumber(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    if (!value->is_number() || !std::isfinite(value->get<float>())) {
        wrong(key, owner, "a finite number");
    }

    return value->get<float>();
}

bool GltfPhysicsParser3D::readBoolean(const core::Json& object, std::string_view key, const std::string& owner, bool fallback) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return fallback;
    }

    if (!value->is_boolean()) {
        wrong(key, owner, "true or false");
    }

    return value->get<bool>();
}

std::optional<std::size_t> GltfPhysicsParser3D::readIndex(const core::Json& object, std::string_view key, const std::string& owner, std::size_t count) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    if (!value->is_number_unsigned() || value->get<std::size_t>() >= count) {
        wrong(key, owner, std::format("an index below {}, the length of the list it names", count));
    }

    return value->get<std::size_t>();
}

std::optional<math::Vec3> GltfPhysicsParser3D::readVec3(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    if (!value->is_array() || value->size() != 3 || !std::ranges::all_of(*value, [](const core::Json& each) { return each.is_number() && std::isfinite(each.get<float>()); })) {
        wrong(key, owner, "three finite numbers");
    }

    return math::Vec3{(*value)[0].get<float>(), (*value)[1].get<float>(), (*value)[2].get<float>()};
}

std::optional<std::vector<std::string>> GltfPhysicsParser3D::readNames(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    if (!value->is_array() || !std::ranges::all_of(*value, [](const core::Json& each) { return each.is_string(); })) {
        wrong(key, owner, "a list of names");
    }

    std::vector<std::string> names;
    for (const core::Json& each : *value) {
        names.push_back(each.get<std::string>());
    }

    return names;
}

std::vector<int> GltfPhysicsParser3D::readAxes(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return {};
    }

    const bool listed = value->is_array() && !value->empty() && value->size() <= 3 && std::ranges::all_of(*value, [](const core::Json& each) { return each.is_number_unsigned() && each.get<std::size_t>() <= 2; });
    if (!listed) {
        wrong(key, owner, "a list of one to three of the axes 0, 1 and 2");
    }

    std::vector<int> axes;
    for (const core::Json& each : *value) {
        axes.push_back(each.get<int>());
    }

    return axes;
}

std::optional<Body::CombineRule> GltfPhysicsParser3D::readCombine(const core::Json& object, std::string_view key, const std::string& owner) const {
    const core::Json* value = find(object, key);
    if (value == nullptr) {
        return std::nullopt;
    }

    const std::optional<Body::CombineRule> rule = value->is_string() ? Body::combineRuleFromName(value->get_ref<const std::string&>()) : std::nullopt;
    if (!rule) {
        wrong(key, owner, "\"average\", \"minimum\", \"maximum\" or \"multiply\"");
    }

    return rule;
}

void GltfPhysicsParser3D::wrong(std::string_view key, const std::string& owner, std::string_view expected) const {
    throw std::invalid_argument(std::format("The key \"{}\" of {} of the glTF file \"{}\" must be {}.", key, owner, document.file, expected));
}

} // namespace haylen::physics3d
