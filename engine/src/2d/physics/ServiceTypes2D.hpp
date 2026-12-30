#pragma once

#include <algorithm>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

#include "2d/physics/ContractTypes2D.hpp"
#include "haylen/2d/nodes/Node2D.hpp"
#include "haylen/2d/physics/Bodies2DClient.hpp"
#include "haylen/2d/physics/Bodies2DProvider.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/ContactEvent2D.hpp"
#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/ContactListener2D.hpp"
#include "haylen/2d/physics/ContactPoint2D.hpp"
#include "haylen/2d/physics/Joint2D.hpp"
#include "haylen/2d/physics/Joints2DClient.hpp"
#include "haylen/2d/physics/Joints2DProvider.hpp"
#include "haylen/2d/physics/PhysicsQueryFilter2D.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/RayBatch2D.hpp"
#include "haylen/2d/physics/RaycastHit2D.hpp"
#include "haylen/2d/physics/SensorEvent2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/StepHook2DClient.hpp"
#include "haylen/2d/physics/TopDownVehicle2D.hpp"
#include "haylen/2d/physics/Vehicle2D.hpp"
#include "haylen/2d/physics/Vehicles2DClient.hpp"
#include "haylen/2d/physics/Vehicles2DProvider.hpp"
#include "haylen/2d/physics/Worlds2DClient.hpp"
#include "haylen/2d/physics/Worlds2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

// The types of 2D that the providers of the worlds, the bodies, the joints, the vehicles and the characters take, with the conversions that differ between the dimensions.
struct ServiceTypes2D {
    using Provider = Worlds2DProvider;
    using Client = Worlds2DClient;
    using BodiesProvider = Bodies2DProvider;
    using BodiesClient = Bodies2DClient;
    using JointsProvider = Joints2DProvider;
    using JointsClient = Joints2DClient;
    using VehiclesProvider = Vehicles2DProvider;
    using VehiclesClient = Vehicles2DClient;
    using SimulationClient = Simulation2DClient;
    using Convert = ContractTypes2D;
    using World = PhysicsWorld2D;
    using Body = Body2D;
    using Joint = Joint2D;
    using Vehicle = std::variant<Vehicle2D*, TopDownVehicle2D*>;
    using Node = nodes2d::Node2D;
    using Shape = CollisionShape2D;
    using RayBatch = RayBatch2D;
    using EngineFilter = PhysicsQueryFilter2D;
    using EngineHit = RaycastHit2D;
    using Vector = math::Vec2;
    using Turn = float;
    using Place = Simulation2DClient::BodyTransform;
    using Ray = Simulation2DClient::Ray;
    using QueryFilter = Simulation2DClient::QueryFilter;
    using BodyEntry = Simulation2DClient::BodyEntry;
    using StepHook = StepHook2DClient;
    using ContactListener = ContactListener2D;
    using ContactFilter = ContactFilter2DClient;
    using ContactEvent = ContactEvent2D;
    using EventOfC = HaylenPhysics2DWorlds2DEvent;
    using PointOfC = HaylenPhysics2DContactFilter2DContactPoint;

    static constexpr std::string_view kDimension = "2D";

    [[nodiscard]] static Body2D toBody(PhysicsWorld2D& world, HaylenHandle body) noexcept {
        return {&world, body};
    }

    [[nodiscard]] static Joint2D toJoint(PhysicsWorld2D& world, HaylenHandle joint) noexcept {
        return {&world, joint};
    }

    [[nodiscard]] static PointOfC toPoint(const ContactPoint2D& point) noexcept {
        return ContactFilter2DClient::ContactPoint::toC({.point = point.point, .separation = point.separation, .normalImpulse = point.normalImpulse, .tangentImpulse = point.tangentImpulse});
    }

    [[nodiscard]] static ContactFilter2DClient::Contact toContact(const ContactEvent2D& contact, Convert::ContactPoints& points) noexcept {
        std::ranges::transform(contact.getPoints(), points.begin(), &toPoint);
        return {.first = contact.first.getId(), .second = contact.second.getId(), .hasFirstChild = contact.firstShape.has_value(), .firstChild = contact.firstShape.value_or(0), .hasSecondChild = contact.secondShape.has_value(), .secondChild = contact.secondShape.value_or(0), .normal = contact.normal, .speed = contact.speed, .points = std::span(points.data(), contact.pointCount)};
    }

    [[nodiscard]] static Worlds2DClient::Event toEvent(const ContactEvent2D& contact) noexcept {
        return {.first = contact.first.getId(), .second = contact.second.getId(), .hasFirstShape = contact.firstShape.has_value(), .firstShape = contact.firstShape.value_or(0), .hasSecondShape = contact.secondShape.has_value(), .secondShape = contact.secondShape.value_or(0), .normal = contact.normal, .speed = contact.speed};
    }

    [[nodiscard]] static Worlds2DClient::Event toEvent(const SensorEvent2D& sensor) noexcept {
        return {.first = sensor.sensor.getId(), .second = sensor.visitor.getId(), .hasFirstShape = sensor.sensorShape.has_value(), .firstShape = sensor.sensorShape.value_or(0), .hasSecondShape = sensor.visitorShape.has_value(), .secondShape = sensor.visitorShape.value_or(0)};
    }

    [[nodiscard]] static Place getPlace(const Body2D& body) {
        return {.position = body.getPosition(), .rotation = body.getRotation()};
    }

    static void setPlace(Body2D& body, const Place& place) {
        body.setTransform(place.position, place.rotation);
    }

    static void moveTo(Body2D& body, const Place& place, float seconds) {
        body.moveTo(place.position, place.rotation, seconds);
    }
};

} // namespace haylen::physics2d
