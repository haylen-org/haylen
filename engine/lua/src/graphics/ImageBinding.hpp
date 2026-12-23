#pragma once

#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string_view>

#include "haylen/core/EnumNames.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Gradient.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageComparison.hpp"
#include "haylen/graphics/ImageFilters.hpp"
#include "haylen/graphics/TextureWriter.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Type.hpp"

struct lua_State;

namespace haylen::lua {

template <> struct Type<haylen::graphics::Image> {
    static constexpr const char* kName = "haylen.Image";
    using Storage = std::shared_ptr<haylen::graphics::Image>;
};

} // namespace haylen::lua

namespace haylen::lua::graphics {

// Installs the `Image` class of `haylen.graphics`, pixels on the CPU. An image that work on the task pool still reads is copied before Lua changes it, so that work never sees a change, and Lua never waits for it.
class ImageBinding final {
  public:
    // The effects that `image:applyAsync` applies, each with its options.
    enum class Effect { Blur, Sharpen, Adjust, Grayscale, Invert, Tint, Pixelate, Outline };

    static void install(lua_State* L);

    // Creates an image with `graphics.newImage(width, height, fill)`, and from RGBA bytes with `graphics.newImageFromPixels(width, height, pixels)`.
    static int create(lua_State* L);
    static int createFromPixels(lua_State* L);

    // Decodes the bytes of an image file with `graphics.decodeImage(bytes, {maxSize})`, and on the task pool with `graphics.decodeImageAsync(bytes, {maxSize})`, which returns a promise of the image.
    static int decode(lua_State* L);
    static int decodeAsync(lua_State* L);
    static int decodePlaceholder(lua_State* L);

    // Returns the longest side of an image with `graphics.maxImageSize()`.
    static int maxSize(lua_State* L);

    // Reads the longest side that the options of a decode at the index accept, which may also hold the keys of `extraFields`, such as the `owner` and the `cancel` of a decode in the background.
    [[nodiscard]] static int readMaxSide(lua_State* L, int index, std::span<const std::string_view> extraFields = {});

    // Returns the image at the index as one Lua may change.
    [[nodiscard]] static haylen::graphics::Image& checkWritable(lua_State* L, int index);

    static void push(lua_State* L, haylen::graphics::Image image);

    // Returns the callback of a read that settles the promise with the image or the failure.
    [[nodiscard]] static haylen::graphics::Device::ReadCallback settle(const lua::Promise& promise);

    // Reads a render target back with `graphics.readTargetAsync(target)` and captures the next frame with `graphics.captureScreenAsync()`, each returning a promise of an image.
    static int readTarget(lua_State* L);
    static int captureScreen(lua_State* L);

    // Reads the light of a render target as its format holds it with `graphics.readTargetLightAsync(target)`, which returns a promise of a table of its `width`, its `height` and a float buffer of four floats a pixel in `light`.
    static int readTargetLight(lua_State* L);

    // Reads a layer of a texture back with `texture:readAsync({mipLevel, layer})`, which returns a promise of an image, and with `texture:readLightAsync({mipLevel, layer})`, which returns a promise of a table of light as `readTargetLight` does.
    static int readTexture(lua_State* L);
    static int readTextureLight(lua_State* L);

    // Makes the image file of a texture with `texture:encodeAsync(format, {mipLevel, layer, compression})`, which returns a promise of its bytes, and writes it into the user storage with `texture:writeAsync(path, {format, mipLevel, layer, compression})`, whose format is the one that the extension of the path names without the option.
    static int encodeTexture(lua_State* L);
    static int writeTexture(lua_State* L);

    // Reads the gradient table at the index, `{kind, stops, colors, angle, center, radius, dither}`, which `Image:fillGradient` and the boxes of `haylen.graphics2d` take.
    [[nodiscard]] static haylen::graphics::Gradient readGradient(lua_State* L, int index);

  private:
    static constexpr std::array<std::string_view, 2> kBlitFields{"source", "blend"};
    static constexpr std::array<std::string_view, 2> kLayerFields{"mipLevel", "layer"};
    static constexpr std::array<std::string_view, 2> kFileFields{"compression", "quality"};
    static constexpr std::array<std::string_view, 3> kWriteFields{"format", "compression", "quality"};
    static constexpr std::array<std::string_view, 1> kQualityFields{"quality"};

