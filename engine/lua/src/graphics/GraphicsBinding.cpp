#include "graphics/GraphicsBinding.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <format>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "core/EventsBinding.hpp"
#include "graphics/ComputeProgramBinding.hpp"
#include "graphics/GpuAlgorithmsBinding.hpp"
#include "graphics/ImageBinding.hpp"
#include "graphics/TextureCompressionBinding.hpp"
#include "graphics/TextureSimulationBinding.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/graphics/TextureImage.hpp"
#include "haylen/graphics/VectorFormats.hpp"
#include "haylen/graphics/VectorImage.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/RegisteredObjects.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Rect2D.hpp"
#include "text/FontBinding.hpp"
#include "varn/dataview/DataViewModule.h"

namespace haylen::lua::graphics {

// Creates a buffer with `newBuffer(size or bytes, {usage = {...}, update, label})`, which starts with zeros or with the bytes, a string or a data view, and takes their size.
int GraphicsBinding::newBuffer(lua_State* L) {
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kBufferFields});
    haylen::graphics::Buffer::Options options;
    lua_getfield(L, 2, "usage");
    options.usage = readUsage(L, -1);
    lua_pop(L, 1);
    fields.read("update", options.update);
    std::string label;
    fields.read("label", label);
    options.label = label;
    fields.read("keepContent", options.keepContent);
    fields.read("announcesLoss", options.announcesLoss);

    haylen::graphics::Device& device = lua::Runtime::getEngine(L).getGraphics();
    if (lua_type(L, 1) == LUA_TNUMBER) {
        const lua_Integer size = luaL_checkinteger(L, 1);
        if (size <= 0) {
            throw std::invalid_argument("The size of \"graphics.newBuffer\" must be a positive number of bytes.");
        }

        lua::Stack::push(L, device.createBuffer(static_cast<std::size_t>(size), options));
        return 1;
    }

    const std::string_view bytes = lua::TypeConverter::readBytes(L, 1);
    lua::Stack::push(L, device.createBuffer(std::as_bytes(std::span(bytes.data(), bytes.size())), options));
    return 1;
}

haylen::graphics::Buffer::Usage GraphicsBinding::readUsage(lua_State* L, int index) {
    const int list = lua_absindex(L, index);
    if (!lua_istable(L, list)) {
        throw std::invalid_argument("The \"usage\" of \"graphics.newBuffer\" must be a list of usage names, such as {\"vertex\"}.");
    }

    haylen::graphics::Buffer::Usage usage;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, list));
    for (lua_Integer item = 1; item <= count; ++item) {
        lua_rawgeti(L, list, item);
        const std::string_view name = lua::Stack::read<std::string_view>(L, -1);
        lua_pop(L, 1);
        if (!haylen::graphics::Buffer::addUsage(usage, name)) {
            throw std::invalid_argument(std::format("The buffer usage \"{}\" does not exist. Use \"vertex\", \"index\", \"uniform\", \"storage\", \"indirect\", \"copySource\" or \"copyDestination\".", name));
        }
    }

    return usage;
}

int GraphicsBinding::bufferSize(lua_State* L) {
    lua::Stack::push(L, static_cast<lua_Integer>(lua::Userdata::check<haylen::graphics::Buffer>(L, 1).getSize()));
    return 1;
}

int GraphicsBinding::bufferUsage(lua_State* L) {
    const haylen::graphics::Buffer& buffer = lua::Userdata::check<haylen::graphics::Buffer>(L, 1);
    lua_newtable(L);
    lua_Integer item = 0;
    // clang-format off
    haylen::graphics::Buffer::visitUsages(buffer.getUsage(), [L, &item](std::string_view name) {
        lua_pushlstring(L, name.data(), name.size());
        lua_rawseti(L, -2, ++item);
    });
    // clang-format on
    return 1;
}

int GraphicsBinding::bufferUpdate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Buffer>(L, 1).getUpdate());
    return 1;
}

int GraphicsBinding::bufferLabel(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Buffer>(L, 1).getLabel());
    return 1;
}

// Writes bytes into the buffer with `buffer:write(offset, bytes)`, from a string or a data view.
int GraphicsBinding::writeBuffer(lua_State* L) {
    const haylen::graphics::Buffer& buffer = lua::Userdata::check<haylen::graphics::Buffer>(L, 1);
    const lua_Integer offset = luaL_checkinteger(L, 2);
    if (offset < 0) {
        throw std::invalid_argument("The offset of \"buffer:write\" must not be negative.");
    }

    const std::string_view bytes = lua::TypeConverter::readBytes(L, 3);
    lua::Runtime::getEngine(L).getGraphics().writeBuffer(buffer, static_cast<std::size_t>(offset), std::as_bytes(std::span(bytes.data(), bytes.size())));
    return 0;
}

// Copies bytes of another buffer into this one with `buffer:copy(source, {sourceOffset, offset, size})`, the whole source at offset 0 by default.
int GraphicsBinding::copyBuffer(lua_State* L) {
    const haylen::graphics::Buffer& destination = lua::Userdata::check<haylen::graphics::Buffer>(L, 1);
    const haylen::graphics::Buffer& source = lua::Userdata::check<haylen::graphics::Buffer>(L, 2);
    lua_Integer sourceOffset = 0;
    lua_Integer offset = 0;
    auto size = static_cast<lua_Integer>(source.getSize());
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {kCopyFields});
        fields.read("sourceOffset", sourceOffset);
        fields.read("offset", offset);
        fields.read("size", size);
    }

    if (sourceOffset < 0 || offset < 0 || size <= 0) {
        throw std::invalid_argument("The offsets of \"buffer:copy\" must not be negative, and its size must be positive.");
    }

    lua::Runtime::getEngine(L).getGraphics().copyBuffer(source, static_cast<std::size_t>(sourceOffset), destination, static_cast<std::size_t>(offset), static_cast<std::size_t>(size));
    return 0;
}

