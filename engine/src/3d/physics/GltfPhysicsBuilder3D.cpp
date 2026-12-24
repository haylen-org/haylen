#include "3d/physics/GltfPhysicsBuilder3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <initializer_list>
#include <limits>
#include <stdexcept>

#include "haylen/3d/physics/CollisionCategories3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

GltfPhysicsBuilder3D::GltfPhysicsBuilder3D(PhysicsWorld3D& owner, const gltf::GltfDocument3D& source, const GltfPhysics3D::Options& settings) : world(owner), document(source), options(settings), description(Parser(source).parse()) {
    placements.resize(document.nodes.size());
    const math::Transform3D origin{.position = options.transform.position, .rotation = options.transform.rotation.getNormalized()};
    const GltfGeometry3D::Placement scene{.matrix = origin.toMatrix(), .transform = origin};
    for (const std::size_t root : getRoots()) {
        place(root, scene, std::nullopt);
    }
}

// The scene that the options name, the default scene of the file or its first one, or every node without a parent in a file without scenes.
std::vector<std::size_t> GltfPhysicsBuilder3D::getRoots() const {
    if (document.scenes.empty()) {
        if (options.scene) {
            throw std::invalid_argument(std::format("The glTF file \"{}\" has no scenes, so it has no scene {}. Leave the scene out to take every node without a parent.", document.file, *options.scene));
        }

        std::vector<std::size_t> roots;
        for (std::size_t node = 0; node < document.nodes.size(); ++node) {
            if (!document.nodes[node].parent) {
                roots.push_back(node);
            }
        }

        return roots;
    }

    const std::size_t scene = options.scene.value_or(document.scene.value_or(0));
    if (scene >= document.scenes.size()) {
        throw std::invalid_argument(std::format("The glTF file \"{}\" has no scene {}. It has {} scenes, counted from zero.", document.file, scene, document.scenes.size()));
    }

    return document.scenes[scene].nodes;
}

// A node with a motion moves itself and the children that have none.
void GltfPhysicsBuilder3D::place(std::size_t node, const GltfGeometry3D::Placement& parent, std::optional<std::size_t> mover) {
    const GltfGeometry3D::Placement placed = GltfGeometry3D::place(parent, document.nodes[node]);
    const std::optional<Parser::NodePhysics>& physics = description.nodes[node];
    if (physics && physics->motion) {
        mover = node;
    }

    Placement& placement = placements[node];
    placement.inScene = true;
    placement.scale = placed.transform.scale;
    placement.mover = mover;
    placement.transform = {.position = placed.transform.position, .rotation = placed.transform.rotation.getNormalized()};
    for (const std::size_t child : document.nodes[node].children) {
        place(child, placed, mover);
    }
}

void GltfPhysicsBuilder3D::build(std::vector<GltfPhysics3D::NodeBody>& bodies, std::vector<GltfPhysics3D::NodeJoint>& joints, std::vector<GltfPhysics3D::Follower>& followers) {
    std::vector<bool> partOfTrigger(document.nodes.size(), false);
    for (const std::optional<Parser::NodePhysics>& physics : description.nodes) {
        if (physics && physics->trigger) {
            for (const std::size_t part : physics->trigger->nodes) {
                partOfTrigger[part] = true;
            }
        }
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[node];
        if (!physics || !placements[node].inScene) {
            continue;
        }

        if (physics->motion) {
            addMovingBody(node, bodies);
        } else if (physics->collider && !placements[node].mover) {
            addStaticBody(node, bodies);
        }
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[node];
        if (physics && physics->trigger && placements[node].inScene && !partOfTrigger[node]) {
            addTrigger(node, bodies, followers);
        }
    }

    for (std::size_t node = 0; node < document.nodes.size(); ++node) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[node];
        if (physics && physics->joint && placements[node].inScene) {
            addJoint(node, bodies, joints);
        }
    }
}

