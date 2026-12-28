#include "3d/physics/jolt/SoftBodies3D.hpp"

#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Body/BodyLockInterface.h>
#include <Jolt/Physics/SoftBody/SoftBodyCreationSettings.h>

#include <algorithm>

#include "3d/physics/jolt/Converter3D.hpp"
#include "3d/physics/jolt/SoftBodyShape3D.hpp"

namespace haylen::physics3d::jolt {

// A template with skinned vertices skins nothing until its first skin, so its skin constraints wait for it.
std::optional<SoftBodies3D::SoftBodyId> SoftBodies3D::add(const SoftBody3D::Options& options) {
    const SoftBodyShape3D& shape = SoftBodyShape3D::of(*options.shape);
    JPH::SoftBodyCreationSettings creation(&shape.getSharedSettings(), Converter3D::toJolt(options.position), Converter3D::toJolt(options.rotation), layers.getLayer(options.filter, Layers3D::Part::Soft));
    creation.mNumIterations = static_cast<JPH::uint32>(options.iterations);
    creation.mLinearDamping = options.linearDamping;
    creation.mMaxLinearVelocity = options.maxLinearSpeed;
    creation.mRestitution = options.restitution;
    creation.mFriction = options.friction;
    creation.mPressure = options.pressure;
    creation.mGravityFactor = options.gravityScale;
    creation.mVertexRadius = options.vertexRadius;
    creation.mAllowSleeping = options.sleepEnabled;
    creation.mFacesDoubleSided = options.doubleSided;

    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    JPH::Body* body = interface.CreateSoftBody(creation);
    if (body == nullptr) {
        return std::nullopt;
    }

    const SoftBodyId id = Converter3D::fromJoltBody(body->GetID());
    const std::size_t slot = body->GetID().GetIndex();
    if (slot >= records.size()) {
        records.resize(slot + 1);
    }

    const std::size_t vertexCount = options.shape->getVertexCount();
    Record& record = records[slot];
    record.id = id;
    record.shape = options.shape;
    record.filter = options.filter;
    record.pushes.resize(vertexCount);
    record.areas.resize(vertexCount);
    record.joints.resize(options.shape->getJointCount());
    record.skinned = false;
    if (!shape.getSharedSettings().mSkinnedConstraints.empty()) {
        static_cast<JPH::SoftBodyMotionProperties*>(body->GetMotionProperties())->SetEnableSkinConstraints(false);
    }

    interface.AddBody(body->GetID(), JPH::EActivation::Activate);
    ++count;
    return id;
}

void SoftBodies3D::destroy(SoftBodyId id) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    const JPH::BodyID body = Converter3D::toJoltBody(id);
    interface.RemoveBody(body);
    interface.DestroyBody(body);
    getRecord(id) = {};
    --count;
}

bool SoftBodies3D::isValid(SoftBodyId id) const noexcept {
    const JPH::Body* body = system.GetBodyLockInterfaceNoLock().TryGetBody(Converter3D::toJoltBody(id));
    return body != nullptr && body->IsSoftBody();
}

std::size_t SoftBodies3D::countActiveVertices() const {
    const JPH::uint active = system.GetNumActiveBodies(JPH::EBodyType::SoftBody);
    const JPH::BodyID* ids = system.GetActiveBodiesUnsafe(JPH::EBodyType::SoftBody);
    std::size_t vertices = 0;
    for (JPH::uint index = 0; index < active; ++index) {
        vertices += getMotion(Converter3D::fromJoltBody(ids[index])).GetVertices().size();
    }

    return vertices;
}

JPH::Body& SoftBodies3D::getBody(SoftBodyId id) const {
    return *system.GetBodyLockInterfaceNoLock().TryGetBody(Converter3D::toJoltBody(id));
}

JPH::SoftBodyMotionProperties& SoftBodies3D::getMotion(SoftBodyId id) const {
    return *static_cast<JPH::SoftBodyMotionProperties*>(getBody(id).GetMotionProperties());
}

SoftBodies3D::Record& SoftBodies3D::getRecord(SoftBodyId id) {
    return records[Converter3D::toJoltBody(id).GetIndex()];
}

const SoftBodies3D::Record& SoftBodies3D::getRecord(SoftBodyId id) const {
    return records[Converter3D::toJoltBody(id).GetIndex()];
}

void SoftBodies3D::wake(SoftBodyId id) {
    system.GetBodyInterfaceNoLock().ActivateBody(Converter3D::toJoltBody(id));
}

std::shared_ptr<const physics3d::SoftBodyShape3D> SoftBodies3D::getShape(SoftBodyId id) const {
    return getRecord(id).shape;
}

math::Box3D SoftBodies3D::getBounds(SoftBodyId id) const {
    return Converter3D::fromJolt(getBody(id).GetWorldSpaceBounds());
}

