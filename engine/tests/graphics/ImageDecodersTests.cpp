#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/graphics/ImageDecoder.hpp"
#include "haylen/graphics/ImageDecoderClient.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/graphics/ImageDecodersClient.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/test/FakeGraphicsImageDecoder.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::graphics {

// Decodes images through the decoders of the engine and through decoders that plugins add in C++ and through the contract.
class ImageDecodersTest : public ::testing::Test {
  protected:
    // Decodes the files of a format of the test, the bytes "TINY" with a width and a height, into pixels of one color, or into one pixel too few when it lies about its size.
    class TinyDecoder final : public ImageDecoder {
      public:
        explicit TinyDecoder(bool lying = false) : lies(lying) {}

        [[nodiscard]] std::span<const std::string_view> getExtensions() const noexcept override {
            return kExtensions;
        }
        [[nodiscard]] bool recognizes(std::span<const std::uint8_t> encoded) const override {
            return Image::hasSignature(encoded, 0, "TINY");
        }
        [[nodiscard]] Size measure(std::span<const std::uint8_t> encoded, std::string_view) const override {
            return {.width = encoded[4], .height = encoded[5], .pixels = Pixels::Rgba8};
        }
        [[nodiscard]] Decoded decode(std::span<const std::uint8_t>, const Size& size, std::string_view) const override {
            ++decodes;
            const int width = lies ? size.width - 1 : size.width;
            return {.image = Image(width, size.height, kColor), .width = size.width, .height = size.height};
        }

        static constexpr math::Color kColor{1.0F, 0.0F, 0.0F, 1.0F};

        bool lies;
        mutable int decodes = 0;

      private:
        static constexpr std::array<std::string_view, 1> kExtensions{".tiny"};
    };

    [[nodiscard]] static std::vector<std::uint8_t> tiny(std::uint8_t width, std::uint8_t height) {
        return {'T', 'I', 'N', 'Y', width, height};
    }

    // The sentence of the failure of a call.
    [[nodiscard]] static std::string refusal(const std::function<void()>& call) {
        try {
            call();
        } catch (const std::exception& error) {
            return error.what();
        }

        return {};
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }

    // A decoder of the contract of the format of the test, whose pixels are white.
    static void answerTiny(test::FakeGraphicsImageDecoder& fake) {
        // clang-format off
        fake.answers.listExtensions = [](HaylenSink extensions) {
            const HaylenGraphicsImageDecoderExtension extension = ImageDecoderClient::Extension::toC({.text = ".tiny", .next = nullptr});
            extensions.write(extensions.user, &extension);
        };
        fake.answers.recognizes = [](std::span<const std::byte> file) { return file.size() >= 4 && std::string_view(reinterpret_cast<const char*>(file.data()), 4) == "TINY"; };
        fake.answers.measure = [](std::span<const std::byte> file) {
            return ImageDecoderClient::Size{.width = std::to_integer<int>(file[4]), .height = std::to_integer<int>(file[5]), .pixels = ImageDecoderClient::Pixels::Rgba8, .next = nullptr};
        };
        fake.answers.decode = [](std::span<const std::byte>, varn_dataview* target) {
            const varn::dataview::DataView view = varn::dataview::DataView::share(target);
            std::fill_n(view.data(), view.size(), std::byte{255});
        };
        // clang-format on
    }
};

TEST_F(ImageDecodersTest, DecodesTheFilesOfADecoderOfAPluginBeforeTheEngineWhileItsOwnerLives) {
    ImageDecoders decoders;
    EXPECT_EQ(decoders.getExtensions(), (std::vector<std::string>{".hdr", ".png", ".jpg", ".jpeg", ".webp", ".tga", ".bmp", ".gif"}));
    EXPECT_EQ(decoders.decode(test::TestFiles::pngImage(3, 2, 0xFF00FF00U)).getWidth(), 3);

    core::LifetimeSource plugin;
    const auto decoder = std::make_shared<TinyDecoder>();
    const core::Connection connection = decoders.add(decoder, plugin.getLifetime());
    EXPECT_EQ(decoders.getExtensions().front(), ".tiny");
    const Image image = decoders.decode(tiny(2, 3));
    EXPECT_EQ(image.getWidth(), 2);
    EXPECT_EQ(image.getHeight(), 3);
    EXPECT_EQ(image.getPixel(1, 2), TinyDecoder::kColor);

    plugin.end();
    EXPECT_FALSE(connection.isConnected());
    EXPECT_EQ(refusal([&] { static_cast<void>(decoders.decode(tiny(2, 3), Image::kMaxSide, "ui/badge.tiny")); }), "The image \"ui/badge.tiny\" is damaged, or it is not a file of an image format that the engine or a plugin decodes, which are .hdr, .png, .jpg, .jpeg, .webp, .tga, .bmp, .gif.");
}

