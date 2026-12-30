#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

#include "3d/physics/ContractTypes3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/physics/Bodies3DClient.hpp"
#include "haylen/3d/physics/Bodies3DProvider.hpp"
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/3d/physics/BodyTransform3D.hpp"
#include "haylen/3d/physics/CollisionShape3D.hpp"
#include "haylen/3d/physics/ContactEvent3D.hpp"
#include "haylen/3d/physics/ContactFilter3DClient.hpp"
#include "haylen/3d/physics/ContactListener3D.hpp"
#include "haylen/3d/physics/ContactPoint3D.hpp"
#include "haylen/3d/physics/Joint3D.hpp"
#include "haylen/3d/physics/Joints3DClient.hpp"
#include "haylen/3d/physics/Joints3DProvider.hpp"
#include "haylen/3d/physics/PhysicsQueryFilter3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"
#include "haylen/3d/physics/RayBatch3D.hpp"
#include "haylen/3d/physics/RaycastHit3D.hpp"
#include "haylen/3d/physics/SensorEvent3D.hpp"
#include "haylen/3d/physics/Simulation3DClient.hpp"
#include "haylen/3d/physics/StepHook3DClient.hpp"
#include "haylen/3d/physics/TrackedVehicle3D.hpp"
#include "haylen/3d/physics/Vehicles3DClient.hpp"
#include "haylen/3d/physics/Vehicles3DProvider.hpp"
#include "haylen/3d/physics/WheeledVehicle3D.hpp"
#include "haylen/3d/physics/Worlds3DClient.hpp"
#include "haylen/3d/physics/Worlds3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec3.hpp"

namespace haylen::physics3d {

// The types of 3D that the providers of the worlds, the bodies, the joints, the vehicles and the characters take, with the conversions that differ between the dimensions.
struct ServiceTypes3D {
    using Provider = Worlds3DProvider;
    using Client = Worlds3DClient;
    using BodiesProvider = Bodies3DProvider;
    using BodiesClient = Bodies3DClient;
    using JointsProvider = Joints3DProvider;
    using JointsClient = Joints3DClient;
    using VehiclesProvider = Vehicles3DProvider;
    using VehiclesClient = Vehicles3DClient;
    using SimulationClient = Simulation3DClient;
    using Convert = ContractTypes3D;
    using World = physics3d::PhysicsWorld3D;
    using Body = physics3d::Body3D;
    using Joint = physics3d::Joint3D;
    using Vehicle = std::variant<WheeledVehicle3D*, TrackedVehicle3D*>;
    using Node = nodes3d::Node3D;
    using Shape = CollisionShape3D;
    using RayBatch = RayBatch3D;
    using EngineFilter = PhysicsQueryFilter3D;
    using EngineHit = RaycastHit3D;
    using Vector = math::Vec3;
    using Turn = math::Vec3;
    using Place = BodyTransform3D;
    using Ray = Simulation3DClient::Ray;
    using QueryFilter = Simulation3DClient::QueryFilter;
    using BodyEntry = Simulation3DClient::BodyEntry;
    using StepHook = StepHook3DClient;
    using ContactListener = ContactListener3D;
    using ContactFilter = ContactFilter3DClient;
    using ContactEvent = ContactEvent3D;
    using EventOfC = HaylenPhysics3DWorlds3DEvent;
    using PointOfC = HaylenPhysics3DContactFilter3DContactPoint;

    static constexpr std::string_view kDimension = "3D";

    [[nodiscard]] static physics3d::Body3D toBody(physics3d::PhysicsWorld3D& world, HaylenHandle body) noexcept {
        return {&world, world.getKey(), body};
    }

    [[nodiscard]] static physics3d::Joint3D toJoint(physics3d::PhysicsWorld3D& world, HaylenHandle joint) noexcept {
        return {&world, world.getKey(), joint};
    }

    [[nodiscard]] static PointOfC toPoint(const ContactPoint3D& point) noexcept {
        return ContactFilter3DClient::ContactPoint::toC({.point = point.point, .separation = point.separation, .normalImpulse = point.normalImpulse});
    }

    [[nodiscard]] static ContactFilter3DClient::Contact toContact(const ContactEvent3D& contact, Convert::ContactPoints& points) noexcept {
        std::ranges::transform(contact.getPoints(), points.begin(), &toPoint);
        return {.first = contact.first.getId(), .second = contact.second.getId(), .normal = contact.normal, .speed = contact.speed, .tangentImpulse = contact.tangentImpulse, .points = std::span(points.data(), contact.pointCount)};
    }

    [[nodiscard]] static Worlds3DClient::Event toEvent(const ContactEvent3D& contact) noexcept {
        return {.first = contact.first.getId(), .second = contact.second.getId(), .normal = contact.normal, .speed = contact.speed, .tangentImpulse = contact.tangentImpulse};
    }

    [[nodiscard]] static Worlds3DClient::Event toEvent(const SensorEvent3D& sensor) noexcept {
        return {.first = sensor.sensor.getId(), .second = sensor.visitor.getId()};
    }

    [[nodiscard]] static Place getPlace(const physics3d::Body3D& body) {
        return ContractTypes3D::toContract(body.getTransform());
    }

    static void setPlace(physics3d::Body3D& body, const Place& place) {
        body.setTransform(ContractTypes3D::fromContract(place));
    }

    static void moveTo(physics3d::Body3D& body, const Place& place, float seconds) {
        body.moveTo(ContractTypes3D::fromContract(place), seconds);
    }
};

} // namespace haylen::physics3d
