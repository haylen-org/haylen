#include "2d/animation/Animation2DBinding.hpp"

#include <array>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "2d/animation/AnimatedBatch2DBinding.hpp"
#include "2d/animation/Animator2DBinding.hpp"
#include "2d/animation/AtlasBuilder2DBinding.hpp"
#include "2d/animation/BoneMask2DBinding.hpp"
#include "2d/animation/Chain2DBinding.hpp"
#include "2d/animation/ClipPlayer2DBinding.hpp"
#include "2d/animation/Pose2DBinding.hpp"
#include "2d/animation/Skeleton2DBinding.hpp"
#include "2d/animation/SkeletonModifier2DBinding.hpp"
#include "2d/animation/SpriteAnimator2DBinding.hpp"
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAtlas2D.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/NineSlice2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/lua/2d/TypeConverter2D.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"

namespace haylen::lua::animation2d {

float Animation2DBinding::readFramesPerSecond(lua_State* L, const lua::Options& fields, int index) {
    float framesPerSecond = 10.0F;
    fields.read("framesPerSecond", framesPerSecond);
    luaL_argcheck(L, framesPerSecond > 0.0F, index, "framesPerSecond must be positive");
    return framesPerSecond;
}

// Cuts a grid animation with `fromGrid(texture, {frameWidth, frameHeight, cells = {1, 2, 3}, framesPerSecond, ticksPerFrame, loop, margin = {x, y}, spacing = {x, y}})`. Cells count from one, left to right and top to bottom.
int Animation2DBinding::fromGrid(lua_State* L) {
    haylen::graphics::Texture texture = lua::Stack::read<haylen::graphics::Texture>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kGridFields});

    haylen::animation2d::SpriteAnimation2D::GridOptions options;
    fields.read("frameWidth", options.frameSize.x);
    fields.read("frameHeight", options.frameSize.y);
    fields.read("loop", options.loop);
    fields.read("margin", options.margin);
    fields.read("spacing", options.spacing);
    fields.read("ticksPerFrame", options.ticksPerFrame);
    options.framesPerSecond = readFramesPerSecond(L, fields, 2);
    std::vector<int> cells;
    fields.read("cells", cells);

    for (const int cell : cells) {
        options.cells.push_back(cell - 1);
    }

    lua::Userdata::emplace<haylen::animation2d::SpriteAnimation2D>(L, haylen::animation2d::SpriteAnimation2D::fromGrid(std::move(texture), options));
    return 1;
}

// Builds an animation from frames with `fromFrames(texture, {frame, ...}, {framesPerSecond, loop})`, where a frame is a source rectangle or a table with its source and data.
int Animation2DBinding::fromFrames(lua_State* L) {
    haylen::animation2d::SpriteAnimation2D animation{.texture = lua::Stack::read<haylen::graphics::Texture>(L, 1)};
    luaL_checktype(L, 2, LUA_TTABLE);
    float fps = 10.0F;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kTimingFields});
        fps = readFramesPerSecond(L, fields, 3);
        fields.read("loop", animation.loop);
    }

    const auto count = static_cast<lua_Integer>(luaL_len(L, 2));
    luaL_argcheck(L, count > 0, 2, "expected at least one frame");
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, 2, index);
        animation.frames.push_back(readFrame(L, -1, 1.0F / fps));
        lua_pop(L, 1);
    }

    animation.validate();
    lua::Userdata::emplace<haylen::animation2d::SpriteAnimation2D>(L, std::move(animation));
    return 1;
}