bool SoftBodies3D::isAwake(SoftBodyId id) const {
    return getBody(id).IsActive();
}

void SoftBodies3D::setAwake(SoftBodyId id, bool value) {
    JPH::BodyInterface& interface = system.GetBodyInterfaceNoLock();
    if (value) {
        interface.ActivateBody(Converter3D::toJoltBody(id));
        return;
    }

    interface.DeactivateBody(Converter3D::toJoltBody(id));
}

int SoftBodies3D::getIterations(SoftBodyId id) const {
    return static_cast<int>(getMotion(id).GetNumIterations());
}

void SoftBodies3D::setIterations(SoftBodyId id, int value) {
    getMotion(id).SetNumIterations(static_cast<JPH::uint32>(value));
}

float SoftBodies3D::getValue(SoftBodyId id, SoftBody3D::Value which) const {
    const JPH::Body& body = getBody(id);
    const JPH::SoftBodyMotionProperties& motion = getMotion(id);
    switch (which) {
    case SoftBody3D::Value::Pressure:
        return motion.GetPressure();
    case SoftBody3D::Value::LinearDamping:
        return motion.GetLinearDamping();
    case SoftBody3D::Value::MaxLinearSpeed:
        return motion.GetMaxLinearVelocity();
    case SoftBody3D::Value::GravityScale:
        return motion.GetGravityFactor();
    case SoftBody3D::Value::Friction:
        return body.GetFriction();
    case SoftBody3D::Value::Restitution:
        return body.GetRestitution();
    case SoftBody3D::Value::VertexRadius:
        return motion.GetVertexRadius();
    case SoftBody3D::Value::Volume:
        break;
    }

    return motion.GetVolume();
}

// A change to how a soft body moves wakes it, so a sleeping soft body reacts to it at once.
void SoftBodies3D::setValue(SoftBodyId id, SoftBody3D::Value which, float value) {
    JPH::Body& body = getBody(id);
    JPH::SoftBodyMotionProperties& motion = getMotion(id);
    switch (which) {
    case SoftBody3D::Value::Pressure:
        motion.SetPressure(value);
        break;
    case SoftBody3D::Value::LinearDamping:
        motion.SetLinearDamping(value);
        break;
    case SoftBody3D::Value::MaxLinearSpeed:
        motion.SetMaxLinearVelocity(value);
        break;
    case SoftBody3D::Value::GravityScale:
        motion.SetGravityFactor(value);
        break;
    case SoftBody3D::Value::Friction:
        body.SetFriction(value);
        break;
    case SoftBody3D::Value::Restitution:
        body.SetRestitution(value);
        break;
    case SoftBody3D::Value::VertexRadius:
        motion.SetVertexRadius(value);
        break;
    case SoftBody3D::Value::Volume:
        return;
    }

    wake(id);
}

CollisionFilter3D SoftBodies3D::getFilter(SoftBodyId id) const {
    return getRecord(id).filter;
}

void SoftBodies3D::setFilter(SoftBodyId id, const CollisionFilter3D& value) {
    getRecord(id).filter = value;
    system.GetBodyInterfaceNoLock().SetObjectLayer(Converter3D::toJoltBody(id), layers.getLayer(value, Layers3D::Part::Soft));
    wake(id);
}

void SoftBodies3D::readVertices(SoftBodyId id, SoftBody3D::VertexData which, std::span<float> values) const {
    if (which == SoftBody3D::VertexData::Normal) {
        readNormals(id, values);
        return;
    }

    const JPH::RMat44 center = getBody(id).GetCenterOfMassTransform();
    const JPH::Array<JPH::SoftBodyMotionProperties::Vertex>& vertices = getMotion(id).GetVertices();
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        const JPH::SoftBodyMotionProperties::Vertex& vertex = vertices[index];
        const JPH::Vec3 value = which == SoftBody3D::VertexData::Position ? JPH::Vec3(center * vertex.mPosition) : center.Multiply3x3(vertex.mVelocity);
        values[index * 3] = value.GetX();
        values[index * 3 + 1] = value.GetY();
        values[index * 3 + 2] = value.GetZ();
    }
}

