#pragma once

#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/Material2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/lua/RegisteredObjects.hpp"

struct lua_State;

namespace haylen::lua::physics2d {

// Installs the `Body2D` class of `haylen.physics2d`. The data of a body lives in the state table of its world, keyed by the body id.
class BodyBinding final {
  public:
    // A drop of a body or a character through one-way platforms lasts this many seconds unless the call names its time.
    static constexpr float kDropSeconds = 0.2F;
    static constexpr std::array<std::string_view, 1> kPushFields{"wake"};
    static constexpr std::array<std::string_view, 3> kLockFields{"x", "y", "rotation"};

    static void install(lua_State* L);

    // Reads the table `{x, y, rotation}` of the motion locks of a body, where a missing key leaves its axis free.
    [[nodiscard]] static haylen::physics2d::Body2D::MotionLocks readLocks(lua_State* L, int index);

  private:
    [[nodiscard]] static lua::RegisteredObjects::Object findObject(lua_State* L, int index);
    [[nodiscard]] static HaylenInstance readObject(lua_State* L, int index);
    static void pushObject(lua_State* L, const void* object);

    static constexpr lua::RegisteredObjects::Access kAccess{.find = &findObject, .read = &readObject, .push = &pushObject};

    [[nodiscard]] static haylen::physics2d::Body2D& check(lua_State* L);

    // Pushes the data table of the world that owns the body at index 1 and the key of the body.
    static void pushDataSlot(lua_State* L, std::uint64_t id);
    [[nodiscard]] static bool readWake(lua_State* L, int index);
    [[nodiscard]] static std::size_t checkChild(lua_State* L, const haylen::physics2d::Body2D& body, int index);

    static int isValid(lua_State* L);
    static int getWorld(lua_State* L);
    static int getType(lua_State* L);
    static int setType(lua_State* L);
    static int getX(lua_State* L);
    static int setX(lua_State* L);
    static int getY(lua_State* L);
    static int setY(lua_State* L);
    static int getPosition(lua_State* L);
    static int setPosition(lua_State* L);
    static int getRotation(lua_State* L);
    static int setRotation(lua_State* L);
    static int getLinearVelocity(lua_State* L);
    static int setLinearVelocity(lua_State* L);
    static int getAngularVelocity(lua_State* L);
    static int setAngularVelocity(lua_State* L);
    static int getMass(lua_State* L);
    static int setMass(lua_State* L);
    static int getCenterOfMass(lua_State* L);
    static int setCenterOfMass(lua_State* L);
    static int getInertia(lua_State* L);
    static int setInertia(lua_State* L);
    static int getWorldCenter(lua_State* L);
    static int isSleepEnabled(lua_State* L);
    static int setSleepEnabled(lua_State* L);
    static int getSleepVelocity(lua_State* L);
    static int setSleepVelocity(lua_State* L);
    static int isAwake(lua_State* L);
    static int setAwake(lua_State* L);
    static int isEnabled(lua_State* L);
    static int setEnabled(lua_State* L);
    static int getLinearDamping(lua_State* L);
    static int setLinearDamping(lua_State* L);
    static int getAngularDamping(lua_State* L);
    static int setAngularDamping(lua_State* L);
    static int getGravityScale(lua_State* L);
    static int setGravityScale(lua_State* L);
    static void pushLocks(lua_State* L, const haylen::physics2d::Body2D::MotionLocks& locks);
    static int getLocks(lua_State* L);
    static int setLocks(lua_State* L);
    static int isBullet(lua_State* L);
    static int setBullet(lua_State* L);
    static int getContinuousThreshold(lua_State* L);
    static int setContinuousThreshold(lua_State* L);
    static int getData(lua_State* L);
    static int setData(lua_State* L);

    static int applyForce(lua_State* L);
    static int applyImpulse(lua_State* L);
    static int applyTorque(lua_State* L);
    static int applyAngularImpulse(lua_State* L);
    static int setTransform(lua_State* L);
    static int moveTo(lua_State* L);
    static int velocityAt(lua_State* L);
    static int resetMass(lua_State* L);
    static int dropThrough(lua_State* L);
    static int isDroppingThrough(lua_State* L);
    static int contacts(lua_State* L);
    static int renderTransform(lua_State* L);
    static int getShape(lua_State* L);
    static int setShape(lua_State* L);
    static int getChildCount(lua_State* L);
    static int addChild(lua_State* L);
    static int removeChild(lua_State* L);
    template <float haylen::physics2d::Material2D::* Field> static int getMaterial(lua_State* L);
    template <float haylen::physics2d::Material2D::* Field> static int setMaterial(lua_State* L);
    static int getOneWay(lua_State* L);
    static int setOneWay(lua_State* L);
    static int getCategory(lua_State* L);
    static int setCategory(lua_State* L);
    static int getMask(lua_State* L);
    static int setMask(lua_State* L);
    static int getGroup(lua_State* L);
    static int setGroup(lua_State* L);
    static int isSensor(lua_State* L);
    static int setSensor(lua_State* L);
    template <bool haylen::physics2d::Body2D::Events::* Field> static int getEvent(lua_State* L);
    template <bool haylen::physics2d::Body2D::Events::* Field> static int setEvent(lua_State* L);
    static int getBounds(lua_State* L);
    static int overlaps(lua_State* L);
    static int outlines(lua_State* L);
    static int occluders(lua_State* L);
    static int destroy(lua_State* L);
    static int moveToWorld(lua_State* L);
    static int equal(lua_State* L);
};

} // namespace haylen::lua::physics2d
