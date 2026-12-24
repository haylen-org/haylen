#include "3d/physics/Ragdolls3DService.hpp"

#include <algorithm>
#include <format>
#include <string>
#include <utility>
#include <vector>

#include "3d/animation/ContractSkeleton3D.hpp"
#include "3d/physics/Bodies3DService.hpp"
#include "3d/physics/ContractTypes3D.hpp"
#include "3d/physics/Shapes3DService.hpp"
#include "3d/physics/Worlds3DService.hpp"
#include "core/kernel/LifetimesService.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/animation/Skeleton3DClient.hpp"
#include "haylen/3d/animation/Skeletons3DClient.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/Ragdoll3D.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractViews.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/nodes/NodeKeys.hpp"
#include "physics/WorldCalls.hpp"

namespace haylen::physics3d {

Ragdolls3DService::Ragdolls3DService(Worlds3DService& made, Bodies3DService& held, Shapes3DService& lender) noexcept : worlds(made), bodies(held), shapes(lender) {}

void Ragdolls3DService::stop() {
    owned.clear();
    pose.reset();
    engine = nullptr;
}

Ragdolls3DClient::Options Ragdolls3DService::getDefaultOptions() noexcept {
    const Ragdoll3D::Part part;
    defaultPart = Ragdolls3DClient::Part::toC({.rotation = part.rotation, .axis = part.axis, .swingLimit = part.swingLimit, .twistLower = part.twistLower, .twistUpper = part.twistUpper});
    const Ragdoll3D::Options defaults;
    return {
        .parts = std::span(&defaultPart, 1),
        .placement = ContractTypes3D::toContract(defaults.placement),
        .motorFrequency = defaults.motorFrequency,
        .motorDamping = defaults.motorDamping,
        .maxMotorTorque = defaults.maxMotorTorque,
        .linearDamping = defaults.linearDamping,
        .angularDamping = defaults.angularDamping,
        .filter = ContractTypes3D::toContract(defaults.filter),
    };
}

HaylenHandle Ragdolls3DService::add(HaylenHandle world, HaylenOwner owner, const Ragdolls3DClient::Options& options) {
    const std::shared_ptr<PhysicsWorld3D> holder = worlds.require(world);
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    const HaylenInstance skeleton = engine->getClient<animation3d::Skeletons3DClient>().getInstance(options.skeleton);
    Ragdoll3D::Options settings;
    settings.skeleton = static_cast<const animation3d::Skeleton3D*>(skeleton.pointer)->shared_from_this();
    settings.placement = ContractTypes3D::fromContract(options.placement);
    settings.motorFrequency = options.motorFrequency;
    settings.motorDamping = options.motorDamping;
    settings.maxMotorTorque = options.maxMotorTorque;
    settings.linearDamping = options.linearDamping;
    settings.angularDamping = options.angularDamping;
    settings.filter = ContractTypes3D::fromContract(options.filter);
    settings.parts.reserve(options.parts.size());
    for (const HaylenPhysics3DRagdolls3DPart& item : options.parts) {
        const Ragdolls3DClient::Part part = Ragdolls3DClient::Part::fromC(item);
        settings.parts.push_back({
            .bone = std::string(part.bone),
            .shape = shapes.require(part.shape),
            .position = part.position,
            .rotation = part.rotation,
            .mass = part.hasMass ? std::optional(part.mass) : std::nullopt,
            .axis = part.axis,
            .swingLimit = part.swingLimit,
            .twistLower = part.twistLower,
            .twistUpper = part.twistUpper,
        });
    }

    const auto made = physics::WorldCalls::run([&] { return std::make_shared<Ragdoll3D>(*holder, std::move(settings)); });
    const HaylenHandle root = getRoot(*made);
    owned.keep(made, lifetime);
    return root;
}

void Ragdolls3DService::remove(HaylenHandle world, HaylenHandle ragdoll) {
    require(world, ragdoll).destroy();
}

void Ragdolls3DService::listRagdolls(HaylenHandle world, HaylenSink ragdolls) {
    const std::shared_ptr<PhysicsWorld3D> holder = worlds.require(world);
    const std::vector<Ragdoll3D*> every = holder->ragdolls;
    for (const Ragdoll3D* each : every) {
        if (isWhole(*each)) {
            ContractTypes3D::write(ragdolls, Ragdolls3DClient::RagdollEntry{.ragdoll = getRoot(*each)});
        }
    }
}

HaylenHandle Ragdolls3DService::findOfBody(HaylenHandle world, HaylenHandle body) {
    const Body3D asked = bodies.require(world, body);
    for (const Ragdoll3D* each : asked.getWorld()->ragdolls) {
        for (std::size_t part = 0; part < each->getPartCount(); ++part) {
            if (each->getBody(part) == asked && isWhole(*each)) {
                return getRoot(*each);
            }
        }
    }

    return 0;
}

Ragdoll3D& Ragdolls3DService::require(HaylenHandle world, HaylenHandle ragdoll) const {
    const std::vector<Ragdoll3D*>& every = worlds.require(world)->ragdolls;
    const auto found = std::ranges::find_if(every, [ragdoll](const Ragdoll3D* each) { return isWhole(*each) && getRoot(*each) == ragdoll; });
    if (found == every.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The 3D physics world {} holds no ragdoll with the root body {}. It was removed, its root body is gone, or it belongs to another world.", world, ragdoll));
    }

    return **found;
}

HaylenHandle Ragdolls3DService::getRoot(const Ragdoll3D& ragdoll) {
    return ragdoll.getBody(ragdoll.getRootPart()).getId();
}

bool Ragdolls3DService::isWhole(const Ragdoll3D& ragdoll) {
    return ragdoll.isValid() && ragdoll.getBody(ragdoll.getRootPart()).isValid();
}

std::uint64_t Ragdolls3DService::getPartCount(HaylenHandle world, HaylenHandle ragdoll) {
    return require(world, ragdoll).getPartCount();
}

Ragdolls3DClient::PartState Ragdolls3DService::getPart(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t index) {
    const Ragdoll3D& asked = require(world, ragdoll);
    if (index >= asked.getPartCount()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The 3D ragdoll {} has {} parts, so it has no part at the place {}.", ragdoll, asked.getPartCount(), index));
    }

    const auto place = static_cast<std::size_t>(index);
    const std::optional<Joint3D> joint = asked.getJoint(place);
    return {.bone = asked.getOptions().parts[place].bone, .body = asked.getBody(place).getId(), .joint = joint ? joint->getId() : 0};
}

void Ragdolls3DService::getBones(HaylenHandle world, HaylenHandle ragdoll, HaylenSink bones) {
    const std::shared_ptr<const animation3d::Skeleton3D> skeleton = require(world, ragdoll).getOptions().skeleton;
    for (const animation3d::Skeleton3D::Bone& bone : skeleton->getBones()) {
        ContractTypes3D::write(bones, animation3d::ContractSkeleton3D::toContract(bone));
    }
}

std::span<float> Ragdolls3DService::getFloats(varn_dataview* values, const animation3d::Skeleton3D& skeleton) {
    const std::span<float> floats = core::ContractViews::getFloats(values, "The pose of a ragdoll");
    const std::size_t needed = skeleton.getBoneCount() * animation3d::Pose3D::kTransformFloats;
    if (floats.size() != needed) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A pose of the skeleton of the 3D ragdoll takes {} floats, ten for each of its {} bones, while the view holds {}.", needed, skeleton.getBoneCount(), floats.size()));
    }

