#include "ui/TransformBinding.hpp"

#include <lua.hpp>

#include <cmath>
#include <memory>
#include <stdexcept>

#include "2d/graphics/PolygonShape2DBinding.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::ui {

void TransformBinding::push(lua_State* L, const std::shared_ptr<haylen::ui::Transform>& transform) {
    lua::Userdata::emplace<haylen::ui::Transform>(L, transform);
}

void TransformBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::ui::Transform>(L).checkedField<&haylen::ui::Transform::offset, &checkOffset>("offset").checkedField<&haylen::ui::Transform::scale, &checkScale>("scale").checkedField<&haylen::ui::Transform::opacity, &checkOpacity>("opacity").checkedField<&haylen::ui::Transform::tint, &checkTint>("tint").property("polygon", &lua::Binding::native<&getPolygon>, &lua::Binding::native<&setPolygon>).install();
}

void TransformBinding::checkOffset(const haylen::math::Vec2& value) {
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
        throw std::invalid_argument("The offset of a UI transform needs finite coordinates.");
    }
}

void TransformBinding::checkScale(const haylen::math::Vec2& value) {
    if (!std::isfinite(value.x) || !std::isfinite(value.y)) {
        throw std::invalid_argument("The scale of a UI transform needs finite coordinates.");
    }
}

void TransformBinding::checkOpacity(float value) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument("The opacity of a UI transform is a finite number.");
    }
}

void TransformBinding::checkTint(const haylen::math::Color& value) {
    if (!std::isfinite(value.r) || !std::isfinite(value.g) || !std::isfinite(value.b) || !std::isfinite(value.a)) {
        throw std::invalid_argument("The tint of a UI transform needs finite channels.");
    }
}

int TransformBinding::getPolygon(lua_State* L) {
    const std::shared_ptr<haylen::graphics2d::PolygonShape2D>& polygon = lua::Userdata::check<haylen::ui::Transform>(L, 1).polygon;
    if (polygon == nullptr) {
        lua_pushnil(L);
    } else {
        lua::Userdata::emplace<haylen::graphics2d::PolygonShape2D>(L, polygon);
    }

    return 1;
}

// The polygon is a shape of `graphics2d.newPolygon` or `graphics2d.newMorph`, a table of `newPolygon`, or nil, which gives the node back the form of its style.
int TransformBinding::setPolygon(lua_State* L) {
    haylen::ui::Transform& transform = lua::Userdata::check<haylen::ui::Transform>(L, 1);
    transform.polygon = lua_isnil(L, 3) ? nullptr : graphics2d::PolygonShape2DBinding::read(L, 3);
    return 0;
}

} // namespace haylen::lua::ui
