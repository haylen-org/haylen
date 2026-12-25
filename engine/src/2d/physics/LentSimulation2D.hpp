#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CharacterMotion2DClient.hpp"
#include "haylen/2d/physics/ContactFilter2DClient.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/2d/physics/Simulation2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DebugDrawClient.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::physics2d {

class ContractContactFilter2D;
class Shapes2DService;

// The simulation of a backend of the engine lent through `haylen.physics2d.Simulation2D`, such as a simulation of the built-in backend that a backend of a plugin wraps, which keeps the simulation until the receiver releases it. It reads the shapes of the calls through `haylen.physics2d.Shapes2D`, and the lists it writes come from storage that later calls reuse, so a call allocates nothing once its lists fit. A failure of the simulation that `std::invalid_argument` reports answers `invalid`.
class LentSimulation2D final : public Simulation2DProvider {
  public:
    // Lends the simulation and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static Simulation2DClient lend(std::unique_ptr<Simulation2D> simulation, Shapes2DService& shapes);

    ~LentSimulation2D() override;

    void step(float deltaSeconds) noexcept override;
    void readEvents(Simulation2DClient::Event kind, HaylenSink sink) noexcept override;
    void readJointBreaks(HaylenSink sink) noexcept override;
    void readMoves(HaylenSink sink) noexcept override;
    void setContactFilter(ContactFilter2DClient value) noexcept override;
    void configure(const Simulation2DClient::Settings& options) override;
    [[nodiscard]] Simulation2DClient::Settings getSettings() noexcept override;
    void wakeAll() noexcept override;
    [[nodiscard]] Simulation2DClient::Stats getStats() noexcept override;
    [[nodiscard]] std::uint64_t getActiveBodyCount() noexcept override;
    void drawDebug(debug::DebugDrawClient target) noexcept override;
    [[nodiscard]] std::uint64_t computeStateHash() noexcept override;
    void saveState(HaylenSink sink) noexcept override;
    [[nodiscard]] bool restoreState(std::span<const std::byte> state) noexcept override;
    [[nodiscard]] std::uint64_t computeLayoutHash() noexcept override;
    [[nodiscard]] HaylenHandle addBody(const Simulation2DClient::BodyOptions& options) override;
    void destroyBody(HaylenHandle body) noexcept override;
    [[nodiscard]] bool isBodyValid(HaylenHandle body) noexcept override;
    [[nodiscard]] std::uint64_t getBodySlot(HaylenHandle body) noexcept override;
    [[nodiscard]] Simulation2DClient::BodyType getBodyType(HaylenHandle body) noexcept override;
    void setBodyType(HaylenHandle body, Simulation2DClient::BodyType value) noexcept override;
    [[nodiscard]] Simulation2DClient::BodyTransform getBodyTransform(HaylenHandle body) noexcept override;
    void setBodyTransform(HaylenHandle body, const Simulation2DClient::BodyTransform& value) override;
    void moveBody(HaylenHandle body, const Simulation2DClient::BodyTransform& target, float seconds) override;
    [[nodiscard]] math::Vec2 getBodyVector(HaylenHandle body, Simulation2DClient::BodyVector which) noexcept override;
    void setBodyLinearVelocity(HaylenHandle body, math::Vec2 value) noexcept override;
    [[nodiscard]] float getBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which) noexcept override;
    void setBodyValue(HaylenHandle body, Simulation2DClient::BodyValue which, float value) noexcept override;
    [[nodiscard]] bool hasBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept override;
    void enableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept override;
    void disableBodyFlag(HaylenHandle body, Simulation2DClient::BodyFlag which) noexcept override;
    [[nodiscard]] bool hasFastRotation(HaylenHandle body) noexcept override;
    [[nodiscard]] Simulation2DClient::MotionLocks getMotionLocks(HaylenHandle body) noexcept override;
    void setMotionLocks(HaylenHandle body, const Simulation2DClient::MotionLocks& value) override;
    [[nodiscard]] Simulation2DClient::MassData getMassData(HaylenHandle body) noexcept override;
    void setMassData(HaylenHandle body, const Simulation2DClient::MassData& value) override;
    void resetMass(HaylenHandle body) noexcept override;
    [[nodiscard]] math::Vec2 getVelocityAt(HaylenHandle body, math::Vec2 point) noexcept override;
    void pushBody(HaylenHandle body, const Simulation2DClient::Push& push) override;
    void turnBody(HaylenHandle body, const Simulation2DClient::Turn& turn) override;
    void setDroppingThrough(HaylenHandle body, float seconds) noexcept override;
    [[nodiscard]] bool isDroppingThrough(HaylenHandle body) noexcept override;
    void setBodyShape(HaylenHandle body, const Simulation2DClient::BodyShape& shape) override;
    void addChild(HaylenHandle body, HaylenHandle compound) override;
    void removeChild(HaylenHandle body, HaylenHandle compound, std::uint32_t index) noexcept override;
    void collectOverlaps(HaylenHandle body, HaylenSink sink) noexcept override;
    [[nodiscard]] math::Rect2D getBodyBounds(HaylenHandle body) noexcept override;
    void readBodyContacts(HaylenHandle body, HaylenSink sink) noexcept override;
    [[nodiscard]] bool isTouching(HaylenHandle body) noexcept override;
    void readBodyOutlines(HaylenHandle body, HaylenSink sink) noexcept override;
    void readParts(HaylenHandle body, Simulation2DClient::Space space, HaylenSink sink) noexcept override;
    void overlapParts(math::Rect2D area, Simulation2DClient::Space space, HaylenSink sink) noexcept override;
    void applyWind(HaylenHandle part, const Simulation2DClient::Wind& wind) override;
    [[nodiscard]] Simulation2DClient::ClosestPoint getClosestPoint(HaylenHandle body, math::Vec2 point) noexcept override;
    [[nodiscard]] bool isSolidPolygon(std::span<const HaylenVec2> points) noexcept override;
    [[nodiscard]] math::Vec2 toWorldPoint(HaylenHandle body, math::Vec2 local) noexcept override;
    [[nodiscard]] math::Vec2 toLocalPoint(HaylenHandle body, math::Vec2 point) noexcept override;
    [[nodiscard]] math::Vec2 toWorldVector(HaylenHandle body, math::Vec2 local) noexcept override;
    [[nodiscard]] HaylenHandle addJoint(const Simulation2DClient::JointOptions& options) override;
    void destroyJoint(HaylenHandle joint) noexcept override;
    [[nodiscard]] bool isJointValid(HaylenHandle joint) noexcept override;
    [[nodiscard]] Simulation2DClient::JointType getJointType(HaylenHandle joint) noexcept override;
    [[nodiscard]] Simulation2DClient::JointBodies getJointBodies(HaylenHandle joint) noexcept override;
    [[nodiscard]] bool isJointEnabled(HaylenHandle joint) noexcept override;
    void enableJoint(HaylenHandle joint) noexcept override;
    void disableJoint(HaylenHandle joint) noexcept override;
    void collectBodyJoints(HaylenHandle body, HaylenSink sink) noexcept override;
    [[nodiscard]] float getJointValue(HaylenHandle joint, Simulation2DClient::JointValue which) noexcept override;
    void setJointValue(HaylenHandle joint, Simulation2DClient::JointValue which, float value) noexcept override;
    [[nodiscard]] math::Vec2 getJointVector(HaylenHandle joint, Simulation2DClient::JointVector which) noexcept override;
    void setJointVector(HaylenHandle joint, Simulation2DClient::JointVector which, math::Vec2 value) noexcept override;
    [[nodiscard]] Simulation2DClient::Load getJointLoad(HaylenHandle joint) noexcept override;
    [[nodiscard]] Simulation2DClient::Spring getConstraintSpring(HaylenHandle joint) noexcept override;
    void setConstraintSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) override;
    [[nodiscard]] Simulation2DClient::Spring getJointSpring(HaylenHandle joint) noexcept override;
    void setJointSpring(HaylenHandle joint, const Simulation2DClient::Spring& value) override;
    [[nodiscard]] Simulation2DClient::Motor getJointMotor(HaylenHandle joint) noexcept override;
    void setJointMotor(HaylenHandle joint, const Simulation2DClient::Motor& value) override;
    void setJointLimits(HaylenHandle joint, float lower, float upper) noexcept override;
    [[nodiscard]] CharacterMotion2DClient createCharacter(HaylenHandle body, const Simulation2DClient::CharacterOptions& options) override;
    [[nodiscard]] Simulation2DClient::Hit castRay(const Simulation2DClient::Ray& ray, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) override;
    void castRayAll(const Simulation2DClient::Ray& ray, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    [[nodiscard]] Simulation2DClient::Hit castShape(const Simulation2DClient::ShapeCast& cast, Simulation2DClient::Collect collect, const Simulation2DClient::QueryFilter& filter) override;
    void castShapeAll(const Simulation2DClient::ShapeCast& cast, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    void overlapShape(HaylenHandle shape, const Simulation2DClient::BodyTransform& transform, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    void queryPoint(math::Vec2 point, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    void queryCircle(const Simulation2DClient::Circle& circle, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    void queryRect(math::Rect2D area, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    void pick(math::Vec2 point, float radius, const Simulation2DClient::QueryFilter& filter, HaylenSink sink) override;
    void findBodies(const Simulation2DClient::Search& search, HaylenSink sink) override;
    [[nodiscard]] HaylenHandle castLine(const Simulation2DClient::Line& line) override;
    [[nodiscard]] std::uint32_t getBodyCategory(HaylenHandle body) noexcept override;
    void release() noexcept override;

  private:
    LentSimulation2D(std::unique_ptr<Simulation2D> lent, Shapes2DService& lender) noexcept;

    void writeContacts(HaylenSink sink);
    void writeBodies(HaylenSink sink);
    void writeParts(HaylenSink sink);
    static void writeHits(HaylenSink sink, std::vector<Simulation2D::Hit>& found);

    std::unique_ptr<Simulation2D> simulation;
    Shapes2DService& shapes;
    std::unique_ptr<ContractContactFilter2D> contactFilter;
    std::vector<Simulation2D::Contact> contacts;
    std::vector<Simulation2D::Move> moves;
    std::vector<Simulation2D::BodyId> bodies;
    std::vector<Simulation2D::JointId> joints;
    std::vector<Simulation2D::Part> parts;
    std::vector<Simulation2D::Hit> hits;
    std::vector<HaylenVec2> outlinePoints;
    std::vector<std::byte> saved;
};

} // namespace haylen::physics2d