void SoftBodies3D::readNormals(SoftBodyId id, std::span<float> values) const {
    const JPH::RMat44 center = getBody(id).GetCenterOfMassTransform();
    const JPH::SoftBodyMotionProperties& motion = getMotion(id);
    const JPH::Array<JPH::SoftBodyMotionProperties::Vertex>& vertices = motion.GetVertices();
    std::fill_n(values.begin(), vertices.size() * 3, 0.0F);
    for (const JPH::SoftBodyMotionProperties::Face& face : motion.GetFaces()) {
        const JPH::Vec3 first = vertices[face.mVertex[0]].mPosition;
        const JPH::Vec3 normal = (vertices[face.mVertex[1]].mPosition - first).Cross(vertices[face.mVertex[2]].mPosition - first);
        for (const JPH::uint32 corner : face.mVertex) {
            values[corner * 3] += normal.GetX();
            values[corner * 3 + 1] += normal.GetY();
            values[corner * 3 + 2] += normal.GetZ();
        }
    }

    for (std::size_t index = 0; index < vertices.size(); ++index) {
        const JPH::Vec3 sum = center.Multiply3x3(JPH::Vec3(values[index * 3], values[index * 3 + 1], values[index * 3 + 2]));
        const JPH::Vec3 normal = sum.IsNearZero(0.0F) ? sum : sum.Normalized();
        values[index * 3] = normal.GetX();
        values[index * 3 + 1] = normal.GetY();
        values[index * 3 + 2] = normal.GetZ();
    }
}

// A pinned vertex keeps its place, so only the others take a velocity.
void SoftBodies3D::writeVelocities(SoftBodyId id, std::span<const float> values) {
    const JPH::RMat44 center = getBody(id).GetCenterOfMassTransform();
    JPH::Array<JPH::SoftBodyMotionProperties::Vertex>& vertices = getMotion(id).GetVertices();
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        JPH::SoftBodyMotionProperties::Vertex& vertex = vertices[index];
        if (vertex.mInvMass > 0.0F) {
            vertex.mVelocity = center.Multiply3x3Transposed(JPH::Vec3(values[index * 3], values[index * 3 + 1], values[index * 3 + 2]));
        }
    }

    wake(id);
}

bool SoftBodies3D::isPinned(SoftBodyId id, std::uint32_t vertex) const {
    return getMotion(id).GetVertex(vertex).mInvMass == 0.0F;
}

void SoftBodies3D::setPinned(SoftBodyId id, std::uint32_t vertex, bool value) {
    JPH::SoftBodyMotionProperties& motion = getMotion(id);
    JPH::SoftBodyMotionProperties::Vertex& each = motion.GetVertex(vertex);
    each.mVelocity = JPH::Vec3::sZero();
    each.mInvMass = value ? 0.0F : SoftBodyShape3D::of(*getRecord(id).shape).getVertexInverseMass();
    motion.CalculateMassAndInertia();
    wake(id);
}

// A vertex that already stands at its target leaves the sleep of the soft body alone, so a flag on a pole at rest falls asleep.
void SoftBodies3D::moveVertex(SoftBodyId id, std::uint32_t vertex, math::Vec3 target, float seconds) {
    const JPH::RMat44 center = getBody(id).GetCenterOfMassTransform();
    JPH::SoftBodyMotionProperties::Vertex& each = getMotion(id).GetVertex(vertex);
    const JPH::Vec3 local(center.InversedRotationTranslation() * Converter3D::toJolt(target));
    const JPH::Vec3 way = local - each.mPosition;
    each.mVelocity = way / seconds;
    if (way.LengthSq() > kStill * kStill) {
        wake(id);
    }
}

// Each face takes the air that crosses it, the difference of velocity along its normal times its area, and shares it among its corners, so a face edge-on to the wind catches none of it.
void SoftBodies3D::blow(SoftBodyId id, math::Vec3 air, float drag, bool acceleration, float deltaSeconds) {
    const JPH::Body& body = getBody(id);
    if (!body.IsActive()) {
        return;
    }

    Record& record = getRecord(id);
    JPH::SoftBodyMotionProperties& motion = getMotion(id);
    JPH::Array<JPH::SoftBodyMotionProperties::Vertex>& vertices = motion.GetVertices();
    const JPH::Vec3 localAir = body.GetCenterOfMassTransform().Multiply3x3Transposed(Converter3D::toJolt(air));
    std::ranges::fill(record.pushes, JPH::Vec3::sZero());
    std::ranges::fill(record.areas, 0.0F);
    for (const JPH::SoftBodyMotionProperties::Face& face : motion.GetFaces()) {
        const JPH::SoftBodyMotionProperties::Vertex& first = vertices[face.mVertex[0]];
        const JPH::SoftBodyMotionProperties::Vertex& second = vertices[face.mVertex[1]];
        const JPH::SoftBodyMotionProperties::Vertex& third = vertices[face.mVertex[2]];
        const JPH::Vec3 normal = (second.mPosition - first.mPosition).Cross(third.mPosition - first.mPosition);
        const float twiceArea = normal.Length();
        if (twiceArea <= 0.0F) {
            continue;
        }

        const JPH::Vec3 unit = normal / twiceArea;
        const JPH::Vec3 faceVelocity = (first.mVelocity + second.mVelocity + third.mVelocity) / 3.0F;
        const float share = twiceArea / 6.0F;
        const JPH::Vec3 push = unit * ((localAir - faceVelocity).Dot(unit) * share);
        for (const JPH::uint32 corner : face.mVertex) {
            record.pushes[corner] += push;
            record.areas[corner] += share;
        }
    }

    for (std::size_t index = 0; index < vertices.size(); ++index) {
        JPH::SoftBodyMotionProperties::Vertex& vertex = vertices[index];
        if (vertex.mInvMass == 0.0F || record.areas[index] == 0.0F) {
            continue;
        }

        const JPH::Vec3 change = acceleration ? record.pushes[index] / record.areas[index] : record.pushes[index] * vertex.mInvMass;
        vertex.mVelocity += change * (drag * deltaSeconds);
    }
}