// A body takes the colliders of its node and of the children that move with it, while a collider scaled to nothing on every axis has no shape.
void GltfPhysicsBuilder3D::addMovingBody(std::size_t node, std::vector<GltfPhysics3D::NodeBody>& bodies) {
    const Placement& placement = placements[node];
    const Parser::Motion& motion = *description.nodes[node]->motion;
    if (placement.scale.x == 0.0F || placement.scale.y == 0.0F || placement.scale.z == 0.0F) {
        refuse(node, "moves as a body but scales an axis to zero, which leaves it no shape. Give it a scale other than zero on every axis");
    }

    std::vector<std::size_t> parts;
    std::vector<std::shared_ptr<const CollisionShape3D>> shapes;
    std::vector<std::optional<std::size_t>> materials;
    std::vector<std::optional<std::size_t>> filters;
    for (std::size_t part = 0; part < document.nodes.size(); ++part) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[part];
        const math::Vec3 scale = placements[part].scale;
        if (!physics || !physics->collider || placements[part].mover != node || (scale.x == 0.0F && scale.y == 0.0F && scale.z == 0.0F)) {
            continue;
        }

        parts.push_back(part);
        shapes.push_back(makeShape(physics->collider->geometry, part, !motion.kinematic, 1000.0F));
        materials.push_back(physics->collider->material);
        filters.push_back(physics->collider->filter);
    }

    if (parts.empty()) {
        refuse(node, "moves as a body without a collider in it or in the children that move with it, which a body needs. Give it a collider");
    }

    if (motion.inertiaOrientation && std::abs(std::abs(motion.inertiaOrientation->getNormalized().w) - 1.0F) > 1.0e-5F) {
        refuse(node, "turns its inertia by \"inertiaOrientation\", which a body does not take. Leave it out, or give the inertia along the axes of the node");
    }

    Body3D::Options body;
    body.type = motion.kinematic ? Body3D::Type::Kinematic : Body3D::Type::Dynamic;
    body.shape = joinParts(node, parts, shapes);
    body.position = placement.transform.position;
    body.rotation = placement.transform.rotation;
    body.linearVelocity = placement.transform.rotation.rotate({getSense(node, 0, false) * motion.linearVelocity.x, motion.linearVelocity.y, motion.linearVelocity.z});
    body.angularVelocity = placement.transform.rotation.rotate({motion.angularVelocity.x, getSense(node, 1, true) * motion.angularVelocity.y, getSense(node, 2, true) * motion.angularVelocity.z});
    body.mass = motion.mass;
    body.inertia = motion.inertiaDiagonal;
    if (motion.centerOfMass) {
        body.centerOfMass = math::Vec3{motion.centerOfMass->x * placement.scale.x, motion.centerOfMass->y * placement.scale.y, motion.centerOfMass->z * placement.scale.z};
    }

    body.gravityScale = motion.gravityFactor;
    applyMaterial(body, agree(node, materials, "physics materials"));
    body.filter = makeFilter(agree(node, filters, "collision filters"));
    bodies.push_back({.node = node, .body = world.addBody(body)});
}

void GltfPhysicsBuilder3D::addStaticBody(std::size_t node, std::vector<GltfPhysics3D::NodeBody>& bodies) {
    const Placement& placement = placements[node];
    const Parser::Collider& collider = *description.nodes[node]->collider;
    const math::Vec3 scale = placement.scale;
    if (scale.x == 0.0F && scale.y == 0.0F && scale.z == 0.0F) {
        return;
    }

    Body3D::Options body;
    body.type = Body3D::Type::Static;
    body.shape = makeShape(collider.geometry, node, false, 1000.0F);
    body.position = placement.transform.position;
    body.rotation = placement.transform.rotation;
    applyMaterial(body, collider.material);
    body.filter = makeFilter(collider.filter);
    bodies.push_back({.node = node, .body = world.addBody(body)});
}

