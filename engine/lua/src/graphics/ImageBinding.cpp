#include "graphics/ImageBinding.hpp"

#include <lua.hpp>
#include <optional>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/FloatBufferBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/ImagePalette.hpp"
#include "haylen/graphics/ImagePlaceholder.hpp"
#include "haylen/graphics/RenderTarget.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/Cancellation.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Table.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/storage/UserStorage.hpp"

namespace haylen::lua::graphics {

void ImageBinding::push(lua_State* L, haylen::graphics::Image image) {
    lua::Userdata::emplace<haylen::graphics::Image>(L, std::make_shared<haylen::graphics::Image>(std::move(image)));
}

haylen::graphics::Image& ImageBinding::checkWritable(lua_State* L, int index) {
    auto& storage = *static_cast<lua::Type<haylen::graphics::Image>::Storage*>(luaL_checkudata(L, index, lua::Type<haylen::graphics::Image>::kName));
    if (storage.use_count() > 1) {
        storage = std::make_shared<haylen::graphics::Image>(*storage);
    }

    return *storage;
}

// Reads a rectangle into whole pixels, or the whole image for `nil`. A corner or a size past the pixels that whole numbers reach is an error, since no image reaches it.
haylen::graphics::Image::Area ImageBinding::readArea(lua_State* L, int index, const haylen::graphics::Image& image) {
    if (lua_isnoneornil(L, index)) {
        return image.getArea();
    }

    const auto area = lua::Stack::read<haylen::math::Rect2D>(L, index);
    const std::array<float, 4> values{area.x, area.y, area.width, area.height};
    if (std::ranges::any_of(values, [](float value) { return !std::isfinite(value) || std::fabs(value) > kMaxAreaPixels; })) {
        throw std::invalid_argument("The corner and the size of an area of an image are numbers of pixels from -1073741824 to 1073741824.");
    }

    return {static_cast<int>(std::lround(area.x)), static_cast<int>(std::lround(area.y)), static_cast<int>(std::lround(area.width)), static_cast<int>(std::lround(area.height))};
}

int ImageBinding::create(lua_State* L) {
    const auto columns = lua::Stack::read<int>(L, 1);
    const auto rows = lua::Stack::read<int>(L, 2);
    if (columns < 1 || rows < 1) {
        throw std::invalid_argument("An image needs a width and a height of one pixel or more.");
    }

    push(L, haylen::graphics::Image(columns, rows, lua_isnoneornil(L, 3) ? haylen::math::Color::transparent() : lua::Stack::read<haylen::math::Color>(L, 3)));
    return 1;
}

int ImageBinding::createFromPixels(lua_State* L) {
    const auto columns = lua::Stack::read<int>(L, 1);
    const auto rows = lua::Stack::read<int>(L, 2);
    if (columns < 1 || rows < 1) {
        throw std::invalid_argument("An image needs a width and a height of one pixel or more.");
    }

    const std::string_view pixels = lua::TypeConverter::readBytes(L, 3);
    push(L, haylen::graphics::Image(columns, rows, std::vector<std::uint8_t>(pixels.begin(), pixels.end())));
    return 1;
}

int ImageBinding::maxSize(lua_State* L) {
    lua::Stack::push(L, haylen::graphics::Image::kMaxSide);
    return 1;
}

int ImageBinding::readMaxSide(lua_State* L, int index, std::span<const std::string_view> extraFields) {
    int maxSide = haylen::graphics::Image::kMaxSide;
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kDecodeFields, extraFields});
        fields.read("maxSize", maxSide);
    }

    if (maxSide < 1 || maxSide > haylen::graphics::Image::kMaxSide) {
        throw std::invalid_argument("The option \"maxSize\" of a decode is from 1 to " + std::to_string(haylen::graphics::Image::kMaxSide) + " pixels.");
    }

    return maxSide;
}

int ImageBinding::decode(lua_State* L) {
    const auto bytes = lua::Stack::read<std::string_view>(L, 1);
    const auto& decoders = lua::Runtime::getEngine(L).getService<haylen::graphics::ImageDecoders>();
    push(L, decoders.decode({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()}, readMaxSide(L, 2)));
    return 1;
}