    return floats;
}

animation3d::Pose3D& Ragdolls3DService::readValues(const Ragdoll3D& ragdoll, varn_dataview* values) {
    const std::shared_ptr<const animation3d::Skeleton3D>& skeleton = ragdoll.getOptions().skeleton;
    const std::span<const float> floats = getFloats(values, *skeleton);
    if (!pose || &pose->getSkeleton() != skeleton.get()) {
        pose.emplace(skeleton);
    }

    physics::WorldCalls::run([&] { pose->writeTransforms(floats); });
    return *pose;
}

void Ragdolls3DService::setPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement) {
    Ragdoll3D& placed = require(world, ragdoll);
    const animation3d::Pose3D& given = readValues(placed, values);
    physics::WorldCalls::run([&] { placed.setPose(given, ContractTypes3D::fromContract(placement)); });
}

void Ragdolls3DService::moveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values, const BodyTransform3D& placement, float seconds) {
    Ragdoll3D& moved = require(world, ragdoll);
    const animation3d::Pose3D& given = readValues(moved, values);
    physics::WorldCalls::run([&] { moved.moveToPose(given, ContractTypes3D::fromContract(placement), seconds); });
}

void Ragdolls3DService::driveToPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) {
    Ragdoll3D& driven = require(world, ragdoll);
    const animation3d::Pose3D& given = readValues(driven, values);
    physics::WorldCalls::run([&] { driven.driveToPose(given); });
}