// A trigger in a moving body is a kinematic sensor that the physics moves with that body after every step, a body that the bodies before the triggers made, and any other trigger a static sensor.
void GltfPhysicsBuilder3D::addTrigger(std::size_t node, std::vector<GltfPhysics3D::NodeBody>& bodies, std::vector<GltfPhysics3D::Follower>& followers) {
    const Placement& placement = placements[node];
    const Parser::Trigger& trigger = *description.nodes[node]->trigger;
    std::vector<std::size_t> parts;
    std::vector<std::shared_ptr<const CollisionShape3D>> shapes;
    if (trigger.geometry) {
        parts.push_back(node);
        shapes.push_back(makeShape(*trigger.geometry, node, false, 1000.0F));
    }

    for (const std::size_t part : trigger.nodes) {
        const std::optional<Parser::NodePhysics>& physics = description.nodes[part];
        if (!physics || !physics->trigger || !physics->trigger->geometry || !placements[part].inScene) {
            refuse(node, std::format("joins the node {} into its trigger, which has no trigger with a geometry in the scene. Give that node a trigger with a geometry", part));
        }

        parts.push_back(part);
        shapes.push_back(makeShape(*physics->trigger->geometry, part, false, 1000.0F));
    }

    Body3D::Options body;
    body.type = placement.mover ? Body3D::Type::Kinematic : Body3D::Type::Static;
    body.sensor = true;
    body.shape = joinParts(node, parts, shapes);
    body.position = placement.transform.position;
    body.rotation = placement.transform.rotation;
    body.filter = makeFilter(trigger.filter);
    const Body3D sensor = world.addBody(body);
    bodies.push_back({.node = node, .body = sensor});
    if (placement.mover) {
        const Body3D carrier = *findBody(bodies, *placement.mover);
        followers.push_back({.sensor = sensor, .body = carrier, .offset = relative(placements[*placement.mover].transform, placement.transform)});
    }
}

// A joint holds the body of its node to the body of the connected node, or to the world for a node outside every moving body, and joins nothing when neither node moves or both move with one body.
void GltfPhysicsBuilder3D::addJoint(std::size_t node, const std::vector<GltfPhysics3D::NodeBody>& bodies, std::vector<GltfPhysics3D::NodeJoint>& joints) {
    const Parser::NodeJoint& link = *description.nodes[node]->joint;
    if (!placements[link.connectedNode].inScene) {
        refuse(node, std::format("joins the node {}, which is not in the scene. Join a node of the same scene", link.connectedNode));
    }

    const std::optional<std::size_t> ownMover = placements[node].mover;
    const std::optional<std::size_t> otherMover = placements[link.connectedNode].mover;
    if ((!ownMover && !otherMover) || ownMover == otherMover) {
        return;
    }

    const math::Quat ownFrame = placements[node].transform.rotation;
    const math::Quat otherFrame = placements[link.connectedNode].transform.rotation;
    if (std::abs(std::abs(math::Quat::dot(ownFrame, otherFrame)) - 1.0F) > 1.0e-5F) {
        refuse(node, std::format("joins the node {}, which is turned another way, so the two frames of the joint differ, which a joint does not take. Turn the two nodes the same way", link.connectedNode));
    }

    // The file measures the connected node against the node of the joint, as a joint measures its second body against its first and its body against the world. So only a joint in a moving body that is connected to the world measures the other way around.
    const bool reversed = !otherMover;
    Joint3D::Options joint = describeJoint(node, description.joints[link.joint], reversed);
    joint.point = placements[node].transform.position;
    joint.secondPoint = placements[link.connectedNode].transform.position;
    joint.collideConnected = link.enableCollision;
    if (!ownMover) {
        std::swap(joint.point, *joint.secondPoint);
    }

    const Body3D first = *findBody(bodies, ownMover ? *ownMover : *otherMover);
    const std::optional<Body3D> second = ownMover && otherMover ? findBody(bodies, *otherMover) : std::nullopt;
    joints.push_back({.node = node, .joint = world.addJoint(Joint3D::Type::SixDof, first, second, joint)});
}

