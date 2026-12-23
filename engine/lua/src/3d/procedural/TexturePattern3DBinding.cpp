#include "3d/procedural/TexturePattern3DBinding.hpp"

#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

#include "3d/procedural/Procedural3DBinding.hpp"
#include "core/FloatBufferBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/lua/AsyncJob.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "math/MathBinding.hpp"

namespace haylen::lua::procedural3d {

using haylen::graphics::Gradient;
using haylen::graphics::Image;
using haylen::procedural3d::TexturePattern3D;

TexturePattern3D::Options TexturePattern3DBinding::readPattern(lua_State* L, std::span<const std::string_view> extra) {
    TexturePattern3D::Options options;
    const std::optional<lua::Options> fields = lua::Options::find(L, 1, {kPatternFields, extra});
    if (!fields) {
        return options;
    }

    fields->read("width", options.width);
    fields->read("height", options.height);
    fields->read("depth", options.depth);
    fields->read("normalize", options.normalize);
    if (fields->push("layers")) {
        options.layers.clear();
        lua_pop(L, 1);
    }

    // clang-format off
    Procedural3DBinding::readTables(L, *fields, "layers", [L, &options](int index) {
        const lua::Options values(L, index, {kLayerFields});
        TexturePattern3D::Layer& layer = options.layers.emplace_back();
        values.read("kind", layer.kind);
        readFrequency(L, values, options.depth > 1, layer.frequency);
        values.read("octaves", layer.octaves);
        values.read("gain", layer.gain);
        values.read("jitter", layer.jitter);
        values.read("warp", layer.warp);
        values.read("amount", layer.amount);
        values.read("blend", layer.blend);
    });
    // clang-format on
    return options;
}

// A frequency is one number for every axis, or a vector with a number for each axis of the texture.
void TexturePattern3DBinding::readFrequency(lua_State* L, const lua::Options& fields, bool isVolume, std::array<int, 3>& frequency) {
    if (!fields.push("frequency")) {
        return;
    }

    haylen::math::Vec3 value{};
    if (lua_type(L, -1) == LUA_TNUMBER) {
        const auto features = static_cast<float>(lua_tonumber(L, -1));
        value = {features, features, features};
    } else if (isVolume) {
        value = lua::Stack::read<haylen::math::Vec3>(L, -1);
    } else {
        const auto flat = lua::Stack::read<haylen::math::Vec2>(L, -1);
        value = {flat.x, flat.y, 1.0F};
    }
    lua_pop(L, 1);

    // clang-format off
    const auto toCount = [](float number) {
        const bool isWhole = std::abs(number) <= static_cast<float>(TexturePattern3D::kMaxFrequency) && std::floor(number) == number;
        return isWhole ? static_cast<int>(number) : 0;
    };
    // clang-format on
    frequency = {toCount(value.x), toCount(value.y), toCount(value.z)};
}

int TexturePattern3DBinding::readSlice(const std::optional<lua::Options>& fields) {
    int slice = 0;
    if (fields) {
        fields->read("slice", slice);
    }
    return slice;
}

Gradient TexturePattern3DBinding::readColors(lua_State* L, int index) {
    if (lua_isnoneornil(L, index)) {
        return Gradient::fromColors(std::to_array({haylen::math::Color::black(), haylen::math::Color::white()}));
    }
    return lua::graphics::ImageBinding::readGradient(L, index);
}

TexturePattern3DBinding::Relief TexturePattern3DBinding::readRelief(lua_State* L, std::span<const std::string_view> extra) {
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kReliefFields, kSliceFields, extra});
    Relief relief{.slice = readSlice(fields)};
    if (fields) {
        fields->read("relief", relief.height);
    }
    return relief;
}

// Makes a pattern of numbers of the app with `newTexturePattern({width, height, depth, values, repeating})`.
int TexturePattern3DBinding::newTexturePattern(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    const lua::Options fields(L, 1, {kValuesFields});
    int width = 0;
    int height = 0;
    int depth = 1;
    bool isRepeating = false;
    fields.read("width", width);
    fields.read("height", height);
    fields.read("depth", depth);
    fields.read("repeating", isRepeating);
    std::vector<float> numbers;
    if (fields.push("values")) {
        lua::core::FloatBufferBinding::readNumbers(L, lua_gettop(L), "values", numbers);
        lua_pop(L, 1);
    }
    lua::Userdata::emplace<TexturePattern3D>(L, std::make_shared<TexturePattern3D>(width, height, depth, std::move(numbers), isRepeating));
    return 1;
}

// Paints a pattern with `texturePattern([{width, height, depth, layers, normalize, seed, random}])`.
int TexturePattern3DBinding::texturePattern(lua_State* L) {
    const TexturePattern3D::Options options = readPattern(L, {});
    haylen::math::Random local(0);
    haylen::math::Random& random = lua_istable(L, 1) ? lua::math::MathBinding::readGenerator(L, 1, local) : local;
    lua::Userdata::emplace<TexturePattern3D>(L, std::make_shared<TexturePattern3D>(TexturePattern3D::paint(options, random, lua::Runtime::getEngine(L).getJobs())));
    return 1;
}