// The first skin of a soft body places every skinned vertex, since its skinned vertices have no place before it.
void SoftBodies3D::skin(SoftBodyId id, std::span<const math::Mat4> joints, bool hard) {
    const JPH::Body& body = getBody(id);
    Record& record = getRecord(id);
    JPH::SoftBodyMotionProperties& motion = getMotion(id);
    const JPH::RMat44 center = body.GetCenterOfMassTransform();
    const JPH::Mat44 toBody = center.InversedRotationTranslation().ToMat44();
    for (std::size_t index = 0; index < joints.size(); ++index) {
        record.joints[index] = toBody * Converter3D::toJolt(joints[index]);
    }

    const bool first = !record.skinned;
    record.skinned = true;
    motion.SetEnableSkinConstraints(true);
    motion.SkinVertices(center, record.joints.data(), static_cast<JPH::uint>(record.joints.size()), hard || first, allocator);

    wake(id);
}

void SoftBodies3D::collect(const math::Box3D& box, std::uint32_t mask, std::vector<SoftBodyId>& ids) const {
    ids.clear();
    const CollisionFilter3D query{.mask = mask};
    for (const Record& record : records) {
        if (record.shape == nullptr || !query.canFind(record.filter)) {
            continue;
        }

        if (box.intersects(getBounds(record.id))) {
            ids.push_back(record.id);
        }
    }
}

void SoftBodies3D::saveSettings(SoftBodyId id, JPH::StreamOut& stream) const {
    const JPH::Body& body = getBody(id);
    const JPH::SoftBodyMotionProperties& motion = getMotion(id);
    const Record& record = getRecord(id);
    const Settings settings{
        .filter = record.filter,
        .iterations = motion.GetNumIterations(),
        .pressure = motion.GetPressure(),
        .linearDamping = motion.GetLinearDamping(),
        .maxLinearVelocity = motion.GetMaxLinearVelocity(),
        .gravityFactor = motion.GetGravityFactor(),
        .vertexRadius = motion.GetVertexRadius(),
        .friction = body.GetFriction(),
        .restitution = body.GetRestitution(),
        .skinned = record.skinned,
        .skinConstraints = motion.GetEnableSkinConstraints(),
        .inverseMass = motion.GetInverseMass(),
        .inverseInertia = motion.GetInverseInertiaDiagonal(),
        .inertiaRotation = motion.GetInertiaRotation(),
    };
    stream.Write(settings);
    for (const JPH::SoftBodyMotionProperties::Vertex& vertex : motion.GetVertices()) {
        stream.Write(vertex.mInvMass);
    }
}

void SoftBodies3D::restoreSettings(SoftBodyId id, JPH::StreamIn& stream) {
    Settings settings;
    stream.Read(settings);
    JPH::Body& body = getBody(id);
    body.SetFriction(settings.friction);
    body.SetRestitution(settings.restitution);

    JPH::SoftBodyMotionProperties& motion = getMotion(id);
    motion.SetNumIterations(settings.iterations);
    motion.SetPressure(settings.pressure);
    motion.SetLinearDamping(settings.linearDamping);
    motion.SetMaxLinearVelocity(settings.maxLinearVelocity);
    motion.SetGravityFactor(settings.gravityFactor);
    motion.SetVertexRadius(settings.vertexRadius);
    motion.SetEnableSkinConstraints(settings.skinConstraints);
    motion.SetInverseMass(settings.inverseMass);
    motion.SetInverseInertia(settings.inverseInertia, settings.inertiaRotation);
    for (JPH::SoftBodyMotionProperties::Vertex& vertex : motion.GetVertices()) {
        stream.Read(vertex.mInvMass);
    }

    Record& record = getRecord(id);
    record.filter = settings.filter;
    record.skinned = settings.skinned;
    system.GetBodyInterfaceNoLock().SetObjectLayer(body.GetID(), layers.getLayer(settings.filter, Layers3D::Part::Soft));
}

void SoftBodies3D::hashLayout(SoftBodyId id, JPH::StreamOut& hash) const {
    hash.Write(static_cast<JPH::uint64>(getMotion(id).GetVertices().size()));
}

} // namespace haylen::physics3d::jolt