    // The farthest that the corner or the size of an area of an image reaches, so their sums stay whole numbers.
    static constexpr float kMaxAreaPixels = 1073741824.0F;
    static constexpr std::array<std::string_view, 2> kCompareFields{"tolerance", "share"};
    static constexpr std::array<std::string_view, 1> kDecodeFields{"maxSize"};
    static constexpr std::array<std::string_view, 2> kPlaceholderFields{"columns", "rows"};
    static constexpr std::array<std::string_view, 7> kGradientFields{"kind", "stops", "colors", "angle", "center", "radius", "dither"};
    static constexpr std::array<std::string_view, 4> kAdjustFields{"brightness", "contrast", "saturation", "hue"};
    // The keys of each effect of `applyAsync`, after its `effect`.
    static constexpr std::array<std::string_view, 2> kBlurEffectFields{"effect", "radius"};
    static constexpr std::array<std::string_view, 2> kAmountEffectFields{"effect", "amount"};
    static constexpr std::array<std::string_view, 5> kAdjustEffectFields{"effect", "brightness", "contrast", "saturation", "hue"};
    static constexpr std::array<std::string_view, 1> kInvertEffectFields{"effect"};
    static constexpr std::array<std::string_view, 3> kTintEffectFields{"effect", "color", "amount"};
    static constexpr std::array<std::string_view, 2> kPixelateEffectFields{"effect", "size"};
    static constexpr std::array<std::string_view, 3> kOutlineEffectFields{"effect", "color", "thickness"};
    // The colors a palette and the swatches take from an image without a count of their own.
    static constexpr int kPaletteColors = 8;
    static constexpr int kSwatchColors = 16;

    [[nodiscard]] static haylen::graphics::Image::Area readArea(lua_State* L, int index, const haylen::graphics::Image& image);
    static void readStops(lua_State* L, std::vector<haylen::graphics::Gradient::Stop>& stops);

    // Reads the mip level and the layer that the options at the index of a read name, the first ones without them.
    [[nodiscard]] static haylen::graphics::Device::TextureLayer readLayer(lua_State* L, int index);

    // Reads the options of the file of a texture at the index, which may also hold the keys of `fileFields`.
    [[nodiscard]] static haylen::graphics::TextureWriter::Options readFileOptions(lua_State* L, int index, std::span<const std::string_view> fileFields);

    // Refuses a read of light that holds more floats than a float buffer takes, of the pixels of the subject, such as `render target`.
    static void checkLight(std::string_view subject, int width, int height);

    // Returns the callback of a read of light that settles the promise with the table of the light or the failure.
    [[nodiscard]] static haylen::graphics::Device::LightReadCallback settleLight(const lua::Promise& promise);
    static void pushLight(lua_State* L, int width, int height, const std::shared_ptr<haylen::core::FloatBuffer>& light);
    static int pixel(lua_State* L);
    static int setPixel(lua_State* L);

    // Reads and writes the RGBA bytes of an area in one call, row after row from the top, with `readPixels(rect)` and `writePixels(pixels, rect)`, the whole image without a rectangle.
    static int readPixels(lua_State* L);
    static int writePixels(lua_State* L);
    static int fill(lua_State* L);
    static int blit(lua_State* L);
    static int blitAsync(lua_State* L);
    static int crop(lua_State* L);
    static int bleed(lua_State* L);
    static int visibleArea(lua_State* L);
    static int clone(lua_State* L);
    static int encodePng(lua_State* L);
    static int encodePngAsync(lua_State* L);
    static int encodeJpeg(lua_State* L);
    static int encodeJpegAsync(lua_State* L);

    // Encodes the image of the first argument as it is now on the task pool and leaves a promise of the bytes on the stack, which the options of the second argument tie.
    static int encodeLater(lua_State* L, const char* name, std::function<std::vector<std::uint8_t>(const haylen::graphics::Image&)> encode);
    static int palette(lua_State* L);
    static int swatches(lua_State* L);
    static int placeholder(lua_State* L);
    static int blur(lua_State* L);
    static int sharpen(lua_State* L);
    static int adjust(lua_State* L);
    static int grayscale(lua_State* L);
    static int invert(lua_State* L);
    static int fillGradient(lua_State* L);
    static int tint(lua_State* L);
    static int pixelate(lua_State* L);
    static int outline(lua_State* L);
    static int applyAsync(lua_State* L);

    // Compares the image with a reference with `image:compare(reference, {tolerance, share})`, and on the task pool with `image:compareAsync(reference, {tolerance, share, owner, cancel})`, which returns a promise of the same table. The method `image:difference(reference)` shows where the two differ.
    static int compare(lua_State* L);
    static int compareAsync(lua_State* L);
    static int difference(lua_State* L);
    [[nodiscard]] static haylen::graphics::ImageComparison::Tolerance readTolerance(lua_State* L, int index, std::span<const std::string_view> extraFields = {});
    static void pushComparison(lua_State* L, const haylen::graphics::ImageComparison::Result& result);

    [[nodiscard]] static haylen::graphics::ImageFilters::Adjustment readAdjustment(lua_State* L, int index);
    // Reads an effect of `applyAsync`, a table with the name of its `effect` and its options, as a step that applies it.
    [[nodiscard]] static std::function<void(haylen::graphics::Image&)> readEffect(lua_State* L, int index);
    static int width(lua_State* L);
    static int height(lua_State* L);
};

} // namespace haylen::lua::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::lua::graphics::ImageBinding::Effect> : EnumTable<haylen::lua::graphics::ImageBinding::Effect> {
    static constexpr std::array<Entry, 8> kNames{{{"blur", Value::Blur}, {"sharpen", Value::Sharpen}, {"adjust", Value::Adjust}, {"grayscale", Value::Grayscale}, {"invert", Value::Invert}, {"tint", Value::Tint}, {"pixelate", Value::Pixelate}, {"outline", Value::Outline}}};
};

} // namespace haylen::core