// Reads bytes of the buffer with `buffer:readAsync([offset, size][, {owner, cancel}])`, the whole buffer by default, and returns a promise of a string of the bytes as the frame that asks for them leaves the buffer. The owner and the cancellation give the call up and drop the bytes that the read of the GPU still makes.
int GraphicsBinding::readBufferAsync(lua_State* L) {
    const haylen::graphics::Buffer& buffer = lua::Userdata::check<haylen::graphics::Buffer>(L, 1);
    const bool ranged = !lua_istable(L, 2);
    const int options = ranged ? 4 : 2;
    const lua_Integer offset = ranged ? luaL_optinteger(L, 2, 0) : 0;
    const lua_Integer size = ranged ? luaL_optinteger(L, 3, static_cast<lua_Integer>(buffer.getSize()) - offset) : static_cast<lua_Integer>(buffer.getSize());
    if (offset < 0 || size <= 0) {
        throw std::invalid_argument("The offset of \"buffer:readAsync\" must not be negative, and its size must be positive.");
    }

    lua::Promise::checkOptions(L, options);

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getGraphics().readBuffer(buffer, static_cast<std::size_t>(offset), static_cast<std::size_t>(size), [promise](haylen::core::Result<std::vector<std::uint8_t>> bytes) {
        if (!bytes.isOk()) {
            promise.reject(std::move(bytes).getFailure());
            return;
        }

        auto shared = std::make_shared<std::vector<std::uint8_t>>(std::move(bytes).getValue());
        promise.resolveWith([shared](lua_State* state) { lua_pushlstring(state, reinterpret_cast<const char*>(shared->data()), shared->size()); });
    }, cancellation->getLifetime());
    // clang-format on
    promise.tie(L, options, "buffer:readAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

int GraphicsBinding::newRenderTarget(lua_State* L) {
    const int width = lua::Stack::read<int>(L, 1);
    const int height = lua::Stack::read<int>(L, 2);
    const haylen::graphics::Texture::Options options = lua::TypeConverter::readTextureOptions(L, 3, {kTargetFields});
    const haylen::graphics::RenderTarget::Options attachments = readTargetOptions(L, 3);
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().createRenderTarget(width, height, options, attachments));
    return 1;
}

haylen::graphics::RenderTarget::Options GraphicsBinding::readTargetOptions(lua_State* L, int index) {
    haylen::graphics::RenderTarget::Options attachments;
    if (lua_isnoneornil(L, index)) {
        return attachments;
    }

    const lua::Options fields(L, index, {lua::TypeConverter::kTextureOptionFields, kTargetFields});
    fields.read("colors", attachments.colors);
    fields.read("depthFormat", attachments.depthFormat);
    fields.read("samples", attachments.samples);
    fields.read("depthTexture", attachments.depthTexture);
    fields.read("depthResolve", attachments.depthResolve);
    fields.read("memoryless", attachments.memoryless);
    fields.read("announcesLoss", attachments.announcesLoss);
    return attachments;
}

haylen::graphics::Texture::Options GraphicsBinding::readMadeOptions(lua_State* L, int index, std::span<const std::string_view> accepted) {
    haylen::graphics::Texture::Options options = lua::TypeConverter::readTextureOptions(L, index, {accepted});
    if (!lua_isnoneornil(L, index)) {
        const lua::Options fields(L, index, {lua::TypeConverter::kTextureOptionFields, accepted});
        fields.read("keepContent", options.keepContent);
        fields.read("announcesLoss", options.announcesLoss);
    }

    return options;
}

// Creates a texture from raw RGBA bytes or a fill color with `newTexture(width, height, {pixels = bytes or fill = color, dynamic, kind, layers, depth})`, where a dynamic texture changes its pixels with `update`, from data in a format of the GPU with `newTexture(width, height, {format, levels, kind, layers, depth})`, from the bytes of an image file with `newTexture(bytes, {dynamic})`, where bytes are a string or a data view, or from an image with `newTexture(image)`. Each one also takes `keepContent`, `announcesLoss` and the options of every texture, such as `filter` and `wrap`.
int GraphicsBinding::newTexture(lua_State* L) {
    if (lua_type(L, 1) == LUA_TSTRING || luaL_testudata(L, 1, varn::dataview::DataViewModule::kMetatable) != nullptr) {
        pushImageTexture(L);
        return 1;
    }

    if (const haylen::graphics::Image* image = lua::Userdata::test<haylen::graphics::Image>(L, 1)) {
        const haylen::graphics::Texture::Options options = readMadeOptions(L, 2, kKeptTextureFields);
        lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().createTexture(*image, options));
        return 1;
    }

    const int width = lua::Stack::read<int>(L, 1);
    const int height = lua::Stack::read<int>(L, 2);
    if (lua_istable(L, 3) && (hasField(L, 3, "format") || hasField(L, 3, "levels"))) {
        pushDataTexture(L, width, height);
        return 1;
    }

    haylen::math::Color fill = haylen::math::Color::white();
    std::optional<std::string_view> pixels;
    bool dynamic = false;
    if (!lua_isnoneornil(L, 3)) {
        luaL_checktype(L, 3, LUA_TTABLE);
        const lua::Options fields(L, 3, {lua::TypeConverter::kTextureOptionFields, kTextureContentFields});
        fields.read("fill", fill);
        fields.read("dynamic", dynamic);
        lua_getfield(L, 3, "pixels");
        if (!lua_isnil(L, -1)) {
            pixels = lua::TypeConverter::readBytes(L, -1);
        }
    }

    const haylen::graphics::Device::TextureData shape = readShape(L, kTextureContentFields, width, height);
    if (shape.type != haylen::gpu::Device::TextureType::Flat || shape.layers != 1 || shape.depth != 1) {
        pushLayeredTexture(L, shape, pixels, fill, dynamic);
        return 1;
    }

    haylen::graphics::Device& device = lua::Runtime::getEngine(L).getGraphics();
    const haylen::graphics::Texture::Options options = readMadeOptions(L, 3, kTextureContentFields);
    if (!pixels) {
        lua::Stack::push(L, dynamic ? device.createDynamicTexture(width, height, fill, options) : device.createTexture(width, height, fill, options));
        return 1;
    }

    const haylen::graphics::Image image(width, height, std::vector<std::uint8_t>(pixels->begin(), pixels->end()));
    lua::Stack::push(L, dynamic ? device.createDynamicTexture(image, options) : device.createTexture(image, options));
    return 1;
}

// Creates a storage texture that compute programs write with `newStorageTexture(width, height, {format, kind, layers, depth, mipmaps, ...})`, in the format `rgba8` by default.
int GraphicsBinding::newStorageTexture(lua_State* L) {
    const int width = lua::Stack::read<int>(L, 1);
    const int height = lua::Stack::read<int>(L, 2);
    haylen::graphics::Device::TextureData shape = readShape(L, kStorageTextureFields, width, height);
    if (!lua_isnoneornil(L, 3)) {
        lua::Options::unchecked(L, 3).read("format", shape.format);
    }

    const haylen::graphics::Texture::Options options = readMadeOptions(L, 3, kStorageTextureFields);
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().createStorageTexture(shape, options));
    return 1;
}

haylen::graphics::Device::TextureData GraphicsBinding::readShape(lua_State* L, std::span<const std::string_view> accepted, int width, int height) {
    haylen::graphics::Device::TextureData shape{.width = width, .height = height};
    if (lua_isnoneornil(L, 3)) {
        return shape;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {lua::TypeConverter::kTextureOptionFields, accepted});
    fields.read("kind", shape.type);
    const bool cube = shape.type == haylen::gpu::Device::TextureType::Cube || shape.type == haylen::gpu::Device::TextureType::CubeArray;
    shape.layers = cube ? 6 : 1;
    fields.read("layers", shape.layers);
    fields.read("depth", shape.depth);
    return shape;
}

