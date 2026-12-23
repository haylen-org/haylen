#include "3d/procedural/DistanceField3DBinding.hpp"

#include <lua.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <stdexcept>
#include <utility>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "3d/spatial/MeshBvhBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/ValueCheck.hpp"
#include "math/Geometry3DBinding.hpp"
#include "math/Noise3DBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::procedural3d::DistanceField3D;
using haylen::procedural3d::Geometry3D;
using haylen::procedural3d::SurfaceExtraction3D;

DistanceField3D DistanceField3DBinding::Recipe::make() const {
    DistanceField3D field(options);
    if (mesh) {
        static_cast<void>(field.addMesh(mesh->mesh));
    }

    for (const DistanceField3D::Edit& edit : edits) {
        field.apply(edit);
    }

    return field;
}

DistanceField3D::Relief DistanceField3DBinding::readRelief(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kReliefFields, lua::math::Noise3DBinding::kFractalFields});
    DistanceField3D::Relief relief;
    lua_Integer seed = 0;
    fields.read("seed", seed);
    fields.read("frequency", relief.frequency);
    fields.read("amplitude", relief.amplitude);
    lua::math::Noise3DBinding::readFractal(fields, relief.fractal);
    relief.seed = static_cast<std::uint64_t>(seed);
    return relief;
}

DistanceField3D::Edit DistanceField3DBinding::readEdit(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kEditFields, kReliefField});
    DistanceField3D::Edit edit;
    fields.read("operation", edit.operation);
    fields.read("shape", edit.shape.kind);
    fields.read("center", edit.shape.center);
    fields.read("rotation", edit.shape.rotation);
    fields.read("size", edit.shape.size);
    fields.read("rounding", edit.shape.rounding);
    fields.read("radius", edit.shape.radius);
    fields.read("height", edit.shape.height);
    fields.read("tube", edit.shape.tube);
    fields.read("level", edit.shape.level);
    fields.read("blend", edit.blend);
    fields.read("color", edit.color);
    if (fields.push("relief")) {
        edit.shape.relief = readRelief(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    return edit;
}

DistanceField3DBinding::Recipe DistanceField3DBinding::readRecipe(lua_State* L, int index, std::span<const std::string_view> extra) {
    Recipe recipe;
    const std::optional<lua::Options> fields = lua::Options::find(L, index, {kFieldFields, extra});
    if (!fields) {
        return recipe;
    }

    fields->read("width", recipe.options.width);
    fields->read("height", recipe.options.height);
    fields->read("depth", recipe.options.depth);
    fields->read("spacing", recipe.options.spacing);
    fields->read("origin", recipe.options.origin);
    fields->read("band", recipe.options.band);
    if (fields->push("mesh")) {
        recipe.mesh = lua::Userdata::checkShared<lua::spatial3d::ScriptedMesh3D>(L, lua_gettop(L));
        lua_pop(L, 1);
    }

    Procedural3DBinding::readTables(L, *fields, "edits", [L, &recipe](int edit) { recipe.edits.push_back(readEdit(L, edit)); });
    return recipe;
}

SurfaceExtraction3D::Options DistanceField3DBinding::readSurface(lua_State* L, int index, std::span<const std::string_view> extra) {
    SurfaceExtraction3D::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {kSurfaceFields, extra})) {
        fields->read("method", options.method);
        fields->read("region", options.region);
        fields->read("level", options.level);
    }

    return options;
}

int DistanceField3DBinding::pushField(lua_State* L, DistanceField3D field) {
    lua::Userdata::emplace<DistanceField3D>(L, std::make_shared<DistanceField3D>(std::move(field)));
    return 1;
}

int DistanceField3DBinding::newDistanceField(lua_State* L) {
    return pushField(L, readRecipe(L, 1, {}).make());
}

int DistanceField3DBinding::newDistanceFieldAsync(lua_State* L) {
    return lua::AsyncJob::share<DistanceField3D>(L, 1, "procedural3d.newDistanceFieldAsync", [recipe = readRecipe(L, 1, lua::Promise::kTieOptions)] { return recipe.make(); });
}

// Builds the mesh of the surface with `surface(field[, {method, region, level}])`.
int DistanceField3DBinding::surface(lua_State* L) {
    Procedural3DBinding::pushMesh(L, Procedural3DBinding::makeMesh(SurfaceExtraction3D::extract(lua::Userdata::check<DistanceField3D>(L, 1), readSurface(L, 2, {}))));
    return 1;
}

// The job builds a copy of the samples that the region reads, so the app edits the field while the job runs.
int DistanceField3DBinding::surfaceAsync(lua_State* L) {
    const DistanceField3D& field = lua::Userdata::check<DistanceField3D>(L, 1);
    const SurfaceExtraction3D::Options options = readSurface(L, 2, lua::Promise::kTieOptions);
    std::optional<DistanceField3D> part = field.copyRegion(options.region.value_or(field.getBounds()));

    // clang-format off
    return lua::AsyncJob::run(L, 2, "procedural3d.surfaceAsync", [part = std::move(part), options] {
        return Procedural3DBinding::makeMesh(part ? SurfaceExtraction3D::extract(*part, options) : Geometry3D{});
    }, &Procedural3DBinding::pushMesh);
    // clang-format on
}

int DistanceField3DBinding::pushChange(lua_State* L, const std::optional<haylen::math::Box3D>& changed) {
    if (!changed) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *changed);
    return 1;
}