int TexturePattern3DBinding::texturePatternAsync(lua_State* L) {
    TexturePattern3D::Options options = readPattern(L, lua::Promise::kTieOptions);
    haylen::math::Random local(0);
    haylen::math::Random random = lua_istable(L, 1) ? lua::math::MathBinding::readGenerator(L, 1, local) : local;
    haylen::core::JobSystem& jobs = lua::Runtime::getEngine(L).getJobs();
    return lua::AsyncJob::share<TexturePattern3D>(L, 1, "procedural3d.texturePatternAsync", [options = std::move(options), random, &jobs]() mutable { return TexturePattern3D::paint(options, random, jobs); });
}

// Colors a slice with `pattern:image([gradient[, {slice}]])`.
int TexturePattern3DBinding::image(lua_State* L) {
    const TexturePattern3D& pattern = lua::Userdata::check<TexturePattern3D>(L, 1);
    const Gradient colors = readColors(L, 2);
    lua::graphics::ImageBinding::push(L, pattern.toImage(colors, readSlice(lua::Options::find(L, 3, {kSliceFields}))));
    return 1;
}

int TexturePattern3DBinding::imageAsync(lua_State* L) {
    std::shared_ptr<TexturePattern3D> pattern = lua::Userdata::checkShared<TexturePattern3D>(L, 1);
    Gradient colors = readColors(L, 2);
    const int slice = readSlice(lua::Options::find(L, 3, {kSliceFields, lua::Promise::kTieOptions}));
    return lua::AsyncJob::share<Image>(L, 3, "pattern:imageAsync", [pattern = std::move(pattern), colors = std::move(colors), slice] { return pattern->toImage(colors, slice); });
}

// Colors every slice into the bytes of a volume texture with `pattern:pixels([gradient])`.
int TexturePattern3DBinding::pixels(lua_State* L) {
    const std::vector<std::uint8_t> bytes = lua::Userdata::check<TexturePattern3D>(L, 1).toPixels(readColors(L, 2));
    lua_pushlstring(L, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    return 1;
}

int TexturePattern3DBinding::pixelsAsync(lua_State* L) {
    std::shared_ptr<TexturePattern3D> pattern = lua::Userdata::checkShared<TexturePattern3D>(L, 1);
    Gradient colors = readColors(L, 2);
    static_cast<void>(lua::Options::find(L, 3, {lua::Promise::kTieOptions}));

    // clang-format off
    return lua::AsyncJob::run(L, 3, "pattern:pixelsAsync", [pattern = std::move(pattern), colors = std::move(colors)] {
        return pattern->toPixels(colors);
    }, [](lua_State* state, const std::vector<std::uint8_t>& bytes) {
        lua_pushlstring(state, reinterpret_cast<const char*>(bytes.data()), bytes.size());
    });
    // clang-format on
}

// Turns a slice into the normals of a relief with `pattern:normalMap([{relief, slice}])`.
int TexturePattern3DBinding::normalMap(lua_State* L) {
    const TexturePattern3D& pattern = lua::Userdata::check<TexturePattern3D>(L, 1);
    const Relief relief = readRelief(L, {});
    lua::graphics::ImageBinding::push(L, pattern.toNormalMap(relief.height, relief.slice));
    return 1;
}

int TexturePattern3DBinding::normalMapAsync(lua_State* L) {
    std::shared_ptr<TexturePattern3D> pattern = lua::Userdata::checkShared<TexturePattern3D>(L, 1);
    const Relief relief = readRelief(L, lua::Promise::kTieOptions);
    return lua::AsyncJob::share<Image>(L, 2, "pattern:normalMapAsync", [pattern = std::move(pattern), relief] { return pattern->toNormalMap(relief.height, relief.slice); });
}

int TexturePattern3DBinding::values(lua_State* L) {
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, Procedural3DBinding::toBuffer(lua::Userdata::check<TexturePattern3D>(L, 1).getValues()));
    return 1;
}

int TexturePattern3DBinding::width(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<TexturePattern3D>(L, 1).getWidth());
    return 1;
}

int TexturePattern3DBinding::height(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<TexturePattern3D>(L, 1).getHeight());
    return 1;
}

int TexturePattern3DBinding::depth(lua_State* L) {
    lua_pushinteger(L, lua::Userdata::check<TexturePattern3D>(L, 1).getDepth());
    return 1;
}

int TexturePattern3DBinding::repeating(lua_State* L) {
    lua_pushboolean(L, lua::Userdata::check<TexturePattern3D>(L, 1).isRepeating() ? 1 : 0);
    return 1;
}

void TexturePattern3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"newTexturePattern", &lua::Binding::native<&newTexturePattern>},
        {"texturePattern", &lua::Binding::native<&texturePattern>},
        {"texturePatternAsync", &lua::Binding::native<&texturePatternAsync>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

void TexturePattern3DBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<TexturePattern3D>(L)
        .function("image", &lua::Binding::native<&image>)
        .function("imageAsync", &lua::Binding::native<&imageAsync>)
        .function("pixels", &lua::Binding::native<&pixels>)
        .function("pixelsAsync", &lua::Binding::native<&pixelsAsync>)
        .function("normalMap", &lua::Binding::native<&normalMap>)
        .function("normalMapAsync", &lua::Binding::native<&normalMapAsync>)
        .function("values", &lua::Binding::native<&values>)
        .property("width", &lua::Binding::native<&width>)
        .property("height", &lua::Binding::native<&height>)
        .property("depth", &lua::Binding::native<&depth>)
        .property("repeating", &lua::Binding::native<&repeating>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::procedural3d