// The pixels hold every layer of the first level one after another, four bytes a pixel, and a texture that changes in place takes new pixels for each layer with `update`.
void GraphicsBinding::pushLayeredTexture(lua_State* L, const haylen::graphics::Device::TextureData& shape, std::optional<std::string_view> pixels, haylen::math::Color fill, bool dynamic) {
    haylen::graphics::Device& device = lua::Runtime::getEngine(L).getGraphics();
    haylen::graphics::Texture::Options options = readMadeOptions(L, 3, kTextureContentFields);
    if (!pixels) {
        lua::Stack::push(L, dynamic ? device.createDynamicTexture(shape, fill, options) : device.createTexture(shape, fill, options));
        return;
    }

    const std::array<std::span<const std::byte>, 1> levels{std::as_bytes(std::span(pixels->data(), pixels->size()))};
    haylen::graphics::Device::TextureData data = shape;
    data.levels = levels;
    if (dynamic) {
        lua::Stack::push(L, device.createDynamicTexture(data, options));
        return;
    }

    options.mipmaps = options.hasMipmaps();
    lua::Stack::push(L, device.createTexture(data, options));
}

// Makes a view of a range of the mip levels and layers of a texture with `texture:view({kind, mipLevel, mipLevels, layer, layers})`, which takes the kind of the texture, every level from the first one and every layer from the first one by default.
int GraphicsBinding::viewTexture(lua_State* L) {
    const haylen::graphics::Texture& texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    haylen::graphics::Device::TextureView view{.type = texture.getType()};
    std::optional<lua::Options> fields;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        fields = lua::Options(L, 2, {kViewFields});
        fields->read("kind", view.type);
        fields->read("mipLevel", view.mipLevel);
        fields->read("layer", view.layer);
    }

    const bool whole = view.type == haylen::gpu::Device::TextureType::Flat || view.type == haylen::gpu::Device::TextureType::Volume;
    view.mipLevels = texture.getMipLevels() - view.mipLevel;
    view.layers = whole ? 1 : (view.type == haylen::gpu::Device::TextureType::Cube ? 6 : texture.getLayers() - view.layer);
    if (fields) {
        fields->read("mipLevels", view.mipLevels);
        fields->read("layers", view.layers);
    }

    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().createView(texture, view));
    return 1;
}

bool GraphicsBinding::hasField(lua_State* L, int index, const char* name) {
    lua_getfield(L, index, name);
    const bool present = !lua_isnil(L, -1);
    lua_pop(L, 1);
    return present;
}

// A texture made from its levels takes the bytes of each level from the list `levels`, which the table of options keeps alive while the device copies them.
void GraphicsBinding::pushDataTexture(lua_State* L, int width, int height) {
    haylen::gpu::Device::PixelFormat format = haylen::gpu::Device::PixelFormat::Rgba8;
    const lua::Options fields(L, 3, {lua::TypeConverter::kTextureOptionFields, kTextureDataFields});
    fields.read("format", format);
    lua_getfield(L, 3, "levels");
    if (!lua_istable(L, -1)) {
        throw std::invalid_argument("A texture made in a format takes the bytes of each of its levels in the list \"levels\", the largest level first.");
    }

    const auto count = static_cast<int>(lua_rawlen(L, -1));
    std::vector<std::span<const std::byte>> levels;
    levels.reserve(static_cast<std::size_t>(count));
    for (int index = 1; index <= count; ++index) {
        lua_rawgeti(L, -1, index);
        const std::string_view bytes = lua::TypeConverter::readBytes(L, -1);
        levels.push_back(std::as_bytes(std::span(bytes.data(), bytes.size())));
        lua_pop(L, 1);
    }

    lua_pop(L, 1);
    const haylen::graphics::Texture::Options options = readMadeOptions(L, 3, kTextureDataFields);
    haylen::graphics::Device::TextureData data = readShape(L, kTextureDataFields, width, height);
    data.format = format;
    data.levels = levels;
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().createTexture(data, options));
}

void GraphicsBinding::pushImageTexture(lua_State* L) {
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 1);
    bool dynamic = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {lua::TypeConverter::kTextureOptionFields, kImageTextureFields});
        fields.read("dynamic", dynamic);
    }

    const haylen::graphics::Texture::Options options = readMadeOptions(L, 2, kImageTextureFields);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    haylen::graphics::Device& device = engine.getGraphics();
    const auto& decoders = engine.getService<haylen::graphics::ImageDecoders>();
    const haylen::graphics::TextureImage image = haylen::graphics::TextureImage::decode({reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()}, options, device.getGpu().getCapabilities(), decoders);
    lua::Stack::push(L, dynamic ? device.createDynamicTexture(image.getImage(), options) : device.createTexture(image, options));
}

// Replaces the pixels of a layer of a dynamic texture with `texture:update(pixels, {region, layer})`, the bytes of the layer in a string or a data view, which the upload reads in place, of which only the region, a rectangle in whole pixels, changed. The bytes are those of the whole layer or of the region alone, which their count tells apart. Without a region every pixel changed, and without a layer the first one.
int GraphicsBinding::updateTexture(lua_State* L) {
    const haylen::graphics::Texture& texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    const std::string_view bytes = lua::TypeConverter::readBytes(L, 2);
    const std::span pixels(reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size());
    haylen::graphics::Device& device = lua::Runtime::getEngine(L).getGraphics();
    if (lua_isnoneornil(L, 3)) {
        device.updateTexture(texture, pixels);
        return 0;
    }

    luaL_checktype(L, 3, LUA_TTABLE);
    const lua::Options fields(L, 3, {kUpdateFields});
    int layer = 0;
    fields.read("layer", layer);
    lua_getfield(L, 3, "region");
    const bool changedPart = !lua_isnil(L, -1);
    lua_pop(L, 1);
    if (!changedPart) {
        device.updateTexture(texture, layer, pixels, {0, 0, texture.getWidth(), texture.getHeight()});
        return 0;
    }

    haylen::math::Rect2D region;
    fields.read("region", region);
    const auto whole = [](float value) { return std::trunc(value) == value; };
    if (!whole(region.x) || !whole(region.y) || !whole(region.width) || !whole(region.height)) {
        throw std::invalid_argument("The region of \"texture:update\" must hold whole pixels.");
    }

    const haylen::graphics::Device::Region changed{static_cast<int>(region.x), static_cast<int>(region.y), static_cast<int>(region.width), static_cast<int>(region.height)};
    if (pixels.size() == haylen::graphics::Device::getRegionBytes(texture, changed)) {
        device.updateTextureRegion(texture, layer, pixels, changed);
    } else {
        device.updateTexture(texture, layer, pixels, changed);
    }

    return 0;
}

int GraphicsBinding::maxTextureSize(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().getMaxTextureSize());
    return 1;
}

int GraphicsBinding::trim(lua_State* L) {
    lua::Runtime::getEngine(L).getGraphics().trim();
    return 0;
}