int DistanceField3DBinding::apply(lua_State* L) {
    return pushChange(L, lua::Userdata::check<DistanceField3D>(L, 1).apply(readEdit(L, 2)));
}

int DistanceField3DBinding::addMesh(lua_State* L) {
    return pushChange(L, lua::Userdata::check<DistanceField3D>(L, 1).addMesh(lua::Userdata::check<lua::spatial3d::ScriptedMesh3D>(L, 2).mesh));
}

int DistanceField3DBinding::fill(lua_State* L) {
    DistanceField3D& field = lua::Userdata::check<DistanceField3D>(L, 1);
    luaL_checktype(L, 2, LUA_TFUNCTION);

    // clang-format off
    field.fill([L](haylen::math::Vec3 point) {
        lua_pushvalue(L, 2);
        lua::Stack::push(L, point.x);
        lua::Stack::push(L, point.y);
        lua::Stack::push(L, point.z);
        lua::Runtime::protectedCall(L, 3, 1);
        const auto distance = lua::Converter<float>::fromNumber(lua::ValueCheck::readNumber(L, -1));
        lua_pop(L, 1);
        return distance;
    });
    // clang-format on
    return 0;
}

int DistanceField3DBinding::values(lua_State* L) {
    const std::span<const float> distances = lua::Userdata::check<DistanceField3D>(L, 1).getValues();
    auto buffer = std::make_shared<haylen::core::FloatBuffer>(distances.size());
    buffer->set(0, distances);
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, std::move(buffer));
    return 1;
}

int DistanceField3DBinding::setValues(lua_State* L) {
    DistanceField3D& field = lua::Userdata::check<DistanceField3D>(L, 1);
    if (const haylen::core::FloatBuffer* buffer = lua::Userdata::test<haylen::core::FloatBuffer>(L, 2)) {
        field.setValues(buffer->getValues());
        return 0;
    }

    std::vector<float> distances;
    lua::core::FloatBufferBinding::readNumbers(L, 2, "distances", distances);
    field.setValues(distances);
    return 0;
}

int DistanceField3DBinding::distanceAt(lua_State* L) {
    const std::optional<float> distance = lua::Userdata::check<DistanceField3D>(L, 1).getDistance(lua::Stack::read<haylen::math::Vec3>(L, 2));
    if (!distance) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, *distance);
    return 1;
}

int DistanceField3DBinding::normalAt(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<DistanceField3D>(L, 1).getNormal(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int DistanceField3DBinding::raycast(lua_State* L) {
    const DistanceField3D& field = lua::Userdata::check<DistanceField3D>(L, 1);
    lua::math::Geometry3DBinding::pushHit(L, field.raycast(lua::Stack::read<haylen::math::Ray3D>(L, 2)));
    return 1;
}

int DistanceField3DBinding::copy(lua_State* L) {
    return pushField(L, lua::Userdata::check<DistanceField3D>(L, 1));
}

int DistanceField3DBinding::width(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<DistanceField3D>(L, 1).getOptions().width);
    return 1;
}

int DistanceField3DBinding::height(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<DistanceField3D>(L, 1).getOptions().height);
    return 1;
}

int DistanceField3DBinding::depth(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<DistanceField3D>(L, 1).getOptions().depth);
    return 1;
}

int DistanceField3DBinding::spacing(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<DistanceField3D>(L, 1).getOptions().spacing);
    return 1;
}

int DistanceField3DBinding::origin(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<DistanceField3D>(L, 1).getOptions().origin);
    return 1;
}

int DistanceField3DBinding::band(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<DistanceField3D>(L, 1).getOptions().band);
    return 1;
}

int DistanceField3DBinding::bounds(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<DistanceField3D>(L, 1).getBounds());
    return 1;
}

int DistanceField3DBinding::revision(lua_State* L) {
    lua_pushinteger(L, static_cast<lua_Integer>(lua::Userdata::check<DistanceField3D>(L, 1).getRevision()));
    return 1;
}

void DistanceField3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newDistanceField", &lua::Binding::native<&newDistanceField>},
        {"newDistanceFieldAsync", &lua::Binding::native<&newDistanceFieldAsync>},
        {"surface", &lua::Binding::native<&surface>},
        {"surfaceAsync", &lua::Binding::native<&surfaceAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void DistanceField3DBinding::install(lua_State* L) {
    lua::ClassBuilder<DistanceField3D>(L).function("apply", &lua::Binding::native<&apply>).function("addMesh", &lua::Binding::native<&addMesh>).function("fill", &lua::Binding::native<&fill>).function("values", &lua::Binding::native<&values>).function("setValues", &lua::Binding::native<&setValues>).function("distanceAt", &lua::Binding::native<&distanceAt>).function("normalAt", &lua::Binding::native<&normalAt>).function("raycast", &lua::Binding::native<&raycast>).function("copy", &lua::Binding::native<&copy>).property("width", &lua::Binding::native<&width>).property("height", &lua::Binding::native<&height>).property("depth", &lua::Binding::native<&depth>).property("spacing", &lua::Binding::native<&spacing>).property("origin", &lua::Binding::native<&origin>).property("band", &lua::Binding::native<&band>).property("bounds", &lua::Binding::native<&bounds>).property("revision", &lua::Binding::native<&revision>).install();
}

} // namespace haylen::lua::procedural3d