// The owner and the cancellation of the options give the call up, and the work of a call given up never starts or never reaches the app, as for every promise of an image below.
int ImageBinding::decodeAsync(lua_State* L) {
    std::string bytes(lua::Stack::read<std::string_view>(L, 1));
    const int maxSide = readMaxSide(L, 2, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([bytes = std::move(bytes), maxSide, &decoders = engine.getService<haylen::graphics::ImageDecoders>()] {
        return decoders.decode({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()}, maxSide);
    }, [promise](haylen::core::JobSystem::Result<haylen::graphics::Image> result) {
        if (!result.isOk()) {
            promise.reject(result.error);
            return;
        }

        auto image = std::make_shared<haylen::graphics::Image>(std::move(*result.value));
        promise.resolveWith([image](lua_State* state) { lua::Userdata::emplace<haylen::graphics::Image>(state, image); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 2, "graphics.decodeImageAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int ImageBinding::pixel(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Image>(L, 1).getPixel(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

int ImageBinding::setPixel(lua_State* L) {
    checkWritable(L, 1).setPixel(lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3), lua::Stack::read<haylen::math::Color>(L, 4));
    return 0;
}

// The bytes of the area go into one Lua string, so a script reads every pixel of the area with one call.
int ImageBinding::readPixels(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    const haylen::graphics::Image::Area area = readArea(L, 2, image);
    const std::size_t count = static_cast<std::size_t>(std::max(area.width, 0)) * static_cast<std::size_t>(std::max(area.height, 0)) * 4;
    luaL_Buffer buffer;
    char* target = luaL_buffinitsize(L, &buffer, count);
    image.readPixels(area, std::span(reinterpret_cast<std::uint8_t*>(target), count));
    luaL_pushresultsize(&buffer, count);
    return 1;
}

int ImageBinding::writePixels(lua_State* L) {
    const std::string_view source = lua::TypeConverter::readBytes(L, 2);
    haylen::graphics::Image& image = checkWritable(L, 1);
    image.writePixels(readArea(L, 3, image), std::span(reinterpret_cast<const std::uint8_t*>(source.data()), source.size()));
    return 0;
}

// Fills with `fill(color, rect)`, the whole image without a rectangle.
int ImageBinding::fill(lua_State* L) {
    haylen::graphics::Image& image = checkWritable(L, 1);
    image.fill(readArea(L, 3, image), lua::Stack::read<haylen::math::Color>(L, 2));
    return 0;
}

// Paints a gradient over an area with `fillGradient({kind, stops, colors, angle, center, radius, dither}, rect)`, the whole image without a rectangle.
int ImageBinding::fillGradient(lua_State* L) {
    const haylen::graphics::Gradient gradient = readGradient(L, 2);
    haylen::graphics::Image& image = checkWritable(L, 1);
    gradient.paint(image, readArea(L, 3, image));
    return 0;
}

// Reads the stops as a list of offset and color pairs, or the colors spread evenly, but never both.
haylen::graphics::Gradient ImageBinding::readGradient(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    haylen::graphics::Gradient::Kind kind = haylen::graphics::Gradient::Kind::Linear;
    std::optional<std::vector<haylen::graphics::Gradient::Stop>> stops;
    std::optional<std::vector<haylen::math::Color>> colors;
    float angle = 0.0F;
    haylen::math::Vec2 center{0.5F, 0.5F};
    std::optional<haylen::math::Vec2> radius;
    bool dither = true;
    // clang-format off
    lua::Table::readFields(L, index, kGradientFields, {}, [&](std::string_view key) {
        if (key == "kind") {
            lua::Table::readValue(L, key, kind);
        } else if (key == "stops") {
            readStops(L, stops.emplace());
        } else if (key == "colors") {
            lua::Table::readValue(L, key, colors.emplace());
        } else if (key == "angle") {
            lua::Table::readValue(L, key, angle);
        } else if (key == "center") {
            lua::Table::readValue(L, key, center);
        } else if (key == "radius") {
            if (lua_type(L, -1) == LUA_TNUMBER) {
                const auto both = lua::Converter<float>::fromNumber(lua_tonumber(L, -1));
                radius = haylen::math::Vec2{both, both};
            } else {
                lua::Table::readValue(L, key, radius.emplace());
            }
        } else if (key == "dither") {
            lua::Table::readValue(L, key, dither);
        }
    });
    // clang-format on
    if (stops.has_value() == colors.has_value()) {
        throw std::invalid_argument("A gradient takes its colors from either \"stops\" or \"colors\".");
    }

    haylen::graphics::Gradient gradient = stops ? haylen::graphics::Gradient(std::move(*stops), kind) : haylen::graphics::Gradient::fromColors(*colors, kind);
    gradient.setAngle(angle);
    gradient.setCenter(center);
    if (radius) {
        gradient.setRadius(*radius);
    }

    gradient.setDithered(dither);
    return gradient;
}

void ImageBinding::readStops(lua_State* L, std::vector<haylen::graphics::Gradient::Stop>& stops) {
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("The stops of a gradient are a list of offset and color pairs, such as {{0, '#FF000000'}, {1, '#FFFFFFFF'}}.");
    }

    const auto count = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, -1, index);
        if (!lua_istable(L, -1) || lua_rawlen(L, -1) != 2) {
            throw std::invalid_argument("The stops of a gradient are a list of offset and color pairs, such as {{0, '#FF000000'}, {1, '#FFFFFFFF'}}.");
        }

        haylen::graphics::Gradient::Stop stop;
        lua_rawgeti(L, -1, 1);
        lua::Table::readValue(L, "stops", stop.offset);
        lua_rawgeti(L, -2, 2);
        lua::Table::readValue(L, "stops", stop.color);
        lua_pop(L, 3);
        stops.push_back(stop);
    }
}

// Draws another image into this one with `blit(source, x, y, {source = rect, blend = false})`.
int ImageBinding::blit(lua_State* L) {
    const std::shared_ptr<haylen::graphics::Image> source = lua::Userdata::checkShared<haylen::graphics::Image>(L, 2);
    haylen::graphics::Image& image = checkWritable(L, 1);
    haylen::graphics::Image::Area from = source->getArea();
    bool blend = false;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kBlitFields});
        lua_getfield(L, 5, "source");
        from = readArea(L, -1, *source);
        lua_pop(L, 1);
        fields.read("blend", blend);
    }

    image.blit(*source, from, lua::Stack::read<int>(L, 3), lua::Stack::read<int>(L, 4), blend ? haylen::graphics::Image::BlitMode::Blend : haylen::graphics::Image::BlitMode::Replace);
    return 0;
}