// Sets the most memory that the levels of the streamed textures and meshes take with `graphics.setStreaming({budget})`, in megabytes.
int GraphicsBinding::setStreaming(lua_State* L) {
    double budget = static_cast<double>(haylen::graphics::Device::kStreamingBudget) / kMegabyte;
    lua::Options(L, 1, {kStreamingFields}).read("budget", budget);
    if (!(budget >= 0.0) || budget > kMaxStreamingBudget) {
        throw std::invalid_argument(std::format("The \"budget\" of the streamed textures and meshes must be from 0 to {} megabytes.", kMaxStreamingBudget));
    }

    lua::Runtime::getEngine(L).getGraphics().setStreamingBudget(static_cast<std::size_t>(budget * kMegabyte));
    return 0;
}

int GraphicsBinding::streaming(lua_State* L) {
    const haylen::graphics::Device::StreamingStats stats = lua::Runtime::getEngine(L).getGraphics().getStreaming();
    lua_createtable(L, 0, 8);
    lua::Stack::push(L, static_cast<double>(stats.budget) / kMegabyte);
    lua_setfield(L, -2, "budget");
    lua::Stack::push(L, stats.bytes);
    lua_setfield(L, -2, "bytes");
    lua::Stack::push(L, stats.wantedBytes);
    lua_setfield(L, -2, "wantedBytes");
    lua::Stack::push(L, stats.pageBytes);
    lua_setfield(L, -2, "pageBytes");
    lua::Stack::push(L, stats.textures);
    lua_setfield(L, -2, "textures");
    lua::Stack::push(L, stats.meshes);
    lua_setfield(L, -2, "meshes");
    lua::Stack::push(L, stats.loading);
    lua_setfield(L, -2, "loading");
    lua::Stack::push(L, stats.reduced);
    lua_setfield(L, -2, "reduced");
    return 1;
}

void GraphicsBinding::setField(lua_State* L, const char* name, int value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

void GraphicsBinding::setField(lua_State* L, const char* name, bool value) {
    lua::Stack::push(L, value);
    lua_setfield(L, -2, name);
}

int GraphicsBinding::capabilities(lua_State* L) {
    const haylen::gpu::Device::Capabilities& device = lua::Runtime::getEngine(L).getGraphics().getGpu().getCapabilities();
    lua_createtable(L, 0, 33);
    setField(L, "maxTextureSize", device.maxImageSize);
    setField(L, "maxArrayLayers", device.maxArrayLayers);
    setField(L, "maxVolumeSize", device.maxVolumeSize);
    setField(L, "maxCubeSize", device.maxCubeSize);
    setField(L, "cubeArrays", device.cubeArrays);
    setField(L, "imageViews", device.imageViews);
    setField(L, "multisampledTextures", device.multisampledTextures);
    setField(L, "depthLayers", device.depthLayers);
    setField(L, "colorlessFragmentDepth", device.colorlessFragmentDepth);
    setField(L, "depthReadsBesideComparisons", device.depthReadsBesideComparisons);
    setField(L, "largeComputePrograms", device.largeComputePrograms);
    lua::Stack::push(L, device.depthRange);
    lua_setfield(L, -2, "depthRange");
    setField(L, "independentBlend", device.independentBlend);
    lua_createtable(L, static_cast<int>(haylen::core::EnumNames<haylen::gpu::Device::DepthResolve>::kNames.size()), 0);
    int resolves = 0;
    for (const auto& [name, mode] : haylen::core::EnumNames<haylen::gpu::Device::DepthResolve>::kNames) {
        if (device.hasDepthResolve(mode)) {
            lua::Stack::push(L, name);
            lua_rawseti(L, -2, ++resolves);
        }
    }

    lua_setfield(L, -2, "depthResolves");
    setField(L, "memorylessAttachments", device.memorylessAttachments);
    setField(L, "mobileGpu", device.mobileGpu);
    setField(L, "gpuTiming", device.gpuTiming);
    setField(L, "passTiming", device.passTiming);
    setField(L, "occlusionQueries", device.occlusionQueries);
    setField(L, "maxAnisotropy", device.maxAnisotropy);
    lua::Stack::push(L, device.maxLodBias);
    lua_setfield(L, -2, "maxLodBias");
    setField(L, "borderColors", device.borderColors);
    lua::Stack::push(L, static_cast<lua_Integer>(device.maxBufferSize));
    lua_setfield(L, -2, "maxBufferSize");
    setField(L, "maxVertexStorageBuffers", device.maxVertexStorageBuffers);
    setField(L, "maxFragmentStorageBuffers", device.maxFragmentStorageBuffers);
    lua::Stack::push(L, static_cast<lua_Integer>(device.maxStorageBufferSize));
    lua_setfield(L, -2, "maxStorageBufferSize");
    setField(L, "indirectBuffers", device.indirectBuffers);
    setField(L, "multiDrawIndirect", device.multiDrawIndirect);
    setField(L, "indirectDrawCount", device.indirectDrawCount);
    setField(L, "indirectFirstInstance", device.indirectFirstInstance);
    setField(L, "nativeBundles", device.nativeBundles);
    setField(L, "subgroups", device.subgroups);
    setField(L, "compute", device.compute);
    setField(L, "maxComputeStorageBuffers", device.maxComputeStorageBuffers);
    setField(L, "maxStorageImages", device.maxStorageImages);
    setField(L, "readableStorageImages", device.readableStorageImages);
    lua_createtable(L, static_cast<int>(device.maxWorkgroupSize.size()), 0);
    for (std::size_t axis = 0; axis < device.maxWorkgroupSize.size(); ++axis) {
        lua::Stack::push(L, device.maxWorkgroupSize[axis]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(axis + 1));
    }

    lua_setfield(L, -2, "maxWorkgroupSize");
    setField(L, "maxWorkgroupInvocations", device.maxWorkgroupInvocations);
    setField(L, "maxWorkgroupCount", device.maxWorkgroupCount);
    setField(L, "multiview", device.multiview);
    setField(L, "multiviewFaces", device.multiviewFaces);
    setField(L, "shadingRateTile", device.shadingRateTile);
    lua::Stack::push(L, static_cast<lua_Integer>(device.maxUniformBlockSize));
    lua_setfield(L, -2, "maxUniformBlockSize");
    lua::Stack::push(L, static_cast<lua_Integer>(haylen::gpu::Device::kUniformBufferAlignment));
    lua_setfield(L, -2, "uniformBufferAlignment");
    return 1;
}

// What the device does with the format, with the sample counts that its attachments take from one sample up, none for a format that the device does not draw into, and the counts of its multisampled images that programs read.
int GraphicsBinding::formatSupport(lua_State* L) {
    const auto format = lua::Stack::read<haylen::gpu::Device::PixelFormat>(L, 1);
    const haylen::gpu::Device::FormatSupport& support = lua::Runtime::getEngine(L).getGraphics().getGpu().getCapabilities().getFormat(format);
    lua_createtable(L, 0, 10);
    setField(L, "sample", support.sample);
    setField(L, "filter", support.filter);
    setField(L, "compareFilter", support.compareFilter);
    setField(L, "render", support.render);
    setField(L, "blend", support.blend);
    setField(L, "storage", support.storage);
    setField(L, "mipmaps", support.mipmaps);
    setField(L, "blockCopies", support.blockCopies);
    setCounts(L, "sampleCounts", support.sampleCounts);
    setCounts(L, "sampledCounts", support.sampledCounts);
    return 1;
}

void GraphicsBinding::setCounts(lua_State* L, const char* name, std::uint8_t counts) {
    lua_createtable(L, 4, 0);
    int index = 0;
    for (unsigned count = 1; count <= 128; count *= 2) {
        if ((counts & count) != 0) {
            lua::Stack::push(L, static_cast<int>(count));
            lua_rawseti(L, -2, ++index);
        }
    }

    lua_setfield(L, -2, name);
}

int GraphicsBinding::depthRange(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().getGpu().getCapabilities().depthRange);
    return 1;
}