haylen::animation2d::SpriteFrame2D Animation2DBinding::readFrame(lua_State* L, int index, float duration) {
    const int table = lua_absindex(L, index);
    if (lua_type(L, table) != LUA_TTABLE || lua_getfield(L, table, "source") == LUA_TNIL) {
        if (lua_type(L, table) == LUA_TTABLE) {
            lua_pop(L, 1);
        }

        const haylen::math::Rect2D source = lua::Stack::read<haylen::math::Rect2D>(L, table);
        return {.source = source, .originalSize = source.getSize(), .duration = duration};
    }

    lua_pop(L, 1);
    const lua::Options tableFields(L, table, {kFrameFields});
    haylen::animation2d::SpriteFrame2D frame{.duration = duration};
    tableFields.read("source", frame.source);
    frame.originalSize = frame.source.getSize();
    tableFields.read("offset", frame.offset);
    tableFields.read("originalSize", frame.originalSize);
    tableFields.read("duration", frame.duration);
    tableFields.read("ticks", frame.ticks);
    if (lua_getfield(L, table, "pivot") != LUA_TNIL) {
        frame.pivot = lua::Stack::read<haylen::math::Vec2>(L, -1);
    }

    lua_pop(L, 1);
    tableFields.read("events", frame.events);

    if (lua_getfield(L, table, "boxes") != LUA_TNIL) {
        lua::Table::requireType(L, "boxes", LUA_TTABLE);
        const int boxes = lua_gettop(L);
        for (lua_Integer place = 1; place <= static_cast<lua_Integer>(luaL_len(L, boxes)); ++place) {
            lua_rawgeti(L, boxes, place);
            lua::Table::requireItemType(L, "boxes", place, LUA_TTABLE);
            const lua::Options topFields(L, -1, {kBoxFields});
            haylen::animation2d::SpriteFrame2D::Box box;
            topFields.read("name", box.name);
            topFields.read("x", box.area.x);
            topFields.read("y", box.area.y);
            topFields.read("width", box.area.width);
            topFields.read("height", box.area.height);
            frame.boxes.push_back(std::move(box));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);

    if (lua_getfield(L, table, "points") != LUA_TNIL) {
        lua::Table::requireType(L, "points", LUA_TTABLE);
        const int points = lua_gettop(L);
        for (lua_Integer place = 1; place <= static_cast<lua_Integer>(luaL_len(L, points)); ++place) {
            lua_rawgeti(L, points, place);
            lua::Table::requireItemType(L, "points", place, LUA_TTABLE);
            const lua::Options topFields(L, -1, {kPointFields});
            haylen::animation2d::SpriteFrame2D::Point point;
            topFields.read("name", point.name);
            topFields.read("x", point.position.x);
            topFields.read("y", point.position.y);
            frame.points.push_back(std::move(point));
            lua_pop(L, 1);
        }
    }

    lua_pop(L, 1);
    return frame;
}

// Describes a frame as a table with its source, trim offset, original size, duration, ticks, pivot, boxes, points, events and outline.
void Animation2DBinding::pushFrame(lua_State* L, const haylen::animation2d::SpriteFrame2D& frame) {
    lua_createtable(L, 0, 9);
    lua::Stack::push(L, frame.source);
    lua_setfield(L, -2, "source");
    lua::Stack::push(L, frame.offset);
    lua_setfield(L, -2, "offset");
    lua::Stack::push(L, frame.originalSize);
    lua_setfield(L, -2, "originalSize");
    lua::Stack::push(L, frame.duration);
    lua_setfield(L, -2, "duration");
    lua::Stack::push(L, frame.ticks);
    lua_setfield(L, -2, "ticks");
    if (frame.pivot) {
        lua::Stack::push(L, *frame.pivot);
        lua_setfield(L, -2, "pivot");
    }

    lua_createtable(L, static_cast<int>(frame.boxes.size()), 0);
    for (std::size_t index = 0; index < frame.boxes.size(); ++index) {
        lua_createtable(L, 0, 5);
        lua::Stack::push(L, frame.boxes[index].name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, frame.boxes[index].area.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, frame.boxes[index].area.y);
        lua_setfield(L, -2, "y");
        lua::Stack::push(L, frame.boxes[index].area.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, frame.boxes[index].area.height);
        lua_setfield(L, -2, "height");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "boxes");
    lua_createtable(L, static_cast<int>(frame.points.size()), 0);
    for (std::size_t index = 0; index < frame.points.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, frame.points[index].name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, frame.points[index].position.x);
        lua_setfield(L, -2, "x");
        lua::Stack::push(L, frame.points[index].position.y);
        lua_setfield(L, -2, "y");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "points");
    lua::Stack::push(L, frame.events);
    lua_setfield(L, -2, "events");
    if (frame.outline) {
        const std::span<const haylen::math::Vec2> corners = frame.outline->getCorners();
        lua::Stack::push(L, std::vector<haylen::math::Vec2>(corners.begin(), corners.end()));
        lua_setfield(L, -2, "outline");
    }
}

int Animation2DBinding::animationDuration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1).getDuration());
    return 1;
}

int Animation2DBinding::animationCycleDuration(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1).getCycleDuration());
    return 1;
}

