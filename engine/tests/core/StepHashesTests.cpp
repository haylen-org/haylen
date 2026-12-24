#include <gtest/gtest.h>

#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <vector>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/nodes/NodePlacement2D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"
#include "haylen/ai/ResponseCurve.hpp"
#include "haylen/core/Fnv1a.hpp"
#include "haylen/math/ParametricCurve3D.hpp"
#include "haylen/math/Spline2D.hpp"
#include "haylen/math/Spline3D.hpp"
#include "support/BehaviorGraphBuilder.hpp"
#include "support/NavMeshBackends2D.hpp"
#include "support/NavMeshBackends3D.hpp"
#include "support/RecordingBehaviorTarget.hpp"

namespace haylen::core {

// Holds the hash of what the engine computes around a physics step and feeds it with, such as paths, curves, behavior graphs and the places of turned nodes, which is the same to the bit on every platform. The GPU tests build this file too, so the web and Android check it as well. A platform that reaches another hash moves the bodies of a game with rollback apart from those of the other players, so a mismatch is a defect of the engine.
class StepHashesTest : public ::testing::Test {
  protected:
    struct Source {
        std::string_view name{};
        std::uint64_t hash = 0;
        std::uint64_t (*compute)() = nullptr;
    };

    static void mix(Fnv1a<std::uint64_t>& hash, std::initializer_list<float> values) {
        for (const float value : values) {
            hash.mix(std::uint64_t{std::bit_cast<std::uint32_t>(value)});
        }
    }

    // The way of an agent around a round obstacle and a turned box, whose corners bend by its radius.
    static std::uint64_t hashPath2D() {
        navigation2d::SourceGeometry2D source;
        source.addBox({200.0F, 150.0F}, {200.0F, 150.0F});
        navigation2d::NavMesh2D mesh = navigation2d::NavMesh2D::build(test::NavMeshBackends2D::getDelaunay(), source, {});
        static_cast<void>(mesh.addObstacle(navigation2d::NavObstacle2D::circle({130.0F, 150.0F}, 60.0F)));
        static_cast<void>(mesh.addObstacle(navigation2d::NavObstacle2D::box({290.0F, 140.0F}, {20.0F, 90.0F}, 0.4F)));
        mesh.update(nullptr);
        Fnv1a<std::uint64_t> hash;
        for (const math::Vec2 point : mesh.findPath({15.0F, 150.0F}, {385.0F, 160.0F}, {.radius = 8.0F}).points) {
            mix(hash, {point.x, point.y});
        }
        return hash.getValue();
    }

