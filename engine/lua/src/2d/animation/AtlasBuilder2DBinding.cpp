#include "2d/animation/AtlasBuilder2DBinding.hpp"

#include <lua.hpp>

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include "graphics/ImageBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

int AtlasBuilder2DBinding::create(lua_State* L) {
    lua::Userdata::emplace<haylen::animation2d::AtlasBuilder2D>(L, std::make_shared<haylen::animation2d::AtlasBuilder2D>());
    return 1;
}

haylen::animation2d::AtlasBuilder2D::Options AtlasBuilder2DBinding::readOptions(lua_State* L, int index, std::span<const std::string_view> extra) {
    haylen::animation2d::AtlasBuilder2D::Options options;
    const haylen::graphics::Device& device = lua::Runtime::getEngine(L).getGraphics();
    const int largest = device.getMaxTextureSize();
    options.texture = device.settleFilter(options.texture);
    if (lua_isnoneornil(L, index)) {
        options.maxSize = std::min(options.maxSize, largest);
        return options;
    }

    options.texture = lua::TypeConverter::readTextureOptions(L, index, {kOptionFields, extra}, options.texture);
    const lua::Options fields = lua::Options::unchecked(L, index);
    fields.read("padding", options.padding);
    fields.read("extrude", options.extrude);
    fields.read("maxSize", options.maxSize);
    fields.read("trim", options.trim);
    fields.read("outlineCorners", options.outlineCorners);
    options.maxSize = std::min(options.maxSize, largest);
    return options;
}

// Adds a frame with `add(name, image, rect)`, the whole image without a rectangle.
int AtlasBuilder2DBinding::add(lua_State* L) {
    haylen::animation2d::AtlasBuilder2D& builder = lua::Userdata::check<haylen::animation2d::AtlasBuilder2D>(L, 1);
    std::string name(lua::Stack::read<std::string_view>(L, 2));
    const std::shared_ptr<haylen::graphics::Image> image = lua::Userdata::checkShared<haylen::graphics::Image>(L, 3);
    std::optional<haylen::graphics::Image::Area> area;
    if (!lua_isnoneornil(L, 4)) {
        const auto rect = lua::Stack::read<haylen::math::Rect2D>(L, 4);
        area = haylen::graphics::Image::Area{static_cast<int>(std::lround(rect.x)), static_cast<int>(std::lround(rect.y)), static_cast<int>(std::lround(rect.width)), static_cast<int>(std::lround(rect.height))};
    }

    builder.add(std::move(name), image, area);
    return 0;
}

// Adds the frames and animations of an atlas with `addAtlas(prefix, atlas, image)`, where the image holds the pixels of the texture of the atlas.
int AtlasBuilder2DBinding::addAtlas(lua_State* L) {
    lua::Userdata::check<haylen::animation2d::AtlasBuilder2D>(L, 1).addAtlas(lua::Stack::read<std::string_view>(L, 2), lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 3), lua::Userdata::checkShared<haylen::graphics::Image>(L, 4));
    return 0;
}

int AtlasBuilder2DBinding::build(lua_State* L) {
    const haylen::animation2d::AtlasBuilder2D::Options options = readOptions(L, 2, {});
    haylen::animation2d::AtlasBuilder2D::Packed packed = lua::Userdata::check<haylen::animation2d::AtlasBuilder2D>(L, 1).pack(options);
    haylen::graphics::Texture texture = lua::Runtime::getEngine(L).getGraphics().createTexture(packed.image, options.texture);
    lua::Stack::push(L, std::make_shared<haylen::animation2d::SpriteAtlas2D>(haylen::animation2d::AtlasBuilder2D::finish(std::move(packed), std::move(texture))));
    return 1;
}

// Packs a copy of the builder on the task pool and makes the texture on the frame thread, so adding more to the builder meanwhile changes nothing of this atlas.
int AtlasBuilder2DBinding::buildAsync(lua_State* L) {
    const haylen::animation2d::AtlasBuilder2D::Options options = readOptions(L, 2, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 2);
    auto builder = std::make_shared<const haylen::animation2d::AtlasBuilder2D>(lua::Userdata::check<haylen::animation2d::AtlasBuilder2D>(L, 1));
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    // clang-format off
    engine.getJobs().run([builder, options] { return builder->pack(options); }, [promise, device = &engine.getGraphics(), options](haylen::core::Result<haylen::animation2d::AtlasBuilder2D::Packed> result) {
        if (!result.isOk()) {
            promise.reject(std::move(result).getFailure());
            return;
        }

        std::shared_ptr<haylen::animation2d::SpriteAtlas2D> atlas;
        try {
            haylen::graphics::Texture texture = device->createTexture(result.getValue().image, options.texture);
            atlas = std::make_shared<haylen::animation2d::SpriteAtlas2D>(haylen::animation2d::AtlasBuilder2D::finish(std::move(result).getValue(), std::move(texture)));
        } catch (const std::exception& error) {
            promise.reject(haylen::core::Failure::from(error));
            return;
        }

        promise.resolveWith([atlas](lua_State* state) { lua::Stack::push(state, atlas); });
    });
    // clang-format on
    promise.tie(L, 2, "builder:buildAsync");
    promise.push(L);
    return 1;
}

int AtlasBuilder2DBinding::getSize(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::AtlasBuilder2D>(L, 1).size());
    return 1;
}

void AtlasBuilder2DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::animation2d::AtlasBuilder2D>(L).function("add", &lua::Binding::native<&add>).function("addAtlas", &lua::Binding::native<&addAtlas>).function("build", &lua::Binding::native<&build>).function("buildAsync", &lua::Binding::native<&buildAsync>).property("size", &lua::Binding::native<&getSize>).install();
}

} // namespace haylen::lua::animation2d
