#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "haylen/2d/physics/PhysicsCapabilities2D.hpp"
#include "haylen/2d/physics/Simulation2D.hpp"
#include "haylen/2d/physics/Simulation2DClient.hpp"
#include "haylen/contract/HaylenContract.h"

namespace haylen::physics2d {

class LentContactFilter2D;
class Shapes2DService;

// The simulation of a world that a backend of a plugin makes through `haylen.physics2d.Simulation2D`, which lends the shapes of its bodies and queries through `haylen.physics2d.Shapes2D` and releases the simulation as it ends. The shape of each body stays lent while the body has it, and the joints that the last step broke are read once after it, so the world reads them without a call. A call that needs a capability which the backend does not name fails with `unsupported`, while locks that hold no axis need none, and the functions that a backend leaves to its caller follow from the transform, the velocities and the options of the body. A failure of the plugin that `invalid` names throws `std::invalid_argument`, as a backend of the engine does.
class ContractSimulation2D final : public Simulation2D {
  public:
    // The backend is described as a sentence names it, such as `2D physics backend "acme"`.
    ContractSimulation2D(Simulation2DClient simulation, Shapes2DService& lender, const PhysicsCapabilities2D& named, std::string described) noexcept;
    ~ContractSimulation2D() override;

    ContractSimulation2D(const ContractSimulation2D&) = delete;
    ContractSimulation2D& operator=(const ContractSimulation2D&) = delete;