// The graph of the frame that drew last, which the drawing of the next frame builds again, so an update reads it whole. Passes and images of the device count from 1, and a step and a pass that the graph dropped have no pass of the device.
int GraphicsBinding::renderGraph(lua_State* L) {
    const haylen::graphics::RenderGraph::Description description = lua::Runtime::getEngine(L).getFrameComposer().getRenderGraph().getDescription();
    lua_createtable(L, 0, 6);
    lua_createtable(L, static_cast<int>(description.passes.size()), 0);
    for (std::size_t index = 0; index < description.passes.size(); ++index) {
        const haylen::graphics::RenderGraph::Description::PassInfo& pass = description.passes[index];
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, std::string_view(pass.name));
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, pass.step);
        lua_setfield(L, -2, "step");
        if (pass.devicePass) {
            lua::Stack::push(L, static_cast<lua_Integer>(*pass.devicePass + 1));
            lua_setfield(L, -2, "devicePass");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "passes");
    lua_createtable(L, static_cast<int>(description.images.size()), 0);
    for (std::size_t index = 0; index < description.images.size(); ++index) {
        pushGraphImage(L, description.images[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, "images");
    lua::Stack::push(L, static_cast<lua_Integer>(description.devicePasses));
    lua_setfield(L, -2, "devicePasses");
    lua::Stack::push(L, static_cast<lua_Integer>(description.deviceImages));
    lua_setfield(L, -2, "deviceImages");
    lua::Stack::push(L, static_cast<lua_Integer>(description.imageBytes));
    lua_setfield(L, -2, "imageBytes");
    lua::Stack::push(L, static_cast<lua_Integer>(description.deviceImageBytes));
    lua_setfield(L, -2, "deviceImageBytes");
    return 1;
}

void GraphicsBinding::pushGraphImage(lua_State* L, const haylen::graphics::RenderGraph::Description::ImageInfo& image) {
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, std::string_view(image.name));
    lua_setfield(L, -2, "name");
    setField(L, "width", image.desc.width);
    setField(L, "height", image.desc.height);
    lua::Stack::push(L, image.desc.format);
    lua_setfield(L, -2, "format");
    setField(L, "imported", image.imported);
    setField(L, "memoryless", image.memoryless);
    if (image.deviceImage) {
        lua::Stack::push(L, static_cast<lua_Integer>(*image.deviceImage + 1));
        lua_setfield(L, -2, "deviceImage");
    }
}

int GraphicsBinding::whiteTexture(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().getWhiteTexture());
    return 1;
}

int GraphicsBinding::apiName(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().getApiName());
    return 1;
}

int GraphicsBinding::textureWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getWidth());
    return 1;
}

int GraphicsBinding::textureHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getHeight());
    return 1;
}

int GraphicsBinding::textureFilter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().filter);
    return 1;
}

int GraphicsBinding::textureMinFilter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().getMinFilter());
    return 1;
}

int GraphicsBinding::textureMipFilter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().getMipFilter());
    return 1;
}

int GraphicsBinding::textureFormat(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getFormat());
    return 1;
}

int GraphicsBinding::textureKind(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getType());
    return 1;
}

int GraphicsBinding::textureLayers(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getLayers());
    return 1;
}

int GraphicsBinding::textureDepth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getDepth());
    return 1;
}

int GraphicsBinding::textureMipLevels(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getMipLevels());
    return 1;
}

int GraphicsBinding::textureStreamed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).isStreamed());
    return 1;
}

int GraphicsBinding::textureLoadedLevel(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getLoadedLevel());
    return 1;
}

// Asks for the levels that a draw of the frame needs with `texture:requestLevels(pixels)`, or for every level without the pixels.
int GraphicsBinding::requestLevels(lua_State* L) {
    const haylen::graphics::Texture& texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    const float pixels = lua_isnoneornil(L, 2) ? haylen::graphics::Device::kEveryLevel : static_cast<float>(luaL_checknumber(L, 2));
    if (!(pixels > 0.0F)) {
        throw std::invalid_argument("The pixels that a texture covers on the screen must be more than 0.");
    }

    lua::Runtime::getEngine(L).getGraphics().requestLevels(texture, pixels);
    return 0;
}

int GraphicsBinding::textureStorage(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).isStorage());
    return 1;
}

int GraphicsBinding::textureOpaque(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).isOpaque());
    return 1;
}

int GraphicsBinding::textureMipmaps(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().hasMipmaps());
    return 1;
}

int GraphicsBinding::textureWrapU(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().wrapU);
    return 1;
}

int GraphicsBinding::textureWrapV(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().wrapV);
    return 1;
}

int GraphicsBinding::textureWrapW(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().wrapW);
    return 1;
}

int GraphicsBinding::textureAnisotropy(lua_State* L) {
    const haylen::graphics::Texture& texture = lua::Userdata::check<haylen::graphics::Texture>(L, 1);
    lua::Stack::push(L, lua::Runtime::getEngine(L).getGraphics().getAnisotropy(texture));
    return 1;
}

int GraphicsBinding::textureLodBias(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().lodBias);
    return 1;
}

int GraphicsBinding::textureMinLod(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().minLod);
    return 1;
}

int GraphicsBinding::textureMaxLod(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().maxLod);
    return 1;
}

int GraphicsBinding::textureBorderColor(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getOptions().borderColor);
    return 1;
}

int GraphicsBinding::textureColorSpace(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Texture>(L, 1).getColorSpace());
    return 1;
}

int GraphicsBinding::targetTexture(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getTexture());
    return 1;
}

int GraphicsBinding::targetWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getWidth());
    return 1;
}

int GraphicsBinding::targetHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getHeight());
    return 1;
}

int GraphicsBinding::targetTextures(lua_State* L) {
    const haylen::graphics::RenderTarget& target = lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1);
    lua_createtable(L, static_cast<int>(target.getColorCount()), 0);
    for (std::size_t index = 0; index < target.getColorCount(); ++index) {
        lua::Stack::push(L, target.getTexture(index));
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int GraphicsBinding::targetDepthTexture(lua_State* L) {
    const haylen::graphics::Texture& depth = lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getDepthTexture();
    if (!depth.isValid()) {
        lua_pushnil(L);
        return 1;
    }

    lua::Stack::push(L, depth);
    return 1;
}

int GraphicsBinding::targetColors(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getOptions().colors);
    return 1;
}