int Animation2DBinding::animationFrameCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1).frames.size());
    return 1;
}

int Animation2DBinding::animationTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1).texture);
    return 1;
}

int Animation2DBinding::animationFrame(lua_State* L) {
    const haylen::animation2d::SpriteAnimation2D& animation = lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= animation.frames.size(), 2, "frame index out of range");
    lua::Stack::push(L, animation.frames[static_cast<std::size_t>(index - 1)].source);
    return 1;
}

int Animation2DBinding::animationFrameAt(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1).frameAt(lua::Stack::read<double>(L, 2)) + 1);
    return 1;
}

int Animation2DBinding::animationFrameData(lua_State* L) {
    const haylen::animation2d::SpriteAnimation2D& animation = lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= animation.frames.size(), 2, "frame index out of range");
    pushFrame(L, animation.frames[static_cast<std::size_t>(index - 1)]);
    return 1;
}

int Animation2DBinding::animationAddEvent(lua_State* L) {
    haylen::animation2d::SpriteAnimation2D& animation = lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1);
    const lua_Integer index = luaL_checkinteger(L, 2);
    luaL_argcheck(L, index >= 1 && static_cast<std::size_t>(index) <= animation.frames.size(), 2, "frame index out of range");
    animation.addEvent(static_cast<std::size_t>(index - 1), lua::Stack::read<std::string>(L, 3));
    return 0;
}

int Animation2DBinding::animationCountsTicks(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAnimation2D>(L, 1).countsTicks());
    return 1;
}

int Animation2DBinding::atlasTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getTexture());
    return 1;
}

int Animation2DBinding::atlasFrameNames(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getFrameNames());
    return 1;
}

int Animation2DBinding::atlasAnimationNames(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getAnimationNames());
    return 1;
}

int Animation2DBinding::atlasSliceNames(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getSliceNames());
    return 1;
}

int Animation2DBinding::atlasHasFrame(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).hasFrame(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animation2DBinding::atlasHasAnimation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).hasAnimation(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animation2DBinding::atlasHasSlice(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).hasSlice(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animation2DBinding::atlasFrame(lua_State* L) {
    pushFrame(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getFrame(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animation2DBinding::atlasAnimation(lua_State* L) {
    lua::Userdata::emplace<haylen::animation2d::SpriteAnimation2D>(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getAnimation(lua::Stack::read<std::string_view>(L, 2)));
    return 1;
}

int Animation2DBinding::atlasSlice(lua_State* L) {
    const haylen::animation2d::SpriteAtlas2D& atlas = lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1);
    const haylen::animation2d::SpriteAtlas2D::Slice& slice = atlas.getSlice(lua::Stack::read<std::string_view>(L, 2));
    lua::Userdata::emplace<haylen::graphics2d::NineSlice2D>(L, haylen::graphics2d::NineSlice2D::fromBorders(atlas.getTexture(), slice.source, slice.borders));
    return 1;
}

int Animation2DBinding::atlasSource(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).getFrame(lua::Stack::read<std::string_view>(L, 2)).source);
    return 1;
}

// Shows one frame on a sprite with `apply(sprite, name)`, keeping the sprite pivot at the center of the untrimmed frame.
int Animation2DBinding::atlasApply(lua_State* L) {
    const haylen::animation2d::SpriteAtlas2D& atlas = lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1);
    haylen::graphics2d::Sprite2D& sprite = lua::Userdata::check<haylen::graphics2d::Sprite2D>(L, 2);
    const haylen::graphics2d::AtlasRegion2D region(atlas.getFrame(lua::Stack::read<std::string_view>(L, 3)));
    region.apply(sprite, atlas.getTexture(), kCenterPivot);
    return 0;
}

// Returns the frames and animations of a prefix with `atlas:subset(prefix)`, named without it.
int Animation2DBinding::atlasSubset(lua_State* L) {
    lua::Stack::push(L, std::make_shared<haylen::animation2d::SpriteAtlas2D>(lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1).subset(lua::Stack::read<std::string_view>(L, 2))));
    return 1;
}

