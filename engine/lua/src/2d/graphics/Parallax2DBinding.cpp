#include "2d/graphics/Parallax2DBinding.hpp"

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Parallax2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::graphics2d {

int Parallax2DBinding::offset(lua_State* L) {
    const haylen::graphics2d::Parallax2D& layer = lua::Userdata::check<haylen::graphics2d::Parallax2D>(L, 1);
    const haylen::math::Vec2 shift = layer.getOffset(lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 2));
    lua::Stack::push(L, shift.x);
    lua::Stack::push(L, shift.y);
    return 2;
}

int Parallax2DBinding::draw(lua_State* L) {
    const haylen::graphics2d::Parallax2D& layer = lua::Userdata::check<haylen::graphics2d::Parallax2D>(L, 1);
    const haylen::graphics2d::Camera2D& camera = lua::Userdata::check<haylen::graphics2d::Camera2D>(L, 2);
    layer.draw(lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>(), camera, lua::TypeConverter2D::readDrawOrder(L, 3));
    return 0;
}

void Parallax2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::Parallax2D>(L).field<&haylen::graphics2d::Parallax2D::texture>("texture").field<&haylen::graphics2d::Parallax2D::source>("source").field<&haylen::graphics2d::Parallax2D::position>("position").field<&haylen::graphics2d::Parallax2D::size>("size").field<&haylen::graphics2d::Parallax2D::scrollScale>("scrollScale").field<&haylen::graphics2d::Parallax2D::repeatX>("repeatX").field<&haylen::graphics2d::Parallax2D::repeatY>("repeatY").field<&haylen::graphics2d::Parallax2D::repeatSize>("repeatSize").field<&haylen::graphics2d::Parallax2D::autoscroll>("autoscroll").field<&haylen::graphics2d::Parallax2D::limits>("limits").field<&haylen::graphics2d::Parallax2D::color>("color").method<&haylen::graphics2d::Parallax2D::getScrolled>("scrolled").method<&haylen::graphics2d::Parallax2D::update>("update").function("offset", &lua::Binding::native<&offset>).function("draw", &lua::Binding::native<&draw>).install();
}

} // namespace haylen::lua::graphics2d