// The frame of the joint turns so that its twist runs along the axis that a cone of the file leaves free, or that a single limited turn of the file holds, since the joint limits its twist on both sides and its swing around the other two axes alike on both sides.
Joint3D::Options GltfPhysicsBuilder3D::describeJoint(std::size_t node, const Parser::JointKind& kind, bool reversed) const {
    std::optional<int> twist;
    for (const Parser::Limit& limit : kind.limits) {
        if (limit.angularAxes.size() == 2) {
            const int free = 3 - limit.angularAxes[0] - limit.angularAxes[1];
            if (twist && *twist != free) {
                refuse(node, "keeps its turns within cones around two different axes, which a joint does not hold. Give it one cone");
            }

            twist = free;
        }
    }

    for (const Parser::Limit& limit : kind.limits) {
        if (!twist && limit.angularAxes.size() == 1) {
            twist = limit.angularAxes[0];
        }
    }

    const int first = twist.value_or(0);
    const math::Quat frame = placements[node].transform.rotation;
    const std::array<math::Vec3, 3> axes{frame.rotate({1.0F, 0.0F, 0.0F}), frame.rotate({0.0F, 1.0F, 0.0F}), frame.rotate({0.0F, 0.0F, 1.0F})};
    Joint3D::Options joint;
    joint.axis = axes[static_cast<std::size_t>(first)];
    joint.normal = axes[static_cast<std::size_t>((first + 1) % 3)];
    joint.targetRotation = math::Quat::identity();
    for (const Parser::Limit& limit : kind.limits) {
        Parser::Limit turned = limit;
        const std::vector<int>& limited = limit.angularAxes.empty() ? limit.linearAxes : limit.angularAxes;
        if (limited.size() == 1 && getSense(node, limited[0], !limit.angularAxes.empty()) < 0.0F) {
            turned = turnOver(limit);
        }

        for (int& axis : turned.linearAxes) {
            axis = (axis - first + 3) % 3;
        }

        for (int& axis : turned.angularAxes) {
            axis = (axis - first + 3) % 3;
        }

        applyLimit(joint, turned, node, reversed);
    }

    for (const Parser::Drive& drive : kind.drives) {
        Parser::Drive turned = drive;
        turned.axis = (drive.axis - first + 3) % 3;
        const float sense = getSense(node, drive.axis, drive.type == Parser::Drive::Type::Angular);
        turned.positionTarget = sense * drive.positionTarget.value_or(0.0F);
        turned.velocityTarget = sense * drive.velocityTarget.value_or(0.0F);
        applyDrive(joint, turned, reversed);
    }

    if (reversed) {
        joint.targetRotation = joint.targetRotation.getInverse();
    }

    return joint;
}

// The limit seen from the other way of its axis, whose missing end changes sides too.
GltfPhysicsBuilder3D::Parser::Limit GltfPhysicsBuilder3D::turnOver(const Parser::Limit& limit) {
    Parser::Limit turned = limit;
    turned.min = limit.max ? std::optional(-*limit.max) : std::nullopt;
    turned.max = limit.min ? std::optional(-*limit.min) : std::nullopt;
    return turned;
}

// The mirror of a node stays on the first axis of its placement, so there a distance runs the other way and a turn the same way, while the turns around the other two axes run the other way.
float GltfPhysicsBuilder3D::getSense(std::size_t node, int axis, bool angular) const {
    const bool mirrored = placements[node].scale.x < 0.0F;
    return mirrored && (axis == 0) != angular ? -1.0F : 1.0F;
}

// A limit of one axis holds that axis between its ends, and limits of more axes that allow no motion fix them, as a cone of no angle does, while a cone holds the swing of the joint within its angle.
void GltfPhysicsBuilder3D::applyLimit(Joint3D::Options& joint, const Parser::Limit& limit, std::size_t node, bool reversed) const {
    const bool angular = !limit.angularAxes.empty();
    const std::vector<int>& axes = angular ? limit.angularAxes : limit.linearAxes;
    const std::size_t base = angular ? 3 : 0;
    const bool still = limit.max && *limit.max == 0.0F && (limit.min ? *limit.min == 0.0F : axes.size() > 1);
    if (angular && limit.stiffness) {
        refuse(node, "softens a limit of the turns of a joint by its \"stiffness\", which a joint holds rigid alone. Leave the stiffness of the limits of turns out");
    }

    Joint3D::Spring spring{};
    if (limit.stiffness) {
        spring = {.mode = Joint3D::SpringMode::Stiffness, .stiffness = *limit.stiffness, .damping = limit.damping};
    }

    if (still) {
        for (const int axis : axes) {
            joint.axes[base + static_cast<std::size_t>(axis)].mode = Joint3D::AxisMode::Fixed;
        }

        return;
    }

    if (axes.size() == 2 && angular) {
        if (!limit.max) {
            refuse(node, "keeps its turns within a cone without a \"max\", its angle. Give the cone its angle");
        }

        for (const int axis : axes) {
            Joint3D::AxisSettings& settings = joint.axes[base + static_cast<std::size_t>(axis)];
            settings = {.mode = Joint3D::AxisMode::Limited, .lower = -*limit.max, .upper = *limit.max};
        }

        return;
    }

    if (axes.size() > 1) {
        refuse(node, std::format("keeps a joint within a {} of more than one axis that allows motion, which a joint of six degrees of freedom does not hold. Limit each axis alone", angular ? "turn" : "distance"));
    }

    if (!limit.min && !limit.max) {
        return;
    }

    float lower = limit.min.value_or(std::numeric_limits<float>::lowest());
    float upper = limit.max.value_or(std::numeric_limits<float>::max());
    if (reversed) {
        std::swap(lower, upper);
        lower = -lower;
        upper = -upper;
    }

    const auto axis = static_cast<std::size_t>(axes[0]);
    if (angular && axis != 0 && (!limit.min || !limit.max || std::abs(lower + upper) > 1.0e-5F)) {
        refuse(node, "limits a turn of a joint unevenly on its two sides while another turn of it is its twist, which a joint holds alike on both sides. Give the turn a \"min\" that is minus its \"max\"");
    }

    joint.axes[base + axis] = {.mode = Joint3D::AxisMode::Limited, .lower = lower, .upper = upper, .limitSpring = spring};
}