BodyTransform3D Ragdolls3DService::readPose(HaylenHandle world, HaylenHandle ragdoll, varn_dataview* values) {
    const Ragdoll3D& asked = require(world, ragdoll);
    animation3d::Pose3D& target = readValues(asked, values);
    // clang-format off
    return physics::WorldCalls::run([&] {
        const Body3D::Transform placement = asked.readPose(target);
        target.readTransforms(getFloats(values, target.getSkeleton()));
        return ContractTypes3D::toContract(placement);
    });
    // clang-format on
}

bool Ragdolls3DService::isKinematic(HaylenHandle world, HaylenHandle ragdoll) {
    return require(world, ragdoll).isKinematic();
}

void Ragdolls3DService::makeKinematic(HaylenHandle world, HaylenHandle ragdoll) {
    Ragdoll3D& changed = require(world, ragdoll);
    physics::WorldCalls::run([&] { changed.setKinematic(true); });
}

void Ragdolls3DService::makeDynamic(HaylenHandle world, HaylenHandle ragdoll) {
    Ragdoll3D& changed = require(world, ragdoll);
    physics::WorldCalls::run([&] { changed.setKinematic(false); });
}

float Ragdolls3DService::getMotorStrength(HaylenHandle world, HaylenHandle ragdoll) {
    return require(world, ragdoll).getMotorStrength();
}

void Ragdolls3DService::setMotorStrength(HaylenHandle world, HaylenHandle ragdoll, float strength) {
    Ragdoll3D& changed = require(world, ragdoll);
    physics::WorldCalls::run([&] { changed.setMotorStrength(strength); });
}

void Ragdolls3DService::joinAnimator(HaylenHandle world, HaylenHandle ragdoll, std::uint64_t tree, std::uint64_t node, std::string_view name, float weight) {
    const Ragdoll3D& joined = require(world, ragdoll);
    const animation3d::Animation3DPlugin* animation = engine->findService<animation3d::Animation3DPlugin>();
    if (animation == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, "The app runs without the plugin \"haylen.animation3d\", so no node holds an animator. Take the plugin out of \"engine.remove\" in \"haylen.json\".");
    }

    animation3d::Animator3D animator(nodes::NodeKeys::requireComponent(*engine, tree, node, animation->getAnimatorType()));
    physics::WorldCalls::run([&] { animator.addModifier(name, joined.getModifier(), weight); });
}

HaylenInstance Ragdolls3DService::getInstance(HaylenHandle world, HaylenHandle ragdoll) {
    return {.type = engine->getTypes().get<Ragdoll3D>().getId(), .pointer = &require(world, ragdoll)};
}

Ragdolls3DClient::RagdollOfWorld Ragdolls3DService::fromInstance(HaylenInstance instance) {
    if (instance.pointer == nullptr || instance.type != engine->getTypes().get<Ragdoll3D>().getId()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The object is no \"Ragdoll3D\".");
    }

    const Ragdoll3D& given = *static_cast<const Ragdoll3D*>(instance.pointer);
    const HaylenHandle world = isWhole(given) ? worlds.getHandle(&given.getWorld()) : 0;
    if (world == 0) {
        throw core::ContractError(HAYLEN_RESULT_STALE, "The 3D ragdoll was destroyed.");
    }

    return {.world = world, .ragdoll = getRoot(given)};
}

} // namespace haylen::physics3d