    void step(float deltaSeconds) override;
    void readEvents(Event kind, std::vector<Contact>& contacts) const override;
    [[nodiscard]] std::span<const Break> getJointBreaks() const noexcept override;
    void readMoves(std::vector<Move>& moves) const override;
    void setContactHandler(ContactHandler* handler) override;
    void configure(const WorldSettings2D& settings) override;
    [[nodiscard]] WorldSettings2D getSettings() const override;
    void wakeAll() override;
    [[nodiscard]] WorldStats2D getStats() const override;
    [[nodiscard]] std::size_t getActiveBodyCount() const override;
    void drawDebug(const debug::DebugDrawClient& target) const override;
    [[nodiscard]] std::uint64_t computeStateHash() const override;
    void saveState(std::vector<std::byte>& bytes) const override;
    [[nodiscard]] bool restoreState(std::span<const std::byte> bytes) override;
    [[nodiscard]] std::uint64_t computeLayoutHash() const override;
    [[nodiscard]] BodyId addBody(const Body2D::Options& options) override;
    void destroyBody(BodyId id) override;
    [[nodiscard]] bool isBodyValid(BodyId id) const noexcept override;
    [[nodiscard]] std::size_t getBodySlot(BodyId id) const noexcept override;
    [[nodiscard]] Body2D::Type getBodyType(BodyId id) const override;
    void setBodyType(BodyId id, Body2D::Type value) override;
    [[nodiscard]] Body2D::Transform getBodyTransform(BodyId id) const override;
    void setBodyTransform(BodyId id, const Body2D::Transform& value) override;
    void moveBody(BodyId id, const Body2D::Transform& target, float seconds) override;
    [[nodiscard]] math::Vec2 getBodyVector(BodyId id, BodyVector which) const override;
    void setBodyLinearVelocity(BodyId id, math::Vec2 value) override;
    [[nodiscard]] float getBodyValue(BodyId id, BodyValue which) const override;
    void setBodyValue(BodyId id, BodyValue which, float value) override;
    [[nodiscard]] bool hasBodyFlag(BodyId id, BodyFlag which) const override;
    void setBodyFlag(BodyId id, BodyFlag which, bool value) override;
    [[nodiscard]] bool hasFastRotation(BodyId id) const override;
    [[nodiscard]] Body2D::MotionLocks getMotionLocks(BodyId id) const override;
    void setMotionLocks(BodyId id, const Body2D::MotionLocks& value) override;
    [[nodiscard]] Body2D::MassData getMassData(BodyId id) const override;
    void setMassData(BodyId id, const Body2D::MassData& value) override;
    void resetMass(BodyId id) override;
    [[nodiscard]] math::Vec2 getVelocityAt(BodyId id, math::Vec2 point) const override;
    void pushBody(BodyId id, Push which, math::Vec2 value, std::optional<math::Vec2> point, bool wake) override;
    void turnBody(BodyId id, Push which, float value, bool wake) override;
    void setDroppingThrough(BodyId id, float seconds) override;
    [[nodiscard]] bool isDroppingThrough(BodyId id) const override;
    [[nodiscard]] const BodyShape& getBodyShape(BodyId id) const override;
    void setBodyShape(BodyId id, const BodyShape& value) override;
    void addChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound) override;
    void removeChild(BodyId id, const std::shared_ptr<const CollisionShape2D>& compound, std::size_t index) override;
    void collectOverlaps(BodyId id, std::vector<BodyId>& found) const override;
    [[nodiscard]] math::Rect2D getBodyBounds(BodyId id) const override;
    void readBodyContacts(BodyId id, std::vector<Contact>& contacts) const override;
    [[nodiscard]] bool isTouching(BodyId id) const override;
    [[nodiscard]] std::vector<Body2D::Outline> getBodyOutlines(BodyId id) const override;
    void readParts(BodyId id, Space space, std::vector<Part>& parts) const override;
    void overlapParts(const math::Rect2D& rect, Space space, std::vector<Part>& parts) const override;
    void applyWind(PartId id, math::Vec2 wind, float drag, float lift, bool wake) override;
    [[nodiscard]] std::optional<math::Vec2> getClosestPoint(BodyId id, math::Vec2 point) const override;
    [[nodiscard]] bool isSolidPolygon(std::span<const math::Vec2> points) const override;
    [[nodiscard]] math::Vec2 toWorldPoint(BodyId id, math::Vec2 local) const override;
    [[nodiscard]] math::Vec2 toLocalPoint(BodyId id, math::Vec2 point) const override;
    [[nodiscard]] math::Vec2 toWorldVector(BodyId id, math::Vec2 local) const override;
    [[nodiscard]] JointId addJoint(Joint2D::Type type, BodyId first, std::optional<BodyId> second, const Joint2D::Options& options) override;
    void destroyJoint(JointId id) override;
    [[nodiscard]] bool isJointValid(JointId id) const noexcept override;
    [[nodiscard]] Joint2D::Type getJointType(JointId id) const override;
    [[nodiscard]] std::pair<BodyId, std::optional<BodyId>> getJointBodies(JointId id) const override;
    [[nodiscard]] bool isJointEnabled(JointId id) const override;
    void setJointEnabled(JointId id, bool value) override;
    void collectBodyJoints(BodyId id, std::vector<JointId>& joints) const override;
    [[nodiscard]] float getJointValue(JointId id, JointValue which) const override;
    void setJointValue(JointId id, JointValue which, float value) override;
    [[nodiscard]] math::Vec2 getJointVector(JointId id, JointVector which) const override;
    void setJointVector(JointId id, JointVector which, math::Vec2 value) override;
    [[nodiscard]] Joint2D::Load getJointLoad(JointId id) const override;
    [[nodiscard]] Joint2D::Spring getConstraintSpring(JointId id) const override;
    void setConstraintSpring(JointId id, const Joint2D::Spring& value) override;
    [[nodiscard]] Joint2D::Spring getJointSpring(JointId id) const override;
    void setJointSpring(JointId id, const Joint2D::Spring& value) override;
    [[nodiscard]] Joint2D::Motor getJointMotor(JointId id) const override;
    void setJointMotor(JointId id, const Joint2D::Motor& value) override;
    void setJointLimits(JointId id, float lower, float upper) override;
    [[nodiscard]] std::unique_ptr<CharacterMotion2D> createCharacter(BodyId body, const Character2D::Options& options) override;
    [[nodiscard]] std::optional<Hit> castRay(const math::Ray2D& ray, Collect collect, const QueryFilter& filter) const override;
    void castRayAll(const math::Ray2D& ray, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    [[nodiscard]] std::optional<Hit> castShape(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, Collect collect, const QueryFilter& filter) const override;
    void castShapeAll(const CollisionShape2D& shape, const Body2D::Transform& start, math::Vec2 motion, const QueryFilter& filter, std::vector<Hit>& hits) const override;
    void overlapShape(const CollisionShape2D& shape, const Body2D::Transform& transform, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void queryPoint(math::Vec2 point, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void queryCircle(const math::Circle2D& circle, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void queryRect(const math::Rect2D& rect, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void pick(math::Vec2 point, float radius, const QueryFilter& filter, std::vector<BodyId>& found) const override;
    void findBodies(math::Vec2 center, float reach, std::uint32_t mask, BodyId self, std::vector<Nearby>& found) const override;
    [[nodiscard]] std::optional<BodyId> castLine(math::Vec2 from, math::Vec2 to, std::uint32_t mask, BodyId skipped, BodyId alsoSkipped) const override;
    [[nodiscard]] std::uint32_t getBodyCategory(BodyId id) const override;

    // Keeps the shape that the motion of a character gave its body.
    void keepBodyShape(BodyId id, std::shared_ptr<const CollisionShape2D> shape);

  private:
    // The shape of a body with the handle that lends it to the plugin.
    struct LentBody {
        BodyShape shape;
        HaylenHandle lent = 0;
        bool fastRotation = false;
    };

    void require(bool named, std::string_view lacks) const;

    // Fails for a surface that bodies pass from one side, of the material of a body or of a child of its compound, unless the backend names the capability for it.
    void requireShape(const PhysicsMaterial2D& material, const CollisionShape2D* shape) const;

    // The table of the plugin, whose functions that a backend leaves to its caller may be null.
    [[nodiscard]] const HaylenPhysics2DSimulation2DTable& getTable() const noexcept {
        return *static_cast<const HaylenPhysics2DSimulation2DTable*>(client.getObject().table);
    }

    // Lends the shape of a body in place of the one it had, once the call that takes it succeeded.
    template <typename Call> void replaceShape(BodyId id, const std::shared_ptr<const CollisionShape2D>& shape, Call&& call);

    Simulation2DClient client;
    Shapes2DService& shapes;
    PhysicsCapabilities2D capabilities;
    std::string backend;
    std::unordered_map<BodyId, LentBody> bodies;
    std::vector<Break> breaks;

    // The shapes that bodies changed, which no state of the plugin brings back here, so a state from before a change belongs to another layout.
    std::uint64_t shapeChanges = 0;
    std::unique_ptr<LentContactFilter2D> contactFilter;
};

} // namespace haylen::physics2d