// A drive pushes by its stiffness toward its position and by its damping toward its velocity, with forces or with accelerations, as the motor of position of each axis of a joint of six degrees of freedom does through its spring. A drive without either pushes nothing, so its axis takes no motor. The turns of the joint share one target rotation.
void GltfPhysicsBuilder3D::applyDrive(Joint3D::Options& joint, const Parser::Drive& drive, bool reversed) {
    if (drive.stiffness == 0.0F && drive.damping == 0.0F) {
        return;
    }

    const float sign = reversed ? -1.0F : 1.0F;
    const auto axis = static_cast<std::size_t>(drive.axis);
    Joint3D::Motor& motor = joint.axes[(drive.type == Parser::Drive::Type::Angular ? 3 : 0) + axis].motor;
    if (drive.maxForce) {
        (drive.type == Parser::Drive::Type::Angular ? motor.maxTorque : motor.maxForce) = *drive.maxForce;
    }

    motor.state = Joint3D::MotorState::Position;
    motor.targetVelocity = sign * drive.velocityTarget.value_or(0.0F);
    motor.spring = {.mode = drive.mode == Parser::Drive::Mode::Acceleration ? Joint3D::SpringMode::Acceleration : Joint3D::SpringMode::Stiffness, .stiffness = drive.stiffness, .damping = drive.damping};
    const float target = drive.stiffness > 0.0F ? drive.positionTarget.value_or(0.0F) : 0.0F;
    if (drive.type == Parser::Drive::Type::Linear) {
        motor.targetPosition = sign * target;
        return;
    }

    const std::array<math::Vec3, 3> directions{math::Vec3{1.0F, 0.0F, 0.0F}, math::Vec3{0.0F, 1.0F, 0.0F}, math::Vec3{0.0F, 0.0F, 1.0F}};
    joint.targetRotation = joint.targetRotation * math::Quat::fromAxisAngle(directions[axis], target);
}

std::shared_ptr<const CollisionShape3D> GltfPhysicsBuilder3D::makeShape(const Parser::Geometry& geometry, std::size_t node, bool moving, float density) const {
    const math::Vec3 scale = placements[node].scale;
    CollisionShape3D::Settings settings{.density = density};
    if (geometry.shape) {
        settings.geometry = makeImplicit(description.shapes[*geometry.shape], scale, node);
    } else {
        const std::size_t mesh = *geometry.mesh;
        const gltf::GltfNode3D& owner = document.nodes[node];
        const std::vector<float>& own = owner.weights.empty() ? document.meshes[mesh].weights : owner.weights;
        const GltfGeometry3D::Source source{.mesh = mesh, .weights = owner.mesh == mesh ? own : document.meshes[mesh].weights, .scale = scale, .subject = std::format("mesh {}", mesh)};
        if (geometry.convexHull) {
            settings.geometry = CollisionShape3D::ConvexHull{.points = GltfGeometry3D::readPoints(document, source)};
        } else if (moving) {
            refuse(node, "is a triangle mesh in a body that moves, which only static and kinematic bodies take. Set \"convexHull\" on its geometry, or make the body kinematic");
        } else {
            GltfGeometry3D::Surface surface = GltfGeometry3D::readTriangles(document, source);
            CollisionShape3D::Mesh triangles;
            for (const math::Vec3 position : surface.positions) {
                triangles.positions.insert(triangles.positions.end(), {position.x, position.y, position.z});
            }

            triangles.indices = std::move(surface.indices);
            settings.geometry = std::move(triangles);
        }
    }

    try {
        return world.getBackend().createShape(settings);
    } catch (const std::invalid_argument& error) {
        refuse(node, std::format("gives its collider a shape that the physics does not take: {} Change the shape in the file", error.what()));
    }
}

