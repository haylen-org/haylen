#include "3d/procedural/Erosion3DBinding.hpp"

#include <cstdint>
#include <utility>

#include "core/FloatBufferBinding.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::procedural3d {

using haylen::core::FloatBuffer;
using haylen::procedural3d::Erosion3D;

Erosion3DBinding::Ground Erosion3DBinding::readGround(lua_State* L, std::span<const std::string_view> extra) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kFields, extra});
    Ground ground;
    fields.read("width", ground.grid.width);
    fields.read("depth", ground.grid.depth);
    fields.read("spacing", ground.grid.spacing);
    if (fields.push("heights")) {
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "heights", ground.heights);
        lua_pop(L, 1);
    }

    if (fields.push("rain")) {
        lua::Table::requireType(L, "rain", LUA_TTABLE);
        const lua::Options drops(L, lua_gettop(L), {kRainFields});
        Erosion3D::Rain& rain = ground.options.rain.emplace();
        lua_Integer seed = 0;
        drops.read("seed", seed);
        drops.read("drops", rain.drops);
        drops.read("steps", rain.steps);
        drops.read("inertia", rain.inertia);
        drops.read("capacity", rain.capacity);
        drops.read("erosion", rain.erosion);
        drops.read("deposition", rain.deposition);
        drops.read("gravity", rain.gravity);
        drops.read("radius", rain.radius);
        rain.seed = static_cast<std::uint64_t>(seed);
        lua_pop(L, 1);
    }

    if (fields.push("slides")) {
        lua::Table::requireType(L, "slides", LUA_TTABLE);
        const lua::Options slope(L, lua_gettop(L), {kSlidesFields});
        Erosion3D::Slides& slides = ground.options.slides.emplace();
        slope.read("passes", slides.passes);
        slope.read("restAngle", slides.restAngle);
        slope.read("rate", slides.rate);
        lua_pop(L, 1);
    }

    return ground;
}

std::shared_ptr<FloatBuffer> Erosion3DBinding::toBuffer(std::span<const float> values) {
    auto buffer = std::make_shared<FloatBuffer>(values.size());
    buffer->set(0, values);
    return buffer;
}

Erosion3DBinding::Result Erosion3DBinding::wear(Ground ground) {
    const Erosion3D::Marks marks = Erosion3D::erode(ground.heights, ground.grid, ground.options);
    return {toBuffer(ground.heights), toBuffer(marks.worn), toBuffer(marks.settled)};
}

void Erosion3DBinding::pushResult(lua_State* L, const Result& result) {
    lua_createtable(L, 0, 3);
    lua::Userdata::emplace<FloatBuffer>(L, result.heights);
    lua_setfield(L, -2, "heights");
    lua::Userdata::emplace<FloatBuffer>(L, result.worn);
    lua_setfield(L, -2, "worn");
    lua::Userdata::emplace<FloatBuffer>(L, result.settled);
    lua_setfield(L, -2, "settled");
}

int Erosion3DBinding::erode(lua_State* L) {
    pushResult(L, wear(readGround(L, {})));
    return 1;
}

int Erosion3DBinding::erodeAsync(lua_State* L) {
    return lua::AsyncJob::run(L, 1, "procedural3d.erodeAsync", [ground = readGround(L, lua::Promise::kTieOptions)]() mutable { return wear(std::move(ground)); }, &pushResult);
}

void Erosion3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"erode", &lua::Binding::native<&erode>},
        {"erodeAsync", &lua::Binding::native<&erodeAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::procedural3d