// Returns a promise of a copy of this image with the source drawn into it, both made on the task pool, while this image stays as it is.
int ImageBinding::blitAsync(lua_State* L) {
    const std::shared_ptr<const haylen::graphics::Image> target = lua::Userdata::checkShared<haylen::graphics::Image>(L, 1);
    const std::shared_ptr<const haylen::graphics::Image> source = lua::Userdata::checkShared<haylen::graphics::Image>(L, 2);
    haylen::graphics::Image::Area from = source->getArea();
    bool blend = false;
    if (!lua_isnoneornil(L, 5)) {
        luaL_checktype(L, 5, LUA_TTABLE);
        const lua::Options fields(L, 5, {kBlitFields, lua::Promise::kTieOptions});
        lua_getfield(L, 5, "source");
        from = readArea(L, -1, *source);
        lua_pop(L, 1);
        fields.read("blend", blend);
        lua::Cancellation::check(L, 5);
    }

    const auto x = lua::Stack::read<int>(L, 3);
    const auto y = lua::Stack::read<int>(L, 4);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([target, source, from, x, y, blend] {
        haylen::graphics::Image result = *target;
        result.blit(*source, from, x, y, blend ? haylen::graphics::Image::BlitMode::Blend : haylen::graphics::Image::BlitMode::Replace);
        return result;
    }, [promise](haylen::core::JobSystem::Result<haylen::graphics::Image> result) {
        if (!result.isOk()) {
            promise.reject(result.error);
            return;
        }

        auto image = std::make_shared<haylen::graphics::Image>(std::move(*result.value));
        promise.resolveWith([image](lua_State* state) { lua::Userdata::emplace<haylen::graphics::Image>(state, image); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 5, "image:blitAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int ImageBinding::crop(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    push(L, image.crop(readArea(L, 2, image)));
    return 1;
}

int ImageBinding::bleed(lua_State* L) {
    checkWritable(L, 1).bleed();
    return 0;
}

int ImageBinding::visibleArea(lua_State* L) {
    const haylen::graphics::Image::Area area = lua::Userdata::check<haylen::graphics::Image>(L, 1).getVisibleArea();
    if (area.width == 0) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, haylen::math::Rect2D{static_cast<float>(area.x), static_cast<float>(area.y), static_cast<float>(area.width), static_cast<float>(area.height)});
    return 1;
}

int ImageBinding::clone(lua_State* L) {
    push(L, lua::Userdata::check<haylen::graphics::Image>(L, 1));
    return 1;
}

int ImageBinding::encodePng(lua_State* L) {
    const std::vector<std::uint8_t> encoded = lua::Userdata::check<haylen::graphics::Image>(L, 1).encodePng();
    lua_pushlstring(L, reinterpret_cast<const char*>(encoded.data()), encoded.size());
    return 1;
}

int ImageBinding::encodePngAsync(lua_State* L) {
    lua::Promise::checkOptions(L, 2);
    return encodeLater(L, "image:encodePngAsync", [](const haylen::graphics::Image& image) { return image.encodePng(); });
}

int ImageBinding::encodeJpeg(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    int quality = haylen::graphics::Image::kDefaultJpegQuality;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kQualityFields})) {
        fields->read("quality", quality);
    }

    const std::vector<std::uint8_t> encoded = image.encodeJpeg(quality);
    lua_pushlstring(L, reinterpret_cast<const char*>(encoded.data()), encoded.size());
    return 1;
}