// The size of a box follows the scale of its node on every axis, while round shapes keep the same scale across their axis and take the scale along it for their height. These shapes are symmetric across their height, so only a scale mirrored along it shows, which turns them upside down.
CollisionShape3D::Geometry GltfPhysicsBuilder3D::makeImplicit(const Parser::ImplicitShape& shape, math::Vec3 mirroredScale, std::size_t node) const {
    const math::Vec3 scale{std::abs(mirroredScale.x), std::abs(mirroredScale.y), std::abs(mirroredScale.z)};
    const bool upsideDown = mirroredScale.y < 0.0F;
    using Kind = Parser::ImplicitShape::Kind;
    const auto same = [](float first, float second) { return std::abs(first - second) <= 1.0e-4F * std::max(first, second); };
    switch (shape.kind) {
    case Kind::Sphere:
        if (!same(scale.x, scale.y) || !same(scale.y, scale.z)) {
            refuse(node, "scales its sphere unevenly, which a sphere does not take. Give the node the same scale on every axis");
        }

        return CollisionShape3D::Sphere{.radius = shape.radius * scale.x};
    case Kind::Box:
        return CollisionShape3D::Box{.size = {shape.size.x * scale.x, shape.size.y * scale.y, shape.size.z * scale.z}};
    case Kind::Capsule:
    case Kind::Cylinder:
        break;
    case Kind::Plane:
        return makePlane(shape, scale, upsideDown);
    }

    if (!same(scale.x, scale.z)) {
        refuse(node, std::format("scales its {} unevenly across its height, which a {} does not take. Give the node the same scale on x and z", shape.kind == Kind::Capsule ? "capsule" : "cylinder", shape.kind == Kind::Capsule ? "capsule" : "cylinder"));
    }

    const float height = shape.height * scale.y;
    const float top = (upsideDown ? shape.radiusBottom : shape.radiusTop) * scale.x;
    const float bottom = (upsideDown ? shape.radiusTop : shape.radiusBottom) * scale.x;
    if (shape.kind == Kind::Cylinder) {
        if (top == bottom) {
            return CollisionShape3D::Cylinder{.height = height, .radius = top};
        }

        return CollisionShape3D::TaperedCylinder{.height = height, .topRadius = top, .bottomRadius = bottom};
    }

    if (top == 0.0F || bottom == 0.0F) {
        refuse(node, "has a capsule with a radius of zero at one end, which a capsule does not take. Give both ends a radius above zero, or make it a cylinder");
    }

    if (top == bottom) {
        return CollisionShape3D::Capsule{.height = height + 2.0F * top, .radius = top};
    }

    return CollisionShape3D::TaperedCapsule{.height = height + top + bottom, .topRadius = top, .bottomRadius = bottom};
}

// A plane without an end on either axis that collides from above alone is the half space under it, and any other plane is a rectangle of two triangles, which a plane of two sides gives both ways.
CollisionShape3D::Geometry GltfPhysicsBuilder3D::makePlane(const Parser::ImplicitShape& shape, math::Vec3 scale, bool upsideDown) const {
    if (!shape.sizeX && !shape.sizeZ && !shape.doubleSided) {
        return CollisionShape3D::Plane{.normal = {0.0F, upsideDown ? -1.0F : 1.0F, 0.0F}};
    }

    const float endless = CollisionShape3D::Plane{}.halfExtent;
    const float x = shape.sizeX ? *shape.sizeX * scale.x * 0.5F : endless;
    const float z = shape.sizeZ ? *shape.sizeZ * scale.z * 0.5F : endless;
    CollisionShape3D::Mesh rectangle{.positions = {-x, 0.0F, -z, x, 0.0F, -z, x, 0.0F, z, -x, 0.0F, z}, .indices = {0, 2, 1, 0, 3, 2}};
    const std::initializer_list<std::uint32_t> underside{0, 1, 2, 0, 2, 3};
    if (shape.doubleSided) {
        rectangle.indices.insert(rectangle.indices.end(), underside);
    } else if (upsideDown) {
        rectangle.indices = underside;
    }

    return rectangle;
}

