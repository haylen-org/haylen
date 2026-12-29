#include "2d/graphics/DistanceField2DBinding.hpp"

#include <lua.hpp>

#include <exception>
#include <memory>
#include <utility>

#include "2d/lighting/Occluder2DBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics2d {

DistanceField2DBinding::Shapes DistanceField2DBinding::scratch;

haylen::graphics2d::DistanceField2D::Shapes DistanceField2DBinding::Shapes::view() const noexcept {
    return {.occluders = std::span(occluders).first(occluderCount), .circles = circles, .boxes = boxes};
}

int DistanceField2DBinding::create(lua_State* L) {
    haylen::graphics2d::DistanceField2D::Options options;
    const lua::Options fields(L, 1, {kOptionFields});
    fields.read("area", options.area);
    fields.read("columns", options.columns);
    fields.read("rows", options.rows);
    lua::Userdata::emplace<haylen::graphics2d::DistanceField2D>(L, std::make_shared<haylen::graphics2d::DistanceField2D>(options));
    return 1;
}

void DistanceField2DBinding::readShapes(lua_State* L, int index, Shapes& shapes) {
    shapes.occluderCount = 0;
    shapes.circles.clear();
    shapes.boxes.clear();
    luaL_checktype(L, index, LUA_TTABLE);
    lua::Table::checkFields(L, index, {kShapeFields});

    if (lua_getfield(L, index, "occluders") != LUA_TNIL) {
        lua::Table::requireType(L, "occluders", LUA_TTABLE);
        const lua_Integer count = luaL_len(L, -1);
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            if (shapes.occluderCount == shapes.occluders.size()) {
                shapes.occluders.emplace_back();
            }

            lighting2d::Occluder2DBinding::read(L, -1, shapes.occluders[shapes.occluderCount]);
            ++shapes.occluderCount;
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "circles") != LUA_TNIL) {
        lua::Table::requireType(L, "circles", LUA_TTABLE);
        const lua_Integer count = luaL_len(L, -1);
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            shapes.circles.push_back(lua::Stack::read<haylen::math::Circle2D>(L, -1));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    if (lua_getfield(L, index, "boxes") != LUA_TNIL) {
        lua::Table::requireType(L, "boxes", LUA_TTABLE);
        const lua_Integer count = luaL_len(L, -1);
        for (lua_Integer item = 1; item <= count; ++item) {
            lua_rawgeti(L, -1, item);
            shapes.boxes.push_back(lua::Stack::read<haylen::math::Rect2D>(L, -1));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
}

// Measures the shapes with `field:build({occluders, circles, boxes})` and writes the texture, on the frame thread.
int DistanceField2DBinding::build(lua_State* L) {
    haylen::graphics2d::DistanceField2D& field = lua::Userdata::check<haylen::graphics2d::DistanceField2D>(L, 1);
    readShapes(L, 2, scratch);
    field.build(scratch.view());
    field.upload(lua::Runtime::getEngine(L).getGraphics());
    return 0;
}

// Measures a copy of the shapes on the task pool with `field:buildAsync(shapes[, {owner, cancel}])`, and the field takes the result and writes its texture on the frame thread once the build ends, so the field draws what it held until then. An owner or a cancellation that gives the promise up leaves the field as it was.
int DistanceField2DBinding::buildAsync(lua_State* L) {
    const std::shared_ptr<haylen::graphics2d::DistanceField2D>& field = lua::Userdata::checkShared<haylen::graphics2d::DistanceField2D>(L, 1);
    auto shapes = std::make_shared<Shapes>();
    readShapes(L, 2, *shapes);
    lua::Promise::checkOptions(L, 3);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto steps = std::make_shared<haylen::core::LifetimeSource>();
    const std::shared_ptr<haylen::graphics2d::DistanceField2D> built = field->beginBuild();
    // clang-format off
    engine.getJobs().run([built, shapes] {
        built->build(shapes->view());
        return built;
    }, [&engine, promise, field](haylen::core::Result<std::shared_ptr<haylen::graphics2d::DistanceField2D>> result) {
        settleBuild(engine, promise, field, std::move(result));
    }, {.owner = steps->getLifetime()});
    // clang-format on
    promise.tie(L, 3, "field:buildAsync", [steps] { steps->end(); });
    promise.push(L);
    return 1;
}

void DistanceField2DBinding::settleBuild(haylen::core::Engine& engine, const lua::Promise& promise, const std::shared_ptr<haylen::graphics2d::DistanceField2D>& field, haylen::core::Result<std::shared_ptr<haylen::graphics2d::DistanceField2D>> result) {
    if (!result.isOk()) {
        promise.reject(std::move(result).getFailure());
        return;
    }

    // A texture that finds no room on the device rejects the promise like a build that failed.
    try {
        if (field->take(std::move(*result.getValue()))) {
            field->upload(engine.getGraphics());
        }
    } catch (const std::exception& error) {
        promise.reject(haylen::core::Failure::from(error));
        return;
    }

    promise.resolveWith([field](lua_State* state) { lua::Userdata::emplace<haylen::graphics2d::DistanceField2D>(state, field); });
}

int DistanceField2DBinding::draw(lua_State* L) {
    const haylen::graphics2d::DistanceField2D& field = lua::Userdata::check<haylen::graphics2d::DistanceField2D>(L, 1);
    haylen::graphics2d::Renderer2D::DistanceFieldStyle style;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        // clang-format off
        lua::Table::readFields(L, 2, kStyleFields, {lua::TypeConverter2D::kDrawOrderFields}, [L, &style](std::string_view key) {
            readStyleField(L, key, style);
        });
        // clang-format on
    }

    lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>().drawDistanceField(field, style, lua::TypeConverter2D::readDrawOrder(L, 2, {kStyleFields}));
    return 0;
}

void DistanceField2DBinding::readStyleField(lua_State* L, std::string_view key, haylen::graphics2d::Renderer2D::DistanceFieldStyle& style) {
    if (key == "fill") {
        lua::Table::readValue(L, key, style.fill);
    } else if (key == "outlineColor") {
        lua::Table::readValue(L, key, style.outlineColor);
    } else if (key == "outlineWidth") {
        lua::Table::readValue(L, key, style.outlineWidth);
    } else if (key == "glowColor") {
        lua::Table::readValue(L, key, style.glowColor);
    } else if (key == "glowRadius") {
        lua::Table::readValue(L, key, style.glowRadius);
    } else if (key == "light") {
        lua::Table::readValue(L, key, style.light);
    } else if (key == "shadowColor") {
        lua::Table::readValue(L, key, style.shadowColor);
    } else {
        lua::Table::readValue(L, key, style.softness);
    }
}

void DistanceField2DBinding::install(lua_State* L) {
    using Field = haylen::graphics2d::DistanceField2D;
    lua::ClassBuilder<Field>(L).function("build", &lua::Binding::native<&build>).function("buildAsync", &lua::Binding::native<&buildAsync>).method<&Field::getDistance>("distanceAt").method<&Field::getNormal>("normalAt").property("area", &lua::Binding::method<&Field::getArea>).property("columns", &lua::Binding::method<&Field::getColumns>).property("rows", &lua::Binding::method<&Field::getRows>).property("cellSize", &lua::Binding::method<&Field::getCellSize>).property("texture", &lua::Binding::method<&Field::getTexture>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<Field>>).install();
}

} // namespace haylen::lua::graphics2d