int Animation2DBinding::atlasAnimationFromFrames(lua_State* L) {
    const haylen::animation2d::SpriteAtlas2D& atlas = lua::Userdata::check<haylen::animation2d::SpriteAtlas2D>(L, 1);
    const std::vector<std::string> names = lua::Stack::read<std::vector<std::string>>(L, 2);
    float fps = 10.0F;
    haylen::animation::Loop loop = haylen::animation::Loop::Loop;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kTimingFields});
        fps = readFramesPerSecond(L, fields, 3);
        fields.read("loop", loop);
    }

    lua::Userdata::emplace<haylen::animation2d::SpriteAnimation2D>(L, atlas.animationFromFrames(names, fps, loop));
    return 1;
}

int Animation2DBinding::open(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"fromGrid", &lua::Binding::native<&fromGrid>},
        {"fromFrames", &lua::Binding::native<&fromFrames>},
        {"newSpriteAnimator", &lua::Binding::native<&SpriteAnimator2DBinding::create>},
        {"newAnimatedBatch", &lua::Binding::native<&AnimatedBatch2DBinding::create>},
        {"newSkeleton", &lua::Binding::native<&Skeleton2DBinding::create>},
        {"newPose", &lua::Binding::native<&Pose2DBinding::create>},
        {"animator", &lua::Binding::native<&Animator2DBinding::create>},
        {"newClipPlayer", &lua::Binding::native<&ClipPlayer2DBinding::create>},
        {"newBoneMask", &lua::Binding::native<&BoneMask2DBinding::create>},
        {"newAtlasBuilder", &lua::Binding::native<&AtlasBuilder2DBinding::create>},
        {"newChain", &lua::Binding::native<&Chain2DBinding::create>},
        {"addModifierKind", &lua::Binding::native<&SkeletonModifier2DBinding::addKind>},
        {"modifierKinds", &lua::Binding::native<&SkeletonModifier2DBinding::kinds>},
        {nullptr, nullptr},
    });
    lua::Binding::newModule(L, functions.data());
    return 1;
}

void Animation2DBinding::install(lua_State* L) {
    AtlasBuilder2DBinding::install(L);
    Chain2DBinding::install(L);
    SkeletonModifier2DBinding::install(L);
    lua::RegisteredObjects::add<haylen::animation2d::SpriteAtlas2D>(L);
    lua::ClassBuilder<haylen::animation2d::SpriteAnimation2D>(L).property("duration", &lua::Binding::native<&animationDuration>).property("cycleDuration", &lua::Binding::native<&animationCycleDuration>).property("frameCount", &lua::Binding::native<&animationFrameCount>).property("texture", &lua::Binding::native<&animationTexture>).field<&haylen::animation2d::SpriteAnimation2D::loop>("loop").function("frame", &lua::Binding::native<&animationFrame>).function("frameAt", &lua::Binding::native<&animationFrameAt>).function("frameData", &lua::Binding::native<&animationFrameData>).function("addEvent", &lua::Binding::native<&animationAddEvent>).property("countsTicks", &lua::Binding::native<&animationCountsTicks>).install();
    lua::ClassBuilder<haylen::animation2d::SpriteAtlas2D>(L).property("texture", &lua::Binding::native<&atlasTexture>).function("hasFrame", &lua::Binding::native<&atlasHasFrame>).function("hasAnimation", &lua::Binding::native<&atlasHasAnimation>).function("hasSlice", &lua::Binding::native<&atlasHasSlice>).function("frame", &lua::Binding::native<&atlasFrame>).function("frameNames", &lua::Binding::native<&atlasFrameNames>).function("animationNames", &lua::Binding::native<&atlasAnimationNames>).function("sliceNames", &lua::Binding::native<&atlasSliceNames>).function("animation", &lua::Binding::native<&atlasAnimation>).function("slice", &lua::Binding::native<&atlasSlice>).function("source", &lua::Binding::native<&atlasSource>).function("apply", &lua::Binding::native<&atlasApply>).function("animationFromFrames", &lua::Binding::native<&atlasAnimationFromFrames>).function("subset", &lua::Binding::native<&atlasSubset>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::animation2d::SpriteAtlas2D>>).install();

    SpriteAnimator2DBinding::install(L);
    AnimatedBatch2DBinding::install(L);
    Skeleton2DBinding::install(L);
    Pose2DBinding::install(L);
    Animator2DBinding::install(L);
    ClipPlayer2DBinding::install(L);
    BoneMask2DBinding::install(L);
    lua::Binding::preload(L, "haylen.animation2d", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::animation2d
