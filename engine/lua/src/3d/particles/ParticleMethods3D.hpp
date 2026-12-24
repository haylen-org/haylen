#pragma once

#include <lua.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>

#include "3d/graphics/ClipGroup3DBinding.hpp"
#include "3d/particles/HeightField3DBinding.hpp"
#include "3d/particles/VectorField3DBinding.hpp"
#include "3d/physics/Body3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "3d/procedural/DistanceField3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/particles/PlacedDistanceField3D.hpp"
#include "haylen/3d/particles/PlacedVectorField3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::lua::particles3d {

// The methods and the properties that the emitters, the systems, the trails, the fluids and the cloths of 3D share in Lua.
template <typename T> class ParticleMethods3D final {
  public:
    // Adds what everything that moves and dies has: its place, its clip group, `clear`, `count` and `alive`.
    static void addPlace(lua::ClassBuilder<T>& builder) {
        // clang-format off
        builder.template method<&T::clear>("clear")
            .template accessor<&T::getPosition, &T::setPosition>("position")
            .property("x", &lua::Binding::native<&getAxis<&haylen::math::Vec3::x>>, &lua::Binding::native<&setAxis<&haylen::math::Vec3::x>>)
            .property("y", &lua::Binding::native<&getAxis<&haylen::math::Vec3::y>>, &lua::Binding::native<&setAxis<&haylen::math::Vec3::y>>)
            .property("z", &lua::Binding::native<&getAxis<&haylen::math::Vec3::z>>, &lua::Binding::native<&setAxis<&haylen::math::Vec3::z>>)
            .property("count", &lua::Binding::method<&T::getCount>)
            .property("alive", &lua::Binding::method<&T::isAlive>);
        // clang-format on
        lua::graphics3d::ClipGroup3DBinding::addProperty(builder);
    }

    // Adds `setCollisionField`, for whatever stops at the surface of a distance field.
    static void addCollisionField(lua::ClassBuilder<T>& builder) {
        builder.function("setCollisionField", &lua::Binding::native<&setCollisionField>);
    }

    // Adds `readPositions`, for what copies its places into a float buffer.
    static void addPositions(lua::ClassBuilder<T>& builder) {
        builder.function("readPositions", &lua::Binding::native<&readPositions>);
    }

    // Adds what one emitter and a system of emitters do.
    static void addEmission(lua::ClassBuilder<T>& builder) {
        addCollisionField(builder);
        // clang-format off
        builder.function("update", &lua::Binding::native<&update>)
            .template method<&T::restart>("restart")
            .function("setCollisionWorld", &lua::Binding::native<&setCollisionWorld>)
            .function("setCollisionHeights", &lua::Binding::native<&setCollisionHeights>)
            .function("setVectorField", &lua::Binding::native<&setVectorField>)
            .template accessor<&T::getRotation, &T::setRotation>("rotation")
            .template accessor<&T::getScale, &T::setScale>("scale")
            .template accessor<&T::isEmitting, &T::setEmitting>("emitting");
        // clang-format on
    }

  private:
    static constexpr std::array<std::string_view, 1> kFilterFields{"mask"};
    static constexpr std::array<std::string_view, 1> kPlaceFields{"position"};
    static constexpr std::array<std::string_view, 4> kVectorFields{"position", "strength", "grip", "space"};

    template <auto Axis> static int getAxis(lua_State* L) {
        lua::Stack::push(L, lua::Userdata::check<T>(L, 1).getPosition().*Axis);
        return 1;
    }

    // The value of a property set arrives after the object and the name.
    template <auto Axis> static int setAxis(lua_State* L) {
        T& particles = lua::Userdata::check<T>(L, 1);
        haylen::math::Vec3 position = particles.getPosition();
        position.*Axis = lua::Stack::read<float>(L, 3);
        particles.setPosition(position);
        return 0;
    }

    static int update(lua_State* L) {
        lua::Userdata::check<T>(L, 1).update(lua::Stack::read<float>(L, 2), lua::Runtime::getEngine(L).getJobs());
        return 0;
    }

    // Collides the particles with the bodies of a physics world with `setCollisionWorld(world[, {mask}])`, or with none with `nil`.
    static int setCollisionWorld(lua_State* L) {
        T& particles = lua::Userdata::check<T>(L, 1);
        if (lua_isnoneornil(L, 2)) {
            particles.setCollisionWorld(nullptr);
            return 0;
        }

        std::uint32_t mask = ~std::uint32_t{0};
        const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kFilterFields});
        if (fields && fields->push("mask")) {
            mask = lua::physics3d::Body3DBinding::readCategories(L, -1, "the world collision of particles", "mask");
            lua_pop(L, 1);
        }

        particles.setCollisionWorld(lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 2), mask);
        return 0;
    }

    static int setCollisionHeights(lua_State* L) {
        T& particles = lua::Userdata::check<T>(L, 1);
        if (lua_isnoneornil(L, 2)) {
            particles.setCollisionHeights(nullptr);
            return 0;
        }

        particles.setCollisionHeights(lua::Userdata::checkShared<haylen::particles3d::HeightField3D>(L, 2));
        return 0;
    }

    static int setCollisionField(lua_State* L) {
        T& particles = lua::Userdata::check<T>(L, 1);
        haylen::particles3d::PlacedDistanceField3D placed;
        if (!lua_isnoneornil(L, 2)) {
            placed.field = lua::Userdata::checkShared<haylen::procedural3d::DistanceField3D>(L, 2);
        }

        if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kPlaceFields})) {
            fields->read("position", placed.position);
        }

        particles.setCollisionField(placed);
        return 0;
    }

    // Copies the places with `readPositions(buffer[, first])` and returns how many fit.
    static int readPositions(lua_State* L) {
        const T& particles = lua::Userdata::check<T>(L, 1);
        lua::Stack::push(L, particles.readPositions(lua::core::FloatBufferBinding::readRange(L, 2)));
        return 1;
    }

    static int setVectorField(lua_State* L) {
        T& particles = lua::Userdata::check<T>(L, 1);
        haylen::particles3d::PlacedVectorField3D placed;
        if (!lua_isnoneornil(L, 2)) {
            placed.field = lua::Userdata::checkShared<haylen::particles3d::VectorField3D>(L, 2);
        }

        if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kVectorFields})) {
            fields->read("position", placed.position);
            fields->read("strength", placed.strength);
            fields->read("grip", placed.grip);
            fields->read("space", placed.space);
        }

        particles.setVectorField(placed);
        return 0;
    }
};

} // namespace haylen::lua::particles3d