// The size that the header declares is checked before the decoder runs, and pixels of another size than the header declared never reach the caller.
TEST_F(ImageDecodersTest, RefusesASideLongerThanTheCallerAllowsAndPixelsOfAnotherSize) {
    ImageDecoders decoders;
    const auto decoder = std::make_shared<TinyDecoder>();
    static_cast<void>(decoders.add(decoder, {}));
    EXPECT_EQ(refusal([&] { static_cast<void>(decoders.decode(tiny(40, 1), 16, "ui/badge.tiny")); }), "The image \"ui/badge.tiny\" of 40 by 1 pixels is too large to decode. The image may have at most 16 pixels on a side.");
    EXPECT_EQ(refusal([&] { static_cast<void>(decoders.decode(tiny(0, 1), 16, "ui/badge.tiny")); }), "The image \"ui/badge.tiny\" of 0 by 1 pixels has no pixels to decode.");
    EXPECT_EQ(decoder->decodes, 0);

    static_cast<void>(decoders.add(std::make_shared<TinyDecoder>(true), {}));
    EXPECT_EQ(refusal([&] { static_cast<void>(decoders.decode(tiny(4, 4), 16, "ui/badge.tiny")); }), "The image \"ui/badge.tiny\" did not decode into the pixels of the image of 4 by 4 pixels that its header declares. Report it to the author of the decoder of its format.");
}

// The light of an image of high dynamic range reaches only a texture, while an image of colors refuses it.
TEST_F(ImageDecodersTest, HandsTheLightOfARadianceImageOnlyToTheCallersOfItsPixels) {
    const ImageDecoders decoders;
    const std::string file = std::string("#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 1 +X 1\n") + std::string("\x80\x40\x20\x81", 4);
    const std::vector<std::uint8_t> bytes(file.begin(), file.end());
    const ImageDecoder::Decoded decoded = decoders.decodePixels(bytes, Image::kMaxSide, "sky.hdr");
    EXPECT_EQ(decoded.width, 1);
    EXPECT_EQ(decoded.light.size(), 4U);
    EXPECT_TRUE(decoded.image.isEmpty());
    EXPECT_EQ(decoders.measure(bytes).pixels, ImageDecoder::Pixels::RgbaFloat);
}

TEST_F(ImageDecodersTest, DecodesThroughADecoderOfAPluginOfAnyLanguageWhileItsOwnerLasts) {
    test::EngineFixture fixture({{"content/ui/badge.tiny", std::string("TINY\x02\x01", 6)}});
    const ImageDecodersClient client(fixture.engine().findObject(core::Names::intern(ImageDecodersClient::kName)));
    const core::LifetimesClient lifetimes(fixture.engine().findObject(core::Names::intern(core::LifetimesClient::kName)));
    test::FakeGraphicsImageDecoder fake;
    answerTiny(fake);
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    static_cast<void>(client.add(fake.getClient(), owner));

    const std::vector<std::uint8_t> bytes = tiny(2, 1);
    const Image image = fixture.engine().getService<ImageDecoders>().decode(bytes);
    EXPECT_EQ(image.getWidth(), 2);
    EXPECT_EQ(image.getPixel(0, 0), math::Color::white());

    // A plugin decodes any file that a decoder reads, the files of the engine included, into a view of the size that the header declares.
    const std::vector<std::uint8_t> png = test::TestFiles::pngImage(2, 2, 0xFF0000FFU);
    const ImageDecoderClient::Size size = client.measure(std::as_bytes(std::span(png)));
    EXPECT_EQ(size.width, 2);
    std::vector<std::uint8_t> pixels(16);
    const varn::dataview::DataView view = varn::dataview::DataView::wrap(pixels.data(), pixels.size(), {});
    client.decode(std::as_bytes(std::span(png)), view.handle());
    EXPECT_EQ(pixels[0], 255);
    const varn::dataview::DataView small = varn::dataview::DataView::wrap(pixels.data(), 8, {});
    EXPECT_EQ(resultOf([&] { client.decode(std::as_bytes(std::span(png)), small.handle()); }), HAYLEN_RESULT_INVALID);

    // A texture of the extension that the plugin adds loads through its decoder.
    assets::Manager& assets = fixture.engine().getAssets();
    core::LifetimeSource extensions;
    static_cast<void>(assets.addExtensions("texture", {".tiny"}, extensions.getLifetime()));
    EXPECT_EQ(assets.getTypeForPath("ui/badge.tiny"), "texture");
    EXPECT_EQ(assets.load<Texture>("texture", "ui/badge.tiny").getWidth(), 2);

    lifetimes.end(owner);
    EXPECT_EQ(resultOf([&] { static_cast<void>(client.measure(std::as_bytes(std::span(bytes)))); }), HAYLEN_RESULT_UNSUPPORTED);
}

} // namespace haylen::graphics