int GraphicsBinding::targetDepthFormat(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getOptions().depthFormat);
    return 1;
}

int GraphicsBinding::targetSamples(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getOptions().samples);
    return 1;
}

int GraphicsBinding::targetMemoryless(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1).getOptions().memoryless);
    return 1;
}

int GraphicsBinding::shaderName(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::Shader>(L, 1).getName());
    return 1;
}

// Lists the uniforms that materials of the shader fill, each as `{name = 'time', type = 'float', count = 1}`.
int GraphicsBinding::shaderUniforms(lua_State* L) {
    const std::vector<haylen::graphics::Shader::Uniform>& uniforms = lua::Userdata::check<haylen::graphics::Shader>(L, 1).getUniforms();
    lua_createtable(L, static_cast<int>(uniforms.size()), 0);
    for (std::size_t index = 0; index < uniforms.size(); ++index) {
        lua_createtable(L, 0, 3);
        lua::Stack::push(L, uniforms[index].name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::graphics::Shader::UniformType>::name(uniforms[index].type));
        lua_setfield(L, -2, "type");
        lua::Stack::push(L, uniforms[index].count);
        lua_setfield(L, -2, "count");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int GraphicsBinding::shaderTextures(lua_State* L) {
    const std::vector<haylen::graphics::Shader::TextureSlot>& textures = lua::Userdata::check<haylen::graphics::Shader>(L, 1).getTextures();
    lua_createtable(L, static_cast<int>(textures.size()), 0);
    for (std::size_t index = 0; index < textures.size(); ++index) {
        lua::Stack::push(L, textures[index].name);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Lists the properties that the source describes its uniforms and textures with for inspectors, each as `{name = 'tint', color = true, range = {minimum = 0, maximum = 2}, options = {'off', 'on'}, unit = 'm', group = 'Look'}`, without the keys that its tag leaves out.
int GraphicsBinding::shaderProperties(lua_State* L) {
    const std::vector<haylen::graphics::Shader::Property>& properties = lua::Userdata::check<haylen::graphics::Shader>(L, 1).getProperties();
    lua_createtable(L, static_cast<int>(properties.size()), 0);
    for (std::size_t index = 0; index < properties.size(); ++index) {
        const haylen::graphics::Shader::Property& property = properties[index];
        lua_createtable(L, 0, 6);
        lua::Stack::push(L, property.name);
        lua_setfield(L, -2, "name");
        lua::Stack::push(L, property.color);
        lua_setfield(L, -2, "color");
        if (property.range) {
            lua_createtable(L, 0, 2);
            lua::Stack::push(L, property.range->minimum);
            lua_setfield(L, -2, "minimum");
            lua::Stack::push(L, property.range->maximum);
            lua_setfield(L, -2, "maximum");
            lua_setfield(L, -2, "range");
        }

        if (!property.options.empty()) {
            lua_createtable(L, static_cast<int>(property.options.size()), 0);
            for (std::size_t option = 0; option < property.options.size(); ++option) {
                lua::Stack::push(L, property.options[option]);
                lua_rawseti(L, -2, static_cast<lua_Integer>(option + 1));
            }

            lua_setfield(L, -2, "options");
        }

        if (!property.unit.empty()) {
            lua::Stack::push(L, property.unit);
            lua_setfield(L, -2, "unit");
        }

        if (!property.group.empty()) {
            lua::Stack::push(L, property.group);
            lua_setfield(L, -2, "group");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Lists the storage buffers that the programs of the shader read besides those of the shader library, which a renderer of a plugin binds.
int GraphicsBinding::shaderStorageBuffers(lua_State* L) {
    const std::vector<std::string>& buffers = lua::Userdata::check<haylen::graphics::Shader>(L, 1).getStorageBuffers();
    lua_createtable(L, static_cast<int>(buffers.size()), 0);
    for (std::size_t index = 0; index < buffers.size(); ++index) {
        lua::Stack::push(L, buffers[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Lists the uniforms that a program of the shader reads, those of its own blocks and those of the shader library, in the order of their names.
int GraphicsBinding::shaderReadUniforms(lua_State* L) {
    const std::vector<std::string>& uniforms = lua::Userdata::check<haylen::graphics::Shader>(L, 1).getReadUniforms();
    lua_createtable(L, static_cast<int>(uniforms.size()), 0);
    for (std::size_t index = 0; index < uniforms.size(); ++index) {
        lua::Stack::push(L, uniforms[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Reads the bytes of a vector image, such as the text of an SVG document, with `newVectorImage(text)`.
int GraphicsBinding::newVectorImage(lua_State* L) {
    const std::string_view text = lua::Stack::read<std::string_view>(L, 1);
    lua::Stack::push(L, lua::Runtime::getEngine(L).getService<haylen::graphics::VectorFormats>().open(std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size())));
    return 1;
}

int GraphicsBinding::vectorWidth(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::VectorImage>(L, 1).getSize().x);
    return 1;
}

int GraphicsBinding::vectorHeight(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::graphics::VectorImage>(L, 1).getSize().y);
    return 1;
}

// Rasterizes the image on the task pool with `image:rasterizeAsync(scale[, {filter, wrap, owner, cancel}])`, and returns a promise of the texture of the raster, which samples with linear filtering unless the options say otherwise. The owner and the cancellation give the call up, and a raster given up never starts or never reaches the app.
int GraphicsBinding::rasterizeVector(lua_State* L) {
    const haylen::graphics::VectorImage image = lua::Userdata::check<haylen::graphics::VectorImage>(L, 1);
    const auto scale = lua::Stack::read<float>(L, 2);
    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const haylen::math::Vec2 size = image.getSize() * scale;
    if (!(scale > 0.0F && std::isfinite(scale)) || std::max(size.x, size.y) > static_cast<float>(engine.getGraphics().getMaxTextureSize())) {
        throw std::invalid_argument("A vector image rasterizes at a positive scale whose raster fits the maximum texture size of the device.");
    }

    haylen::graphics::Texture::Options options{.filter = haylen::graphics::Texture::Filter::Linear};
    if (!lua_isnoneornil(L, 3)) {
        options = lua::TypeConverter::readTextureOptions(L, 3, {lua::Promise::kTieOptions});
        lua_getfield(L, 3, "filter");
        options.filter = lua_isnil(L, -1) ? haylen::graphics::Texture::Filter::Linear : options.filter;
        lua_pop(L, 1);
    }

    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // A texture that finds no room on the device rejects the promise like a raster that failed.
    // clang-format off
    engine.getJobs().run([image, scale] { return image.rasterize(scale); }, [promise, device = &engine.getGraphics(), options](haylen::core::Result<haylen::graphics::Image> result) {
        if (!result.isOk()) {
            promise.reject(result.getFailure());
            return;
        }

        haylen::graphics::Texture texture;
        try {
            texture = device->createTexture(result.getValue(), options);
        } catch (const std::exception& error) {
            promise.reject(haylen::core::Failure::from(error));
            return;
        }

        promise.resolveWith([texture](lua_State* state) { lua::Stack::push(state, texture); });
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 3, "vectorImage:rasterizeAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// Rasterizes the image on the task pool with `image:rasterizeImageAsync(scale[, {owner, cancel}])`, and returns a promise of the image of the raster, which needs no graphics device, such as for the bytes of a PNG file that a plugin hands the system. The owner and the cancellation give the call up, and a raster given up never starts or never reaches the app.
int GraphicsBinding::rasterizeVectorImage(lua_State* L) {
    const haylen::graphics::VectorImage image = lua::Userdata::check<haylen::graphics::VectorImage>(L, 1);
    const auto scale = lua::Stack::read<float>(L, 2);
    lua::Promise::checkOptions(L, 3);

    const haylen::math::Vec2 size = image.getSize() * scale;
    if (!(scale > 0.0F && std::isfinite(scale)) || std::max(size.x, size.y) > static_cast<float>(haylen::graphics::Image::kMaxSide)) {
        throw std::invalid_argument(std::format("A vector image rasterizes into an image at a positive scale whose raster has at most {} pixels on a side.", haylen::graphics::Image::kMaxSide));
    }

    haylen::core::Engine& engine = lua::Runtime::getEngine(L);
    const lua::Promise promise(engine);
    const auto cancellation = std::make_shared<haylen::core::LifetimeSource>();
    // clang-format off
    engine.getJobs().run([image, scale] { return image.rasterize(scale); }, [promise](haylen::core::Result<haylen::graphics::Image> result) {
        promise.settle(std::move(result), &ImageBinding::push);
    }, {.owner = cancellation->getLifetime()});
    // clang-format on
    promise.tie(L, 3, "vectorImage:rasterizeImageAsync", [cancellation] { cancellation->end(); });
    promise.push(L);
    return 1;
}

// Returns what each color of an SVG document shows with `image:areas(tolerance = 0)`, as a list of `{color, outlines}`.
int GraphicsBinding::vectorAreas(lua_State* L) {
    const std::vector<haylen::graphics::VectorImage::Area> areas = lua::Userdata::check<haylen::graphics::VectorImage>(L, 1).getAreas(static_cast<float>(luaL_optnumber(L, 2, 0.0)));
    lua_createtable(L, static_cast<int>(areas.size()), 0);
    for (std::size_t index = 0; index < areas.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, areas[index].color);
        lua_setfield(L, -2, "color");
        lua::Stack::push(L, areas[index].outlines);
        lua_setfield(L, -2, "outlines");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index) + 1);
    }

    return 1;
}

// Captures the entries of every renderer that begin next with `beginCapture(target, options)`, whose `clear` color is transparent unless given and whose `everyFrame` tells that every frame draws the capture again.
int GraphicsBinding::beginCapture(lua_State* L) {
    haylen::math::Color clear = haylen::math::Color::transparent();
    bool everyFrame = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kCaptureFields});
        fields.read("clear", clear);
        fields.read("everyFrame", everyFrame);
    }

    lua::Runtime::getEngine(L).getFrameComposer().beginCapture(lua::Userdata::check<haylen::graphics::RenderTarget>(L, 1), clear, everyFrame);
    return 0;
}

int GraphicsBinding::endCapture(lua_State* L) {
    lua::Runtime::getEngine(L).getFrameComposer().endCapture();
    return 0;
}

int GraphicsBinding::capturing(lua_State* L) {
    lua::Stack::push(L, lua::Runtime::getEngine(L).getFrameComposer().isCapturing());
    return 1;
}

int GraphicsBinding::open(lua_State* L) {
    // clang-format off
    const auto functions = std::to_array<luaL_Reg>({
        {"newBuffer", &lua::Binding::native<&newBuffer>},
        {"newTexture", &lua::Binding::native<&newTexture>},
        {"newStorageTexture", &lua::Binding::native<&newStorageTexture>},
        {"newComputeProgram", &lua::Binding::native<&ComputeProgramBinding::newComputeProgram>},
        {"newTextureSimulation", &lua::Binding::native<&TextureSimulationBinding::newTextureSimulation>},
        {"dispatch", &lua::Binding::native<&ComputeProgramBinding::dispatch>},
        {"sortBuffer", &lua::Binding::native<&GpuAlgorithmsBinding::sortBuffer>},
        {"scanBuffer", &lua::Binding::native<&GpuAlgorithmsBinding::scanBuffer>},
        {"reduceBuffer", &lua::Binding::native<&GpuAlgorithmsBinding::reduceBuffer>},
        {"compactBuffer", &lua::Binding::native<&GpuAlgorithmsBinding::compactBuffer>},
        {"histogramBuffer", &lua::Binding::native<&GpuAlgorithmsBinding::histogramBuffer>},
        {"bufferAlgorithmsReady", &lua::Binding::native<&GpuAlgorithmsBinding::bufferAlgorithmsReady>},
        {"newRenderTarget", &lua::Binding::native<&newRenderTarget>},
        {"newVectorImage", &lua::Binding::native<&newVectorImage>},
        {"newImage", &lua::Binding::native<&ImageBinding::create>},
        {"newImageFromPixels", &lua::Binding::native<&ImageBinding::createFromPixels>},
        {"decodeImage", &lua::Binding::native<&ImageBinding::decode>},
        {"maxImageSize", &lua::Binding::native<&ImageBinding::maxSize>},
        {"decodeImageAsync", &lua::Binding::native<&ImageBinding::decodeAsync>},
        {"decodePlaceholder", &lua::Binding::native<&ImageBinding::decodePlaceholder>},
        {"readTargetAsync", &lua::Binding::native<&ImageBinding::readTarget>},
        {"captureScreenAsync", &lua::Binding::native<&ImageBinding::captureScreen>},
        {"readTargetLightAsync", &lua::Binding::native<&ImageBinding::readTargetLight>},
        {"beginCapture", &lua::Binding::native<&beginCapture>},
        {"endCapture", &lua::Binding::native<&endCapture>},
        {"capturing", &lua::Binding::native<&capturing>},
        {"whiteTexture", &lua::Binding::native<&whiteTexture>},
        {"apiName", &lua::Binding::native<&apiName>},
        {"maxTextureSize", &lua::Binding::native<&maxTextureSize>},
        {"trim", &lua::Binding::native<&trim>},
        {"setStreaming", &lua::Binding::native<&setStreaming>},
        {"streaming", &lua::Binding::native<&streaming>},
        {"capabilities", &lua::Binding::native<&capabilities>},
        {"formatSupport", &lua::Binding::native<&formatSupport>},
        {"compressTextureAsync", &lua::Binding::native<&TextureCompressionBinding::compressTexture>},
        {"compressionSupport", &lua::Binding::native<&TextureCompressionBinding::compressionSupport>},
        {"depthRange", &lua::Binding::native<&depthRange>},
        {"renderGraph", &lua::Binding::native<&renderGraph>},
        {"newFontFamily", &lua::Binding::native<&lua::text::FontBinding::newFontFamily>},
        {"systemFonts", &lua::Binding::native<&lua::text::FontBinding::systemFonts>},
        {"addFontFamily", &lua::Binding::native<&lua::text::FontBinding::addFontFamily>},
        {"fontFamily", &lua::Binding::native<&lua::text::FontBinding::fontFamily>},
        {"fontFamilyNames", &lua::Binding::native<&lua::text::FontBinding::fontFamilyNames>},
        {"newBitmapFont", &lua::Binding::native<&lua::text::FontBinding::newBitmapFont>},
        {"newGridFont", &lua::Binding::native<&lua::text::FontBinding::newGridFont>},
        {nullptr, nullptr},
    });
    // clang-format on
    lua::Binding::newModule(L, functions.data());
    return 1;
}

template <typename T> void GraphicsBinding::pushList(lua_State* L, const char* name, const std::vector<T>& objects) {
    lua_createtable(L, static_cast<int>(objects.size()), 0);
    for (std::size_t index = 0; index < objects.size(); ++index) {
        lua::Stack::push(L, objects[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    lua_setfield(L, -2, name);
}

void GraphicsBinding::pushRestored(lua_State* L, const haylen::graphics::Device::GraphicsRestored& event) {
    lua_createtable(L, 0, 3);
    pushList(L, "textures", event.textures);
    pushList(L, "renderTargets", event.renderTargets);
    pushList(L, "buffers", event.buffers);
}

void GraphicsBinding::install(lua_State* L) {
    lua::core::EventsBinding::addPayload<haylen::graphics::Device::GraphicsRestored>(&pushRestored);
    ImageBinding::install(L);
    // clang-format off
    lua::ClassBuilder<haylen::graphics::Buffer>(L)
        .function("write", &lua::Binding::native<&writeBuffer>)
        .function("copy", &lua::Binding::native<&copyBuffer>)
        .function("readAsync", &lua::Binding::native<&readBufferAsync>)
        .property("size", &lua::Binding::native<&bufferSize>)
        .property("usage", &lua::Binding::native<&bufferUsage>)
        .property("update", &lua::Binding::native<&bufferUpdate>)
        .property("label", &lua::Binding::native<&bufferLabel>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::Buffer>>)
        .install();
    lua::ClassBuilder<haylen::graphics::Texture>(L)
        .function("update", &lua::Binding::native<&updateTexture>)
        .function("view", &lua::Binding::native<&viewTexture>)
        .function("requestLevels", &lua::Binding::native<&requestLevels>)
        .function("readAsync", &lua::Binding::native<&ImageBinding::readTexture>)
        .function("readLightAsync", &lua::Binding::native<&ImageBinding::readTextureLight>)
        .function("encodeAsync", &lua::Binding::native<&ImageBinding::encodeTexture>)
        .function("writeAsync", &lua::Binding::native<&ImageBinding::writeTexture>)
        .property("width", &lua::Binding::native<&textureWidth>)
        .property("height", &lua::Binding::native<&textureHeight>)
        .property("filter", &lua::Binding::native<&textureFilter>)
        .property("minFilter", &lua::Binding::native<&textureMinFilter>)
        .property("mipFilter", &lua::Binding::native<&textureMipFilter>)
        .property("wrapU", &lua::Binding::native<&textureWrapU>)
        .property("wrapV", &lua::Binding::native<&textureWrapV>)
        .property("wrapW", &lua::Binding::native<&textureWrapW>)
        .property("anisotropy", &lua::Binding::native<&textureAnisotropy>)
        .property("lodBias", &lua::Binding::native<&textureLodBias>)
        .property("minLod", &lua::Binding::native<&textureMinLod>)
        .property("maxLod", &lua::Binding::native<&textureMaxLod>)
        .property("borderColor", &lua::Binding::native<&textureBorderColor>)
        .property("colorSpace", &lua::Binding::native<&textureColorSpace>)
        .property("mipmaps", &lua::Binding::native<&textureMipmaps>)
        .property("format", &lua::Binding::native<&textureFormat>)
        .property("kind", &lua::Binding::native<&textureKind>)
        .property("layers", &lua::Binding::native<&textureLayers>)
        .property("depth", &lua::Binding::native<&textureDepth>)
        .property("mipLevels", &lua::Binding::native<&textureMipLevels>)
        .property("streamed", &lua::Binding::native<&textureStreamed>)
        .property("loadedLevel", &lua::Binding::native<&textureLoadedLevel>)
        .property("storage", &lua::Binding::native<&textureStorage>)
        .property("opaque", &lua::Binding::native<&textureOpaque>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::Texture>>)
        .install();
    // clang-format on
    lua::RegisteredObjects::add<haylen::graphics::Texture>(L);
    // clang-format off
    lua::ClassBuilder<haylen::graphics::RenderTarget>(L)
        .property("width", &lua::Binding::native<&targetWidth>)
        .property("height", &lua::Binding::native<&targetHeight>)
        .property("texture", &lua::Binding::native<&targetTexture>)
        .property("textures", &lua::Binding::native<&targetTextures>)
        .property("depthTexture", &lua::Binding::native<&targetDepthTexture>)
        .property("colors", &lua::Binding::native<&targetColors>)
        .property("depthFormat", &lua::Binding::native<&targetDepthFormat>)
        .property("samples", &lua::Binding::native<&targetSamples>)
        .property("memoryless", &lua::Binding::native<&targetMemoryless>)
        .meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::RenderTarget>>)
        .install();
    // clang-format on
    lua::RegisteredObjects::add<haylen::graphics::RenderTarget>(L);
    lua::ClassBuilder<haylen::graphics::Shader>(L).property("name", &lua::Binding::native<&shaderName>).property("uniforms", &lua::Binding::native<&shaderUniforms>).property("textures", &lua::Binding::native<&shaderTextures>).property("storageBuffers", &lua::Binding::native<&shaderStorageBuffers>).property("readUniforms", &lua::Binding::native<&shaderReadUniforms>).property("properties", &lua::Binding::native<&shaderProperties>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::Shader>>).install();
    lua::ClassBuilder<haylen::graphics::VectorImage>(L).property("width", &lua::Binding::native<&vectorWidth>).property("height", &lua::Binding::native<&vectorHeight>).function("rasterizeAsync", &lua::Binding::native<&rasterizeVector>).function("rasterizeImageAsync", &lua::Binding::native<&rasterizeVectorImage>).function("areas", &lua::Binding::native<&vectorAreas>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::graphics::VectorImage>>).install();
    ComputeProgramBinding::install(L);
    TextureSimulationBinding::install(L);
    lua::text::FontBinding::install(L);
    lua::Binding::preload(L, "haylen.graphics", &lua::Binding::native<&open>);
}

} // namespace haylen::lua::graphics
