#include "3d/physics/GltfPhysics3DBinding.hpp"

#include <memory>
#include <optional>
#include <stdexcept>

#include "3d/gltf/Gltf3DBinding.hpp"
#include "3d/physics/Joint3DBinding.hpp"
#include "3d/physics/Physics3DBinding.hpp"
#include "haylen/3d/physics/Physics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "runtime/KeptObjects.hpp"

namespace haylen::lua::physics3d {

GltfPhysics3DBinding::Physics& GltfPhysics3DBinding::check(lua_State* L) {
    ScriptedPhysics& scripted = lua::Userdata::check<ScriptedPhysics>(L, 1);
    if (scripted.world->isDestroyed()) {
        throw std::runtime_error("The 3D physics world of the glTF physics was destroyed.");
    }

    if (!scripted.helper.isValid()) {
        throw std::runtime_error("The glTF physics was destroyed.");
    }

    return scripted.helper;
}

// The value may be a field of the options, which the raised sentence names by what it expects.
std::size_t GltfPhysics3DBinding::readIndex(lua_State* L, int index, const char* what) {
    luaL_argcheck(L, lua_istable(L, index), index, what);
    lua_getfield(L, index, "index");
    int whole = 0;
    const lua_Integer place = lua_tointegerx(L, -1, &whole);
    lua_pop(L, 1);
    luaL_argcheck(L, whole != 0 && place >= 0, index, what);
    return static_cast<std::size_t>(place);
}

// Makes the physics of a document with `world:addGltf(document[, {scene, position, rotation}])`, whose collision systems are the categories of the app. Its user value is the table of the world object and the document object.
int GltfPhysics3DBinding::addGltf(lua_State* L) {
    const std::shared_ptr<haylen::physics3d::PhysicsWorld3D>& world = lua::Userdata::checkShared<haylen::physics3d::PhysicsWorld3D>(L, 1);
    const haylen::gltf::GltfDocument3D& document = *lua::Userdata::checkShared<haylen::gltf::GltfDocument3D>(L, 2);
    Physics::Options options;
    options.categories = &lua::Runtime::getEngine(L).getService<haylen::physics3d::Physics3DPlugin>().getCategories();
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kOptionFields});
        if (lua_getfield(L, 3, "scene") != LUA_TNIL) {
            options.scene = readIndex(L, lua_gettop(L), "a scene table of the glTF document expected");
        }

        lua_pop(L, 1);
        fields.read("position", options.transform.position);
        fields.read("rotation", options.transform.rotation);
    }

    lua::Userdata::emplace<ScriptedPhysics>(L, world, document, options);
    lua_createtable(L, 2, 0);
    lua_pushvalue(L, 1);
    lua_rawseti(L, -2, kWorldSlot);
    lua_pushvalue(L, 2);
    lua_rawseti(L, -2, kDocumentSlot);
    lua_setiuservalue(L, -2, 1);
    lua::KeptObjects::keep(L, 1, -1);
    return 1;
}

void GltfPhysics3DBinding::pushNode(lua_State* L, std::size_t node) {
    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kDocumentSlot);
    lua_getfield(L, -1, "nodes");
    lua_rawgeti(L, -1, static_cast<lua_Integer>(node + 1));
    lua_replace(L, -4);
    lua_pop(L, 2);
}

// Returns the body of the node table at index 2 with `physics:body(node)`, or nil.
int GltfPhysics3DBinding::body(lua_State* L) {
    const std::optional<haylen::physics3d::Body3D> found = check(L).findBody(readIndex(L, 2, "a node table of the glTF document expected"));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kWorldSlot);
    Physics3DBinding::pushBody(L, -1, *found);
    return 1;
}

int GltfPhysics3DBinding::joint(lua_State* L) {
    const std::optional<haylen::physics3d::Joint3D> found = check(L).findJoint(readIndex(L, 2, "a node table of the glTF document expected"));
    if (!found) {
        lua_pushnil(L);
        return 1;
    }

    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kWorldSlot);
    Joint3DBinding::push(L, -1, *found);
    return 1;
}

// Returns a list of `{node, body}` in the order of the nodes.
int GltfPhysics3DBinding::getBodies(lua_State* L) {
    const Physics& physics = check(L);
    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kWorldSlot);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(physics.getBodies().size()), 0);
    for (std::size_t index = 0; index < physics.getBodies().size(); ++index) {
        const Physics::NodeBody& entry = physics.getBodies()[index];
        lua_createtable(L, 0, 2);
        pushNode(L, entry.node);
        lua_setfield(L, -2, "node");
        Physics3DBinding::pushBody(L, world, entry.body);
        lua_setfield(L, -2, "body");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Returns a list of `{node, joint}` in the order of the nodes.
int GltfPhysics3DBinding::getJoints(lua_State* L) {
    const Physics& physics = check(L);
    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kWorldSlot);
    const int world = lua_gettop(L);
    lua_createtable(L, static_cast<int>(physics.getJoints().size()), 0);
    for (std::size_t index = 0; index < physics.getJoints().size(); ++index) {
        const Physics::NodeJoint& entry = physics.getJoints()[index];
        lua_createtable(L, 0, 2);
        pushNode(L, entry.node);
        lua_setfield(L, -2, "node");
        Joint3DBinding::push(L, world, entry.joint);
        lua_setfield(L, -2, "joint");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int GltfPhysics3DBinding::destroy(lua_State* L) {
    lua::Userdata::check<ScriptedPhysics>(L, 1).helper.destroy();
    lua_getiuservalue(L, 1, 1);
    lua_rawgeti(L, -1, kWorldSlot);
    lua::KeptObjects::release(L, -1, 1);
    return 0;
}

int GltfPhysics3DBinding::isValid(lua_State* L) {
    const ScriptedPhysics& scripted = lua::Userdata::check<ScriptedPhysics>(L, 1);
    lua::Stack::push(L, !scripted.world->isDestroyed() && scripted.helper.isValid());
    return 1;
}

void GltfPhysics3DBinding::install(lua_State* L) {
    lua::ClassBuilder<ScriptedPhysics>(L).function("body", &lua::Binding::native<&body>).function("joint", &lua::Binding::native<&joint>).function("destroy", &lua::Binding::native<&destroy>).property("bodies", &lua::Binding::native<&getBodies>).property("joints", &lua::Binding::native<&getJoints>).property("valid", &lua::Binding::native<&isValid>).install();
}

} // namespace haylen::lua::physics3d