std::shared_ptr<const CollisionShape3D> GltfPhysicsBuilder3D::joinParts(std::size_t owner, const std::vector<std::size_t>& parts, const std::vector<std::shared_ptr<const CollisionShape3D>>& shapes) const {
    if (parts.size() == 1 && parts[0] == owner) {
        return shapes[0];
    }

    CollisionShape3D::StaticCompound compound;
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const Body3D::Transform offset = relative(placements[owner].transform, placements[parts[index]].transform);
        compound.children.push_back({.shape = shapes[index], .position = offset.position, .rotation = offset.rotation});
    }

    return world.getBackend().createShape({.geometry = std::move(compound)});
}

std::optional<std::size_t> GltfPhysicsBuilder3D::agree(std::size_t owner, const std::vector<std::optional<std::size_t>>& values, std::string_view what) const {
    std::optional<std::size_t> agreed;
    for (const std::optional<std::size_t>& value : values) {
        if (value && agreed && *value != *agreed) {
            refuse(owner, std::format("moves as one body made of colliders of different {}, which a body holds one of. Give its colliders the same {}", what, what));
        }

        if (value) {
            agreed = value;
        }
    }

    return agreed;
}

// A body has one friction, which takes the dynamic friction of the material.
void GltfPhysicsBuilder3D::applyMaterial(Body3D::Options& body, std::optional<std::size_t> material) const {
    if (!material) {
        return;
    }

    const Parser::Material& values = description.materials[*material];
    body.friction = values.dynamicFriction;
    body.restitution = values.restitution;
    body.frictionCombine = values.frictionCombine.value_or(body.frictionCombine);
    body.restitutionCombine = values.restitutionCombine.value_or(body.restitutionCombine);
}

// A body belongs to the categories of its systems, or to every category without one, and collides with the systems it names, or with all but those it excludes.
CollisionFilter3D GltfPhysicsBuilder3D::makeFilter(std::optional<std::size_t> filter) const {
    if (!filter) {
        return {};
    }

    const Parser::Filter& values = description.filters[*filter];
    CollisionFilter3D result;
    result.category = values.systems.empty() ? ~std::uint32_t{0} : getBits(values.systems, *filter);
    if (values.collideWith) {
        result.mask = getBits(*values.collideWith, *filter);
    } else if (values.notCollideWith) {
        result.mask = ~getBits(*values.notCollideWith, *filter);
    }

    return result;
}

std::uint32_t GltfPhysicsBuilder3D::getBits(const std::vector<std::string>& systems, std::size_t filter) const {
    if (options.categories == nullptr) {
        throw std::invalid_argument(std::format("The collision filter {} of the glTF file \"{}\" names collision systems, which take the categories of \"physics3d.categories\" in \"haylen.json\", and the physics was made without them. Give it the categories of the app.", filter, document.file));
    }

    const std::vector<std::string>& names = options.categories->getNames();
    std::uint32_t bits = 0;
    for (const std::string& system : systems) {
        const auto found = std::ranges::find(names, system);
        if (found == names.end()) {
            throw std::invalid_argument(std::format("The collision filter {} of the glTF file \"{}\" names the collision system \"{}\", which no category of \"physics3d.categories\" in \"haylen.json\" has. Add it there.", filter, document.file, system));
        }

        bits |= std::uint32_t{1} << static_cast<std::uint32_t>(found - names.begin());
    }

    return bits;
}

Body3D::Transform GltfPhysicsBuilder3D::relative(const Body3D::Transform& base, const Body3D::Transform& part) {
    const math::Quat inverse = base.rotation.getInverse();
    return {.position = inverse.rotate(part.position - base.position), .rotation = (inverse * part.rotation).getNormalized()};
}

std::optional<Body3D> GltfPhysicsBuilder3D::findBody(const std::vector<GltfPhysics3D::NodeBody>& bodies, std::size_t node) {
    const auto found = std::ranges::find(bodies, node, &GltfPhysics3D::NodeBody::node);
    return found != bodies.end() ? std::optional(found->body) : std::nullopt;
}

void GltfPhysicsBuilder3D::refuse(std::size_t node, std::string_view predicate) const {
    throw std::invalid_argument(std::format("The node {} of the glTF file \"{}\" {}.", node, document.file, predicate));
}

} // namespace haylen::physics3d
