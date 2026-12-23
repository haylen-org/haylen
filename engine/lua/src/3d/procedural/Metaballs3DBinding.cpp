#include "3d/procedural/Metaballs3DBinding.hpp"

#include <format>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/graphics/Mesh3DBinding.hpp"
#include "3d/procedural/Procedural3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::procedural3d {

using haylen::core::FloatBuffer;
using haylen::graphics3d::Mesh3D;
using haylen::graphics3d::MeshData3D;
using haylen::graphics3d::MetaballMesh3D;
using haylen::procedural3d::Geometry3D;
using haylen::procedural3d::Metaballs3D;

Metaballs3DBinding::Held::Held(haylen::core::Engine& engine, const MetaballMesh3D::Options& options) : mesh(engine.getGraphics(), engine.getFrameComposer(), engine.getJobs(), engine.getService<haylen::graphics3d::Graphics3DPlugin>().getShaders(), options) {}

Metaballs3D::Options Metaballs3DBinding::readSurface(const lua::Options& fields) {
    Metaballs3D::Options options;
    fields.read("box", options.box);
    fields.read("spacing", options.spacing);
    fields.read("reach", options.reach);
    return options;
}

void Metaballs3DBinding::readBalls(lua_State* L, int index, std::vector<Metaballs3D::Ball>& balls) {
    balls.clear();
    if (const FloatBuffer* buffer = lua::Userdata::test<FloatBuffer>(L, index)) {
        readNumbers(buffer->getValues(), balls);
        return;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, index));
    for (lua_Integer place = 1; place <= count; ++place) {
        lua_rawgeti(L, index, place);
        lua::Table::requireItemType(L, "balls", place, LUA_TTABLE);
        readBall(L, balls.emplace_back());
        lua_pop(L, 1);
    }
}

void Metaballs3DBinding::readBall(lua_State* L, Metaballs3D::Ball& ball) {
    // clang-format off
    lua::Table::readFields(L, -1, kBallFields, {}, [L, &ball](std::string_view field) {
        if (field == "position") {
            lua::Table::readValue(L, field, ball.position);
        } else if (field == "radius") {
            lua::Table::readValue(L, field, ball.radius);
        } else if (field == "strength") {
            lua::Table::readValue(L, field, ball.strength);
        } else {
            lua::Table::readValue(L, field, ball.color);
        }
    });
    // clang-format on
}

void Metaballs3DBinding::readNumbers(std::span<const float> numbers, std::vector<Metaballs3D::Ball>& balls) {
    if (numbers.size() % kBallNumbers != 0) {
        throw std::invalid_argument(std::format("A buffer of balls holds {} numbers for each one, its x, y, z, radius, strength, red, green and blue, and this one holds {}.", kBallNumbers, numbers.size()));
    }

    for (std::size_t first = 0; first < numbers.size(); first += kBallNumbers) {
        const std::span<const float> ball = numbers.subspan(first, kBallNumbers);
        balls.push_back({.position = {ball[0], ball[1], ball[2]}, .radius = ball[3], .strength = ball[4], .color = {ball[5], ball[6], ball[7], 1.0F}});
    }
}

std::shared_ptr<MeshData3D> Metaballs3DBinding::build(Metaballs3D& surface, std::span<const Metaballs3D::Ball> balls, haylen::core::JobSystem& jobs) {
    Geometry3D geometry;
    surface.build(balls, jobs, geometry);
    return Procedural3DBinding::makeMesh(std::move(geometry));
}

// Makes a mesh of balls that move with `newMetaballMesh([{box, spacing, reach, maxTriangles, compute}])`, which `update` gives its surface.
int Metaballs3DBinding::newMetaballMesh(lua_State* L) {
    MetaballMesh3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kSurfaceFields, kMeshFields})) {
        options.surface = readSurface(*fields);
        fields->read("maxTriangles", options.maxTriangles);
        fields->read("compute", options.compute);
    }

    lua::Userdata::emplace<Held>(L, std::make_shared<Held>(lua::Runtime::getEngine(L), options));
    return 1;
}

// Builds the surface of balls once with `metaballs(balls[, {box, spacing, reach}])`, or returns nil where no ball reaches into the box.
int Metaballs3DBinding::metaballs(lua_State* L) {
    std::vector<Metaballs3D::Ball> balls;
    readBalls(L, 1, balls);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSurfaceFields});
    Metaballs3D surface(fields ? readSurface(*fields) : Metaballs3D::Options{});
    Procedural3DBinding::pushMesh(L, build(surface, balls, lua::Runtime::getEngine(L).getJobs()));
    return 1;
}

int Metaballs3DBinding::metaballsAsync(lua_State* L) {
    std::vector<Metaballs3D::Ball> balls;
    readBalls(L, 1, balls);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kSurfaceFields, lua::Promise::kTieOptions});
    Metaballs3D surface(fields ? readSurface(*fields) : Metaballs3D::Options{});
    haylen::core::JobSystem& jobs = lua::Runtime::getEngine(L).getJobs();
    return lua::AsyncJob::run(L, 2, "procedural3d.metaballsAsync", [surface = std::move(surface), balls = std::move(balls), &jobs]() mutable { return build(surface, balls, jobs); }, &Procedural3DBinding::pushMesh);
}

// Gives the mesh the surface of the balls with `update(balls)`.
int Metaballs3DBinding::update(lua_State* L) {
    Held& held = lua::Userdata::check<Held>(L, 1);
    readBalls(L, 2, held.balls);
    held.mesh.update(held.balls);
    return 0;
}

int Metaballs3DBinding::getMesh(lua_State* L) {
    lua::Userdata::emplace<Mesh3D>(L, lua::Userdata::check<Held>(L, 1).mesh.getMesh());
    return 1;
}

int Metaballs3DBinding::getMaxTriangles(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<Held>(L, 1).mesh.getMaxTriangles()));
    return 1;
}

int Metaballs3DBinding::isComputed(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<Held>(L, 1).mesh.isComputed() ? 1 : 0);
    return 1;
}

void Metaballs3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"metaballs", &lua::Binding::native<&metaballs>},
        {"metaballsAsync", &lua::Binding::native<&metaballsAsync>},
        {"newMetaballMesh", &lua::Binding::native<&newMetaballMesh>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void Metaballs3DBinding::install(lua_State* L) {
    lua::ClassBuilder<Held>(L).function("update", &lua::Binding::native<&update>).property("mesh", &lua::Binding::native<&getMesh>).property("maxTriangles", &lua::Binding::native<&getMaxTriangles>).property("computed", &lua::Binding::native<&isComputed>).install();
}

} // namespace haylen::lua::procedural3d