int ImageBinding::encodeJpegAsync(lua_State* L) {
    int quality = haylen::graphics::Image::kDefaultJpegQuality;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kQualityFields, lua::Promise::kTieOptions})) {
        fields->read("quality", quality);
        lua::Cancellation::check(L, 2);
    }

    haylen::graphics::Image::checkJpegQuality(quality);
    return encodeLater(L, "image:encodeJpegAsync", [quality](const haylen::graphics::Image& image) { return image.encodeJpeg(quality); });
}

int ImageBinding::encodeLater(lua_State* L, const char* name, std::function<std::vector<std::uint8_t>(const haylen::graphics::Image&)> encode) {
    const std::shared_ptr<const haylen::graphics::Image> image = lua::Userdata::checkShared<haylen::graphics::Image>(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([image, encode = std::move(encode)] { return encode(*image); }, [promise](haylen::core::JobSystem::Result<std::vector<std::uint8_t>> result) {
        if (!result.isOk()) {
            promise.reject(result.error);
            return;
        }

        auto bytes = std::make_shared<std::vector<std::uint8_t>>(std::move(*result.value));
        promise.resolveWith([bytes](lua_State* state) { lua_pushlstring(state, reinterpret_cast<const char*>(bytes->data()), bytes->size()); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 2, name, [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// Both promises resolve with the image once the GPU copied it and the task pool straightened it. The owner and the cancellation give the call up and drop the image that the read of the GPU still makes, as they do for the read of light.
int ImageBinding::readTarget(lua_State* L) {
    const haylen::graphics::RenderTarget target = lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1);
    lua::Promise::checkOptions(L, 2);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    engine.getGraphics().readTarget(target, settle(promise), cancellation->getLifetime());
    promise.tie(L, 2, "graphics.readTargetAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// The light reaches Lua as a float buffer, so a target whose light holds more floats than a buffer takes refuses the read at once.
int ImageBinding::readTargetLight(lua_State* L) {
    const haylen::graphics::RenderTarget target = lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1);
    checkLight("render target", target.getWidth(), target.getHeight());
    lua::Promise::checkOptions(L, 2);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    engine.getGraphics().readTargetLight(target, settleLight(promise), cancellation->getLifetime());
    promise.tie(L, 2, "graphics.readTargetLightAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

void ImageBinding::checkLight(std::string_view subject, int width, int height) {
    const std::size_t values = static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    if (values > haylen::core::FloatBuffer::kMaxSize) {
        throw std::invalid_argument(std::format("The light of a {0} of {1} by {2} pixels holds more floats than a float buffer takes. Read a smaller {0}.", subject, width, height));
    }
}

int ImageBinding::readTexture(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    const haylen::graphics::Device::TextureLayer place = readLayer(L, 2);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    engine.getGraphics().readTexture(texture, place, settle(promise), cancellation->getLifetime());
    promise.tie(L, 2, "texture:readAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// The device checks the level and the layer before the size of the light, so a level that the texture lacks fails with its own sentence.
int ImageBinding::readTextureLight(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    const haylen::graphics::Device::TextureLayer place = readLayer(L, 2);
    if (place.mipLevel >= 0 && place.mipLevel < texture.getMipLevels()) {
        checkLight("mip level of a texture", std::max(1, texture.getWidth() >> place.mipLevel), std::max(1, texture.getHeight() >> place.mipLevel));
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    engine.getGraphics().readTextureLight(texture, place, settleLight(promise), cancellation->getLifetime());
    promise.tie(L, 2, "texture:readLightAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int ImageBinding::encodeTexture(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    const auto format = lua::Stack::read<haylen::graphics::TextureWriter::Format>(L, 2);
    const haylen::graphics::TextureWriter::Options options = readFileOptions(L, 3, kFileFields);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    haylen::graphics::TextureWriter::encode(engine.getGraphics(), engine.getJobs(), texture, format, options, [promise](haylen::core::Result<std::vector<std::uint8_t>> file) {
        if (!file.isOk()) {
            promise.reject(std::move(file).getFailure());
            return;
        }

        auto bytes = std::make_shared<std::vector<std::uint8_t>>(std::move(file).getValue());
        promise.resolveWith([bytes](lua_State* state) { lua_pushlstring(state, reinterpret_cast<const char*>(bytes->data()), bytes->size()); });
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, 3, "texture:encodeAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int ImageBinding::writeTexture(lua_State* L) {
    const haylen::graphics::Texture texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    std::string path = lua::Stack::read<std::string>(L, 2);
    const haylen::graphics::TextureWriter::Options options = readFileOptions(L, 3, kWriteFields);
    std::optional<haylen::graphics::TextureWriter::Format> format = haylen::graphics::TextureWriter::findFormat(path);
    if (const std::optional<lua::Options> fields = lua::Options::find(L, 3, {kWriteFields, kLayerFields, lua::Promise::kTieOptions})) {
        fields->read("format", format);
    }

    if (!format) {
        throw std::invalid_argument(std::format("The path \"{}\" does not end with \".png\", \".jpg\", \".jpeg\", \".exr\" or \".ktx2\". Name the format of the file with the option \"format\".", path));
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    const haylen::core::Lifetime lifetime = cancellation->getLifetime();
    // clang-format off
    const auto finish = [promise](haylen::core::Result<void> result) { promise.settle(std::move(result)); };
    haylen::graphics::TextureWriter::encode(engine.getGraphics(), engine.getJobs(), texture, *format, options, [&files = engine.getStorage(), path = std::move(path), promise, finish, lifetime](haylen::core::Result<std::vector<std::uint8_t>> file) {
        if (!file.isOk()) {
            promise.reject(std::move(file).getFailure());
            return;
        }

        static_cast<void>(files.writeAsync(path, std::move(file).getValue(), finish, lifetime));
    }, lifetime);
    // clang-format on
    promise.tie(L, 3, "texture:writeAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

haylen::graphics::TextureWriter::Options ImageBinding::readFileOptions(lua_State* L, int index, std::span<const std::string_view> fileFields) {
    haylen::graphics::TextureWriter::Options options;
    if (const std::optional<lua::Options> fields = lua::Options::find(L, index, {fileFields, kLayerFields, lua::Promise::kTieOptions})) {
        fields->read("mipLevel", options.place.mipLevel);
        fields->read("layer", options.place.layer);
        fields->read("compression", options.compression);
        fields->read("quality", options.quality);
        lua::Cancellation::check(L, index);
    }

    return options;
}

haylen::graphics::Device::TextureLayer ImageBinding::readLayer(lua_State* L, int index) {
    haylen::graphics::Device::TextureLayer place;
    if (lua_isnoneornil(L, index)) {
        return place;
    }

    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kLayerFields, lua::Promise::kTieOptions});
    fields.read("mipLevel", place.mipLevel);
    fields.read("layer", place.layer);
    lua::Cancellation::check(L, index);
    return place;
}

// The owner and the cancellation give the call up while the capture of the next frame goes on.
int ImageBinding::captureScreen(lua_State* L) {
    lua::Promise::checkOptions(L, 1);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    engine.captureScreen(settle(promise));
    promise.tie(L, 1, "graphics.captureScreenAsync");
    promise.push(L);
    return 1;
}

haylen::graphics::Device::ReadCallback ImageBinding::settle(const lua::Promise& promise) {
    // clang-format off
    return [promise](haylen::core::Result<haylen::graphics::Image> image) {
        if (!image.isOk()) {
            promise.reject(std::move(image).getFailure());
            return;
        }

        auto shared = std::make_shared<haylen::graphics::Image>(std::move(image).getValue());
        promise.resolveWith([shared](lua_State* state) { lua::Userdata::emplace<haylen::graphics::Image>(state, shared); });
    };
    // clang-format on
}

haylen::graphics::Device::LightReadCallback ImageBinding::settleLight(const lua::Promise& promise) {
    // clang-format off
    return [promise](haylen::core::Result<haylen::graphics::Device::TargetLight> light) {
        if (!light.isOk()) {
            promise.reject(std::move(light).getFailure());
            return;
        }

        auto values = std::make_shared<haylen::core::FloatBuffer>(light.getValue().values.size());
        values->set(0, light.getValue().values);
        promise.resolveWith([values, width = light.getValue().width, height = light.getValue().height](lua_State* state) { pushLight(state, width, height, values); });
    };
    // clang-format on
}

void ImageBinding::pushLight(lua_State* L, int width, int height, const std::shared_ptr<haylen::core::FloatBuffer>& light) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, width);
    lua_setfield(L, -2, "width");
    lua::Stack::push(L, height);
    lua_setfield(L, -2, "height");
    lua::Userdata::emplace<haylen::core::FloatBuffer>(L, light);
    lua_setfield(L, -2, "light");
}

int ImageBinding::palette(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    const std::vector<haylen::graphics::ImagePalette::Swatch> colors = haylen::graphics::ImagePalette::extract(image, luaL_optinteger(L, 2, kPaletteColors));
    lua_createtable(L, static_cast<int>(colors.size()), 0);
    for (std::size_t index = 0; index < colors.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, colors[index].color);
        lua_setfield(L, -2, "color");
        lua::Stack::push(L, colors[index].population);
        lua_setfield(L, -2, "population");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int ImageBinding::swatches(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    const haylen::graphics::ImagePalette::Swatches found = haylen::graphics::ImagePalette::choose(haylen::graphics::ImagePalette::extract(image, luaL_optinteger(L, 2, kSwatchColors)));
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, found.dominant);
    lua_setfield(L, -2, "dominant");
    for (const auto& [name, color] : {std::pair{"vibrant", found.vibrant}, std::pair{"darkVibrant", found.darkVibrant}, std::pair{"lightVibrant", found.lightVibrant}, std::pair{"muted", found.muted}, std::pair{"darkMuted", found.darkMuted}, std::pair{"lightMuted", found.lightMuted}}) {
        if (color) {
            lua::Stack::push(L, *color);
            lua_setfield(L, -2, name);
        }
    }

    return 1;
}

int ImageBinding::placeholder(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    haylen::graphics::ImagePlaceholder::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kPlaceholderFields});
        fields.read("columns", options.columns);
        fields.read("rows", options.rows);
    }

    lua::Stack::push(L, haylen::graphics::ImagePlaceholder::encode(image, options));
    return 1;
}

int ImageBinding::blur(lua_State* L) {
    haylen::graphics::ImageFilters::blur(checkWritable(L, 1), lua::Stack::read<float>(L, 2));
    return 0;
}

int ImageBinding::sharpen(lua_State* L) {
    haylen::graphics::ImageFilters::sharpen(checkWritable(L, 1), lua::Converter<float>::readOr(L, 2, 1.0));
    return 0;
}

haylen::graphics::ImageFilters::Adjustment ImageBinding::readAdjustment(lua_State* L, int index) {
    haylen::graphics::ImageFilters::Adjustment adjustment;
    luaL_checktype(L, index, LUA_TTABLE);
    const lua::Options fields(L, index, {kAdjustFields});
    fields.read("brightness", adjustment.brightness);
    fields.read("contrast", adjustment.contrast);
    fields.read("saturation", adjustment.saturation);
    fields.read("hue", adjustment.hue);
    return adjustment;
}

int ImageBinding::adjust(lua_State* L) {
    haylen::graphics::Image& image = checkWritable(L, 1);
    haylen::graphics::ImageFilters::adjust(image, readAdjustment(L, 2));
    return 0;
}

int ImageBinding::grayscale(lua_State* L) {
    haylen::graphics::ImageFilters::grayscale(checkWritable(L, 1), lua::Converter<float>::readOr(L, 2, 1.0));
    return 0;
}

int ImageBinding::invert(lua_State* L) {
    haylen::graphics::ImageFilters::invert(checkWritable(L, 1));
    return 0;
}

int ImageBinding::tint(lua_State* L) {
    haylen::graphics::Image& image = checkWritable(L, 1);
    haylen::graphics::ImageFilters::tint(image, lua::Stack::read<haylen::math::Color>(L, 2), lua::Converter<float>::readOr(L, 3, 1.0));
    return 0;
}

int ImageBinding::pixelate(lua_State* L) {
    haylen::graphics::ImageFilters::pixelate(checkWritable(L, 1), lua::Stack::read<int>(L, 2));
    return 0;
}

int ImageBinding::outline(lua_State* L) {
    haylen::graphics::Image& image = checkWritable(L, 1);
    haylen::graphics::ImageFilters::outline(image, lua::Stack::read<haylen::math::Color>(L, 2), lua::Converter<float>::readOr(L, 3, 1.0));
    return 0;
}

// Every effect reads its options here on the frame thread, and its step runs on the task pool, where a value out of range rejects the promise.
std::function<void(haylen::graphics::Image&)> ImageBinding::readEffect(lua_State* L, int index) {
    luaL_checktype(L, index, LUA_TTABLE);
    std::optional<Effect> effect;
    lua::Options::unchecked(L, index).read("effect", effect);
    if (!effect) {
        throw std::runtime_error("An image effect names its effect in \"effect\".");
    }

    // clang-format off
    const auto number = [](const lua::Options& fields, const char* key, float fallback) {
        float value = fallback;
        fields.read(key, value);
        return value;
    };
    const auto color = [L, index](const char* key) {
        lua_getfield(L, index, key);
        const haylen::math::Color value = lua::Stack::read<haylen::math::Color>(L, -1);
        lua_pop(L, 1);
        return value;
    };
    // clang-format on
    switch (*effect) {
    case Effect::Blur: {
        const lua::Options fields(L, index, {kBlurEffectFields});
        return [radius = number(fields, "radius", 0.0F)](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::blur(image, radius); };
    }
    case Effect::Sharpen: {
        const lua::Options fields(L, index, {kAmountEffectFields});
        return [amount = number(fields, "amount", 1.0F)](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::sharpen(image, amount); };
    }
    case Effect::Adjust: {
        const lua::Options fields(L, index, {kAdjustEffectFields});
        haylen::graphics::ImageFilters::Adjustment adjustment{.brightness = number(fields, "brightness", 0.0F), .contrast = number(fields, "contrast", 1.0F), .saturation = number(fields, "saturation", 1.0F), .hue = number(fields, "hue", 0.0F)};
        return [adjustment](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::adjust(image, adjustment); };
    }
    case Effect::Grayscale: {
        const lua::Options fields(L, index, {kAmountEffectFields});
        return [amount = number(fields, "amount", 1.0F)](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::grayscale(image, amount); };
    }
    case Effect::Invert: {
        lua::Table::checkFields(L, index, {kInvertEffectFields});
        return [](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::invert(image); };
    }
    case Effect::Tint: {
        const lua::Options fields(L, index, {kTintEffectFields});
        return [tinted = color("color"), amount = number(fields, "amount", 1.0F)](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::tint(image, tinted, amount); };
    }
    case Effect::Pixelate: {
        const lua::Options fields(L, index, {kPixelateEffectFields});
        int size = 1;
        fields.read("size", size);
        return [size](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::pixelate(image, size); };
    }
    case Effect::Outline: {
        const lua::Options fields(L, index, {kOutlineEffectFields});
        return [outlined = color("color"), thickness = number(fields, "thickness", 1.0F)](haylen::graphics::Image& image) { haylen::graphics::ImageFilters::outline(image, outlined, thickness); };
    }
    }

    return {};
}

// Returns a promise of a copy of this image with the effects of the list applied in order on the task pool, while this image stays as it is.
int ImageBinding::applyAsync(lua_State* L) {
    const std::shared_ptr<const haylen::graphics::Image> source = lua::Userdata::checkShared<haylen::graphics::Image>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    lua::Promise::checkOptions(L, 3);

    std::vector<std::function<void(haylen::graphics::Image&)>> steps;
    for (lua_Integer index = 1; lua_rawgeti(L, 2, index) != LUA_TNIL; ++index) {
        steps.push_back(readEffect(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([source, steps = std::move(steps)] {
        haylen::graphics::Image result = *source;
        for (const std::function<void(haylen::graphics::Image&)>& step : steps) {
            step(result);
        }

        return result;
    }, [promise](haylen::core::JobSystem::Result<haylen::graphics::Image> result) {
        if (!result.isOk()) {
            promise.reject(result.error);
            return;
        }

        auto image = std::make_shared<haylen::graphics::Image>(std::move(*result.value));
        promise.resolveWith([image](lua_State* state) { lua::Userdata::emplace<haylen::graphics::Image>(state, image); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 3, "image:applyAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

haylen::graphics::ImageComparison::Tolerance ImageBinding::readTolerance(lua_State* L, int index, std::span<const std::string_view> extraFields) {
    haylen::graphics::ImageComparison::Tolerance tolerance;
    if (!lua_isnoneornil(L, index)) {
        const lua::Options fields(L, index, {kCompareFields, extraFields});
        fields.read("tolerance", tolerance.channel);
        fields.read("share", tolerance.share);
    }

    return tolerance;
}

// The area is `nil` when every pixel lies within the tolerance.
void ImageBinding::pushComparison(lua_State* L, const haylen::graphics::ImageComparison::Result& result) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, result.matches);
    lua_setfield(L, -2, "matches");
    lua_pushinteger(L, static_cast<lua_Integer>(result.differing));
    lua_setfield(L, -2, "differing");
    lua::Stack::push(L, result.share);
    lua_setfield(L, -2, "share");
    lua::Stack::push(L, result.largest);
    lua_setfield(L, -2, "largest");
    if (result.differing > 0) {
        lua::Stack::push(L, haylen::math::Rect2D{static_cast<float>(result.area.x), static_cast<float>(result.area.y), static_cast<float>(result.area.width), static_cast<float>(result.area.height)});
        lua_setfield(L, -2, "area");
    }
}

int ImageBinding::compare(lua_State* L) {
    const haylen::graphics::Image& image = lua::Userdata::check<haylen::graphics::Image>(L, 1);
    const haylen::graphics::Image& reference = lua::Userdata::check<haylen::graphics::Image>(L, 2);
    pushComparison(L, haylen::graphics::ImageComparison::compare(image, reference, readTolerance(L, 3)));
    return 1;
}

int ImageBinding::compareAsync(lua_State* L) {
    const std::shared_ptr<const haylen::graphics::Image> image = lua::Userdata::checkShared<haylen::graphics::Image>(L, 1);
    const std::shared_ptr<const haylen::graphics::Image> reference = lua::Userdata::checkShared<haylen::graphics::Image>(L, 2);
    const haylen::graphics::ImageComparison::Tolerance tolerance = readTolerance(L, 3, lua::Promise::kTieOptions);
    lua::Cancellation::check(L, 3);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([image, reference, tolerance] {
        return haylen::graphics::ImageComparison::compare(*image, *reference, tolerance);
    }, [promise](haylen::core::JobSystem::Result<haylen::graphics::ImageComparison::Result> result) {
        promise.settle(std::move(result), &pushComparison);
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 3, "image:compareAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int ImageBinding::difference(lua_State* L) {
    push(L, haylen::graphics::ImageComparison::makeDifference(lua::Userdata::check<haylen::graphics::Image>(L, 1), lua::Userdata::check<haylen::graphics::Image>(L, 2)));
    return 1;
}

int ImageBinding::decodePlaceholder(lua_State* L) {
    push(L, haylen::graphics::ImagePlaceholder::decode(lua::Stack::read<std::string_view>(L, 1), lua::Stack::read<int>(L, 2), lua::Stack::read<int>(L, 3)));
    return 1;
}

int ImageBinding::width(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Image>(L, 1).getWidth());
    return 1;
}

int ImageBinding::height(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Image>(L, 1).getHeight());
    return 1;
}

void ImageBinding::install(lua_State* L) {
    // clang-format off
    lua::ClassBuilder<haylen::graphics::Image>(L)
        .function("pixel", &lua::Binding::native<&pixel>)
        .function("setPixel", &lua::Binding::native<&setPixel>)
        .function("readPixels", &lua::Binding::native<&readPixels>)
        .function("writePixels", &lua::Binding::native<&writePixels>)
        .function("fill", &lua::Binding::native<&fill>)
        .function("fillGradient", &lua::Binding::native<&fillGradient>)
        .function("blit", &lua::Binding::native<&blit>)
        .function("blitAsync", &lua::Binding::native<&blitAsync>)
        .function("crop", &lua::Binding::native<&crop>)
        .function("bleed", &lua::Binding::native<&bleed>)
        .function("visibleArea", &lua::Binding::native<&visibleArea>)
        .function("clone", &lua::Binding::native<&clone>)
        .function("encodePng", &lua::Binding::native<&encodePng>)
        .function("encodePngAsync", &lua::Binding::native<&encodePngAsync>)
        .function("encodeJpeg", &lua::Binding::native<&encodeJpeg>)
        .function("encodeJpegAsync", &lua::Binding::native<&encodeJpegAsync>)
        .function("palette", &lua::Binding::native<&palette>)
        .function("swatches", &lua::Binding::native<&swatches>)
        .function("placeholder", &lua::Binding::native<&placeholder>)
        .function("blur", &lua::Binding::native<&blur>)
        .function("sharpen", &lua::Binding::native<&sharpen>)
        .function("adjust", &lua::Binding::native<&adjust>)
        .function("grayscale", &lua::Binding::native<&grayscale>)
        .function("invert", &lua::Binding::native<&invert>)
        .function("tint", &lua::Binding::native<&tint>)
        .function("pixelate", &lua::Binding::native<&pixelate>)
        .function("outline", &lua::Binding::native<&outline>)
        .function("applyAsync", &lua::Binding::native<&applyAsync>)
        .function("compare", &lua::Binding::native<&compare>)
        .function("compareAsync", &lua::Binding::native<&compareAsync>)
        .function("difference", &lua::Binding::native<&difference>)
        .property("width", &lua::Binding::native<&width>)
        .property("height", &lua::Binding::native<&height>)
        .install();
    // clang-format on
}

} // namespace haylen::lua::graphics
