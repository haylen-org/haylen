#include "2d/graphics/Sprite2DBinding.hpp"

#include <cstdint>
#include <span>
#include <vector>

#include "debug/PickRegistry.hpp"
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

template <typename Handle> int Sprite2DBinding::pushHandle(lua_State* L, const Handle& handle) {
    if (!handle.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, handle);
    return 1;
}

template <typename Handle> Handle Sprite2DBinding::readHandle(lua_State* L, int index) {
    return lua_isnil(L, index) ? Handle{} : lua::Stack::read<Handle>(L, index);
}

int Sprite2DBinding::getSource(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).source);
    return 1;
}

int Sprite2DBinding::setSource(lua_State* L) {
    haylen::graphics2d::Sprite2D& sprite = lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1);
    sprite.source = lua::Stack::read<haylen::math::Rect2D>(L, 3);
    sprite.outline.reset();
    return 0;
}

int Sprite2DBinding::getTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).texture);
    return 1;
}

int Sprite2DBinding::setTexture(lua_State* L) {
    haylen::graphics2d::Sprite2D& sprite = lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1);
    sprite.texture = lua::Stack::read<haylen::graphics::Texture>(L, 3);
    sprite.outline.reset();
    return 0;
}

// The outline is the list of its corners as shares of the source, or nil for a sprite that draws its rectangle.
int Sprite2DBinding::outline(lua_State* L) {
    const haylen::graphics2d::Sprite2D& sprite = lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1);
    if (!sprite.outline) {
        lua_pushnil(L);
        return 1;
    }

    const std::span<const haylen::math::Vec2> corners = sprite.outline->getCorners();
    lua::Stack::push(L, std::vector<haylen::math::Vec2>(corners.begin(), corners.end()));
    return 1;
}

int Sprite2DBinding::getMaterial(lua_State* L) {
    return pushHandle(L, lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).order.material);
}

int Sprite2DBinding::setMaterial(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).order.material = readHandle<haylen::graphics2d::Material2D>(L, 3);
    return 0;
}

int Sprite2DBinding::getNormalMap(lua_State* L) {
    return pushHandle(L, lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).order.normalMap);
}

int Sprite2DBinding::setNormalMap(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).order.normalMap = readHandle<haylen::graphics::Texture>(L, 3);
    return 0;
}

int Sprite2DBinding::getPartMask(lua_State* L) {
    return pushHandle(L, lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).order.partMask);
}

int Sprite2DBinding::setPartMask(lua_State* L) {
    lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1).order.partMask = readHandle<haylen::graphics::Texture>(L, 3);
    return 0;
}

int Sprite2DBinding::draw(lua_State* L) {
    const haylen::graphics2d::Sprite2D& sprite = lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 1);
    haylen::graphics2d::Renderer2D& renderer = lua::Runtime::getEngine(L).getService<haylen::graphics2d::Renderer2D>();
    renderer.draw(sprite);
    if (renderer.isPicking()) {
        offerPick(L, renderer, sprite);
    }

    return 0;
}

void Sprite2DBinding::offerPick(lua_State* L, haylen::graphics2d::Renderer2D& renderer, const haylen::graphics2d::Sprite2D& sprite) {
    const std::uint64_t owner = haylen::debug::Picking::ownerOf(&sprite);
    if (renderer.isPickSearching()) {
        lua::debug::PickRegistry::remember(L, 1, owner, nullptr);
    }

    const haylen::math::Vec2 natural = sprite.source.isEmpty() ? sprite.texture.getSize() : sprite.source.getSize();
    renderer.offerPick({.owner = owner}, place(sprite, natural), sprite.order.layer);
}

haylen::debug::Picking::Placement Sprite2DBinding::place(const haylen::graphics2d::Sprite2D& sprite, haylen::math::Vec2 naturalSize) {
    const haylen::math::Vec2 size = sprite.size.isZero() ? naturalSize : sprite.size;
    const haylen::math::Rect2D area{-sprite.pivot.x * size.x, -sprite.pivot.y * size.y, size.x, size.y};
    const haylen::math::Transform2D placed = haylen::math::Transform2D::compose(sprite.position, sprite.rotation, sprite.scale);
    haylen::debug::Picking::Placement placement{.position = sprite.position, .rotation = sprite.rotation, .scale = sprite.scale};
    placement.outline = {placed.apply(area.getMin()), placed.apply({area.getRight(), area.y}), placed.apply(area.getMax()), placed.apply({area.x, area.getBottom()})};
    return placement;
}

void Sprite2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::graphics2d::Sprite2D>(L).property("texture", &lua::Binding::native<&getTexture>, &lua::Binding::native<&setTexture>).nestedField<&haylen::graphics2d::Sprite2D::position, &haylen::math::Vec2::x>("x").nestedField<&haylen::graphics2d::Sprite2D::position, &haylen::math::Vec2::y>("y").field<&haylen::graphics2d::Sprite2D::position>("position").nestedField<&haylen::graphics2d::Sprite2D::size, &haylen::math::Vec2::x>("width").nestedField<&haylen::graphics2d::Sprite2D::size, &haylen::math::Vec2::y>("height").nestedField<&haylen::graphics2d::Sprite2D::scale, &haylen::math::Vec2::x>("scaleX").nestedField<&haylen::graphics2d::Sprite2D::scale, &haylen::math::Vec2::y>("scaleY").nestedField<&haylen::graphics2d::Sprite2D::pivot, &haylen::math::Vec2::x>("pivotX").nestedField<&haylen::graphics2d::Sprite2D::pivot, &haylen::math::Vec2::y>("pivotY").field<&haylen::graphics2d::Sprite2D::rotation>("rotation").field<&haylen::graphics2d::Sprite2D::tilt>("tilt").field<&haylen::graphics2d::Sprite2D::color>("color").field<&haylen::graphics2d::Sprite2D::flash>("flash").property("source", &lua::Binding::native<&getSource>, &lua::Binding::native<&setSource>).property("outline", &lua::Binding::native<&outline>).nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::layer>("layer").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::depth>("depth").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::sortOffset>("sortOffset").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::sortId>("sortId").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::visibility>("visibility").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::blend>("blend").property("material", &lua::Binding::native<&getMaterial>, &lua::Binding::native<&setMaterial>).property("partMask", &lua::Binding::native<&getPartMask>, &lua::Binding::native<&setPartMask>).field<&haylen::graphics2d::Sprite2D::partColors>("partColors").field<&haylen::graphics2d::Sprite2D::effect>("effect").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::distortion>("distortion").property("normalMap", &lua::Binding::native<&getNormalMap>, &lua::Binding::native<&setNormalMap>).nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::specular>("specular").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::shininess>("shininess").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::emission>("emission").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::lightMask>("lightMask").nestedField<&haylen::graphics2d::Sprite2D::order, &haylen::graphics2d::DrawOrder2D::unshaded>("unshaded").nestedField<&haylen::graphics2d::Sprite2D::flip, &haylen::graphics2d::SpriteFlip2D::horizontal>("flipHorizontal").nestedField<&haylen::graphics2d::Sprite2D::flip, &haylen::graphics2d::SpriteFlip2D::vertical>("flipVertical").nestedField<&haylen::graphics2d::Sprite2D::flip, &haylen::graphics2d::SpriteFlip2D::diagonal>("flipDiagonal").function("draw", &lua::Binding::native<&draw>).install();
}

} // namespace haylen::lua::graphics2d