    // The way over a floor around a sphere and a capsule of the bake and a turned box that carves it afterwards.
    static std::uint64_t hashPath3D() {
        navigation3d::SourceGeometry3D source;
        const std::vector<math::Vec3> corners{{-12.0F, 0.0F, -12.0F}, {-12.0F, 0.0F, 12.0F}, {12.0F, 0.0F, 12.0F}, {12.0F, 0.0F, -12.0F}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        source.addMesh(corners, indices);
        source.addSphere({.center = {-5.0F, 0.5F, -4.0F}, .radius = 2.5F});
        source.addCapsule({.start = {4.0F, 1.0F, -1.0F}, .end = {5.5F, 1.0F, 5.0F}, .radius = 1.2F});
        navigation3d::NavMesh3D mesh = navigation3d::NavMesh3D::build(test::NavMeshBackends3D::getRecast(), source, {.obstacles = true});
        static_cast<void>(mesh.addObstacle(navigation3d::NavObstacle3D::box({0.0F, 1.0F, 0.5F}, {0.8F, 1.0F, 3.5F}, 0.6F)));
        mesh.update(nullptr);
        Fnv1a<std::uint64_t> hash;
        for (const math::Vec3 point : mesh.findPath({-10.0F, 0.0F, -9.0F}, {10.0F, 0.0F, 9.0F}).points) {
            mix(hash, {point.x, point.y, point.z});
        }
        return hash.getValue();
    }

    // A path of a mover through points, an arc, a chordal curve and a spring.
    static std::uint64_t hashCurves() {
        const math::Spline2D path({{0.0F, 0.0F}, {40.0F, 90.0F}, {130.0F, 70.0F}, {170.0F, -20.0F}});
        const math::Spline3D arc = math::Spline3D::arcThrough({1.0F, 0.0F, 0.0F}, {0.3F, 1.1F, 0.4F}, {-0.9F, 0.2F, 1.3F});
        const math::Spline3D chordal({{0.0F, 0.0F, 0.0F}, {2.0F, 1.0F, 3.0F}, {5.0F, -1.0F, 4.0F}, {6.0F, 2.0F, 0.0F}}, {.alpha = 0.8F});
        const math::ParametricCurve3D spring = math::ParametricCurve3D::helix({.radius = 0.7F, .pitch = 0.3F, .turns = 5.5F});
        Fnv1a<std::uint64_t> hash;
        for (int step = 0; step <= 64; ++step) {
            const float t = static_cast<float>(step) / 64.0F;
            const math::Vec2 place = path.getPoint(t);
            mix(hash, {place.x, place.y});
            for (const math::Vec3 point : {arc.getPoint(t), chordal.getPoint(t), spring.getPoint(t)}) {
                mix(hash, {point.x, point.y, point.z});
            }
        }
        return hash.getValue();
    }

    // The places of nodes that turn, lean and grow inside one another, as a body of 2D takes them.
    static std::uint64_t hashNodes() {
        math::Transform2D world;
        Fnv1a<std::uint64_t> hash;
        for (int depth = 0; depth < 48; ++depth) {
            const auto step = static_cast<float>(depth);
            world = world * math::Transform2D::compose({3.0F + step, -7.0F}, 0.37F * step, {1.02F, 0.97F}, {0.01F * step, 0.0F});
            const nodes2d::NodePlacement2D placement = nodes2d::NodePlacement2D::of(world);
            mix(hash, {placement.position.x, placement.position.y, placement.rotation, placement.scale.x, placement.scale.y});
        }
        return hash.getValue();
    }

    static std::uint64_t hashResponseCurves() {
        using Shape = ai::ResponseCurve::Shape;
        Fnv1a<std::uint64_t> hash;
        for (const ai::ResponseCurve& curve : {ai::ResponseCurve{.shape = Shape::Polynomial, .exponent = 2.3F}, {.shape = Shape::Logistic, .slope = 9.0F, .shift = 0.5F}, {.shape = Shape::Logit}, {.shape = Shape::Normal, .exponent = 7.0F, .shift = 0.4F}}) {
            for (int step = 0; step <= 64; ++step) {
                mix(hash, {curve.evaluate(static_cast<float>(step) / 64.0F)});
            }
        }
        return hash.getValue();
    }

    // Sends the value of a node of a graph after the node `last` and returns the node that sends it.
    static std::size_t report(test::BehaviorGraphBuilder& builder, std::size_t last, std::size_t source, nodes3d::BehaviorValue3D::Type type) {
        const std::size_t node = builder.addReport(source, "value", type);
        builder.flow(last, "out", node);
        return node;
    }

    // The values and the turn that a behavior graph works out before it moves a node.
    static std::uint64_t hashBehaviorGraph() {
        using Type = nodes3d::BehaviorValue3D::Type;
        test::BehaviorGraphBuilder builder;
        std::size_t last = builder.add("event/onStart");
        for (const std::string_view operation : {"math/sin", "math/cos", "math/tan", "math/asin", "math/acos", "math/atan", "math/sinh", "math/cosh", "math/tanh", "math/asinh", "math/acosh", "math/atanh", "math/exp", "math/log", "math/log2", "math/log10", "math/cbrt"}) {
            const std::size_t node = builder.add(operation);
            builder.set(node, "a", nodes3d::BehaviorValue3D::fromFloat(operation == "math/acosh" ? 1.7 : 0.37));
            last = report(builder, last, node, Type::Float);
        }

        const std::size_t power = builder.add("math/pow");
        builder.set(power, "a", nodes3d::BehaviorValue3D::fromFloat(1.9));
        builder.set(power, "b", nodes3d::BehaviorValue3D::fromFloat(2.3));
        last = report(builder, last, power, Type::Float);

        const std::size_t turn = builder.add("math/quatFromAxisAngle");
        builder.set(turn, "axis", {.type = Type::Float3, .numbers = {0.6, 0.0, 0.8}});
        builder.set(turn, "angle", nodes3d::BehaviorValue3D::fromFloat(1.3));
        const std::size_t part = builder.add("math/quatSlerp");
        builder.link(part, "a", turn);
        builder.set(part, "b", {.type = Type::Float4, .numbers = {0.0, 0.0, 0.0, 1.0}});
        builder.set(part, "c", nodes3d::BehaviorValue3D::fromFloat(0.3));
        static_cast<void>(report(builder, last, part, Type::Float4));

        test::RecordingBehaviorTarget target;
        nodes3d::BehaviorPlayer3D player(builder.compile(), target);
        player.update(0.0);
        Fnv1a<std::uint64_t> hash;
        for (const auto& sent : target.sent) {
            for (const double number : sent.values.at(0).numbers) {
                hash.mix(std::bit_cast<std::uint64_t>(number));
            }
        }
        return hash.getValue();
    }
};

TEST_F(StepHashesTest, EverySourceOfAStepComputesTheSameOnEveryPlatform) {
    const std::vector<Source> sources{
        {"path2d", 441842593707745431U, &hashPath2D}, {"path3d", 14870429126335262288U, &hashPath3D}, {"curves", 11053742154434327443U, &hashCurves}, {"nodes", 4313085410918458680U, &hashNodes}, {"responseCurves", 1506010045538731038U, &hashResponseCurves}, {"behaviorGraph", 15477096172095461529U, &hashBehaviorGraph},
    };
    for (const Source& source : sources) {
        SCOPED_TRACE(source.name);
        EXPECT_EQ(source.compute(), source.hash);
    }
}

} // namespace haylen::core
